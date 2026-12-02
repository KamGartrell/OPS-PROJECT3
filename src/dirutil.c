#include "dirutil.h"
#include <ctype.h>
#include <string.h>
#include <time.h>

// Characters that are never allowed in a short (8.3) name
static const char *INVALID_NAME_CHARS = "\\/:*?\"<>|. ";

// Returns the number of data clusters in the image
unsigned int totalDataClusters(void) {
    unsigned int first_data_sec = bpb.BPB_RsvdSecCnt + (bpb.BPB_NumFATs * bpb.BPB_FATSz32);
    return (bpb.BPB_TotSec32 - first_data_sec) / bpb.BPB_SecPerClus;
}

// Returns the number of bytes in one cluster
unsigned int bytesPerCluster(void) {
    return bpb.BPB_BytsPerSec * bpb.BPB_SecPerClus;
}

// Writes value into the FAT entry of the given cluster in every copy of the FAT.
// The upper 4 reserved bits of the existing entry are preserved.
int writeFatEntry(unsigned int cluster, unsigned int value) {
    for (unsigned int n = 0; n < bpb.BPB_NumFATs; n++) {
        long offset = (long)bpb.BPB_RsvdSecCnt * bpb.BPB_BytsPerSec +
                      (long)n * bpb.BPB_FATSz32 * bpb.BPB_BytsPerSec + (long)cluster * 4;
        unsigned int old = 0;

        if (fseek(fp, offset, SEEK_SET) != 0 || fread(&old, sizeof(old), 1, fp) != 1) {
            return -1;
        }
        unsigned int updated = (old & 0xF0000000) | (value & 0x0FFFFFFF);
        if (fseek(fp, offset, SEEK_SET) != 0 || fwrite(&updated, sizeof(updated), 1, fp) != 1) {
            return -1;
        }
    }
    fflush(fp);
    return 0;
}

// Overwrites every byte of a cluster with zeros
int zeroCluster(unsigned int cluster) {
    unsigned char zeros[512] = {0};
    unsigned int remaining = bytesPerCluster();

    if (fseek(fp, clusterToOffset(cluster), SEEK_SET) != 0) {
        return -1;
    }
    while (remaining > 0) {
        unsigned int chunk = remaining < sizeof(zeros) ? remaining : sizeof(zeros);
        if (fwrite(zeros, 1, chunk, fp) != chunk) {
            return -1;
        }
        remaining -= chunk;
    }
    fflush(fp);
    return 0;
}

// Keeps the FSInfo free-cluster count in sync (delta is -1 per allocation, +1 per free).
// Silently does nothing if the FSInfo sector is missing or the count is marked unknown.
void adjustFsInfoFreeCount(int delta) {
    if (bpb.BPB_FSInfo == 0 || bpb.BPB_FSInfo == 0xFFFF) {
        return;
    }
    long base = (long)bpb.BPB_FSInfo * bpb.BPB_BytsPerSec;
    unsigned int lead = 0, struc = 0, trail = 0, freeCount = 0;

    fseek(fp, base, SEEK_SET);
    if (fread(&lead, 4, 1, fp) != 1) return;
    fseek(fp, base + 484, SEEK_SET);
    if (fread(&struc, 4, 1, fp) != 1) return;
    if (fread(&freeCount, 4, 1, fp) != 1) return;
    fseek(fp, base + 508, SEEK_SET);
    if (fread(&trail, 4, 1, fp) != 1) return;

    if (lead != 0x41615252 || struc != 0x61417272 || trail != 0xAA550000 ||
        freeCount == 0xFFFFFFFF) {
        return;
    }
    freeCount += delta;
    fseek(fp, base + 488, SEEK_SET);
    fwrite(&freeCount, 4, 1, fp);
    fflush(fp);
}

// Finds a free cluster, marks it as end-of-chain, and zero-fills it.
// Returns the cluster number, or 0 if the disk is full or an I/O error occurs.
unsigned int allocCluster(void) {
    unsigned int last = totalDataClusters() + 1;

    for (unsigned int c = 2; c <= last; c++) {
        if (getNextCluster(c) != 0) {
            continue;
        }
        if (writeFatEntry(c, FAT_EOC) != 0) {
            return 0;
        }
        if (zeroCluster(c) != 0) {
            writeFatEntry(c, 0);
            return 0;
        }
        adjustFsInfoFreeCount(-1);
        return c;
    }
    return 0;
}

// Marks a single cluster as free in the FAT (callers unlink it from any chain first)
int freeCluster(unsigned int cluster) {
    if (writeFatEntry(cluster, 0) != 0) {
        return -1;
    }
    adjustFsInfoFreeCount(1);
    return 0;
}

// Converts a user supplied name into the 11-byte, space padded, upper case on-disk form.
// Returns 0 on success, -1 (with a message in errMsg) if the name cannot be used.
int makeShortName(const char *name, unsigned char out[11], char *errMsg, size_t errLen) {
    size_t len = strlen(name);

    if (len == 0 || len > 11) {
        snprintf(errMsg, errLen, "name must be 1 to 11 characters long");
        return -1;
    }
    for (size_t i = 0; i < len; i++) {
        unsigned char ch = (unsigned char)name[i];
        if (ch < 0x20 || strchr(INVALID_NAME_CHARS, ch) != NULL) {
            snprintf(errMsg, errLen, "name contains an invalid character");
            return -1;
        }
    }
    memset(out, ' ', 11);
    for (size_t i = 0; i < len; i++) {
        out[i] = (unsigned char)toupper((unsigned char)name[i]);
    }
    return 0;
}

// Returns the first cluster number stored in a directory entry
unsigned int entryFirstCluster(const DIR *entry) {
    return ((unsigned int)entry->DIR_FstClusHi << 16) | entry->DIR_FstClusLo;
}

// Looks for name (case-insensitive) in the directory that starts at dirCluster.
// Long-name entries, deleted entries, and the volume label are skipped.
// Returns 1 and fills loc if found, 0 if not found.
int findEntry(unsigned int dirCluster, const char *name, DirLoc *loc) {
    unsigned int entries_per_clus = bytesPerCluster() / DIR_ENTRY_SIZE;
    unsigned int cluster = dirCluster;
    DIR entry;
    char clean[12];

    while (cluster >= 2 && cluster < EOC_THRESHOLD) {
        for (unsigned int i = 0; i < entries_per_clus; i++) {
            fseek(fp, clusterToOffset(cluster) + (long)i * DIR_ENTRY_SIZE, SEEK_SET);
            if (fread(&entry, sizeof(DIR), 1, fp) != 1) {
                return 0;
            }
            if (entry.DIR_Name[0] == 0x00) {
                return 0;
            }
            if (entry.DIR_Name[0] == 0xE5 || entry.DIR_Attr == ATTR_LONG_NAME ||
                (entry.DIR_Attr & ATTR_VOLUME_ID)) {
                continue;
            }
            cleanDirName(entry.DIR_Name, clean);
            if (strEqNocase(clean, name)) {
                if (loc != NULL) {
                    loc->entry = entry;
                    loc->cluster = cluster;
                    loc->index = i;
                }
                return 1;
            }
        }
        cluster = getNextCluster(cluster);
    }
    return 0;
}

// Finds an unused slot (never used or deleted) in the directory starting at dirCluster.
// If every slot is taken, the directory is grown by one cluster.
// Returns 0 and fills loc on success, -1 if the disk is full or an I/O error occurs.
int findFreeSlot(unsigned int dirCluster, DirLoc *loc) {
    unsigned int entries_per_clus = bytesPerCluster() / DIR_ENTRY_SIZE;
    unsigned int cluster = dirCluster;
    unsigned int prev = 0;
    unsigned char first;

    while (cluster >= 2 && cluster < EOC_THRESHOLD) {
        for (unsigned int i = 0; i < entries_per_clus; i++) {
            fseek(fp, clusterToOffset(cluster) + (long)i * DIR_ENTRY_SIZE, SEEK_SET);
            if (fread(&first, 1, 1, fp) != 1) {
                return -1;
            }
            if (first == 0x00 || first == 0xE5) {
                memset(&loc->entry, 0, sizeof(DIR));
                loc->cluster = cluster;
                loc->index = i;
                return 0;
            }
        }
        prev = cluster;
        cluster = getNextCluster(cluster);
    }

    // Directory is full: append a fresh (zeroed) cluster to its chain
    if (prev == 0) {
        return -1;
    }
    unsigned int fresh = allocCluster();
    if (fresh == 0) {
        return -1;
    }
    if (writeFatEntry(prev, fresh) != 0) {
        freeCluster(fresh);
        return -1;
    }
    memset(&loc->entry, 0, sizeof(DIR));
    loc->cluster = fresh;
    loc->index = 0;
    return 0;
}

// Marks the long-name entries that directly precede the short entry at shortLoc as deleted,
// so they are not left behind as orphans. dirCluster is the first cluster of the directory
// that holds the entry. Returns 0 on success (or if there are none), -1 on an I/O error.
int deleteLongNameEntries(unsigned int dirCluster, const DirLoc *shortLoc) {
    unsigned int entries_per_clus = bytesPerCluster() / DIR_ENTRY_SIZE;
    unsigned int cluster = dirCluster;
    DirLoc run[MAX_LONG_NAME_ENTRIES];
    unsigned int runLength = 0;
    DIR entry;

    while (cluster >= 2 && cluster < EOC_THRESHOLD) {
        for (unsigned int i = 0; i < entries_per_clus; i++) {
            fseek(fp, clusterToOffset(cluster) + (long)i * DIR_ENTRY_SIZE, SEEK_SET);
            if (fread(&entry, sizeof(DIR), 1, fp) != 1) {
                return -1;
            }
            if (cluster == shortLoc->cluster && i == shortLoc->index) {
                for (unsigned int k = 0; k < runLength; k++) {
                    run[k].entry.DIR_Name[0] = 0xE5;
                    if (writeEntry(&run[k]) != 0) {
                        return -1;
                    }
                }
                return 0;
            }
            if (entry.DIR_Name[0] != 0xE5 && (entry.DIR_Attr & 0x3F) == ATTR_LONG_NAME &&
                runLength < MAX_LONG_NAME_ENTRIES) {
                run[runLength].entry = entry;
                run[runLength].cluster = cluster;
                run[runLength].index = i;
                runLength++;
            } else {
                runLength = 0;  // the run only counts if it sits right before the short entry
            }
        }
        cluster = getNextCluster(cluster);
    }
    return 0;
}

// Writes loc->entry to the position described by loc
int writeEntry(const DirLoc *loc) {
    long offset = clusterToOffset(loc->cluster) + (long)loc->index * DIR_ENTRY_SIZE;

    if (fseek(fp, offset, SEEK_SET) != 0 || fwrite(&loc->entry, sizeof(DIR), 1, fp) != 1) {
        return -1;
    }
    fflush(fp);
    return 0;
}

// Returns the current local time in FAT date and time format
static void currentDosDateTime(unsigned short *date, unsigned short *timeOfDay) {
    time_t now = time(NULL);
    struct tm *t = localtime(&now);

    *date = 0x21;  // 1980-01-01 fallback
    *timeOfDay = 0;
    if (t != NULL && t->tm_year >= 80) {
        *date = (unsigned short)(((t->tm_year - 80) << 9) | ((t->tm_mon + 1) << 5) | t->tm_mday);
        *timeOfDay = (unsigned short)((t->tm_hour << 11) | (t->tm_min << 5) | (t->tm_sec / 2));
    }
}

// Builds a directory entry with the current time as its timestamps
void fillEntry(DIR *entry, const unsigned char name[11], unsigned char attr,
               unsigned int firstCluster, unsigned int size) {
    unsigned short date;
    unsigned short tm;

    currentDosDateTime(&date, &tm);
    memset(entry, 0, sizeof(DIR));
    memcpy(entry->DIR_Name, name, 11);
    entry->DIR_Attr = attr;
    entry->DIR_CrtTime = tm;
    entry->DIR_CrtDate = date;
    entry->DIR_LstAccDate = date;
    entry->DIR_WrtTime = tm;
    entry->DIR_WrtDate = date;
    entry->DIR_FstClusHi = (unsigned short)(firstCluster >> 16);
    entry->DIR_FstClusLo = (unsigned short)(firstCluster & 0xFFFF);
    entry->DIR_FileSize = size;
}

// Sets the last write time and last access date of an entry to the current time
void stampModified(DIR *entry) {
    unsigned short date;
    unsigned short tm;

    currentDosDateTime(&date, &tm);
    entry->DIR_WrtTime = tm;
    entry->DIR_WrtDate = date;
    entry->DIR_LstAccDate = date;
}
