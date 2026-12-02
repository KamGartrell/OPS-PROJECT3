#include "update.h"
#include "dirutil.h"
#include "openfiles.h"
#include <string.h>

// Returns the cluster that follows the given one in its chain. If the given cluster is the
// last one, a new cluster is allocated and linked to the end of the chain.
// Returns 0 if the disk is full or an I/O error occurs.
static unsigned int nextOrExtend(unsigned int cluster) {
    unsigned int next = getNextCluster(cluster);

    if (next >= 2 && next < EOC_THRESHOLD) {
        return next;
    }
    next = allocCluster();
    if (next == 0) {
        return 0;
    }
    if (writeFatEntry(cluster, next) != 0) {
        freeCluster(next);
        return 0;
    }
    return next;
}

// Returns 1 if at least `needed` free clusters exist, 0 otherwise
static int hasFreeClusters(unsigned int needed) {
    unsigned int found = 0;
    unsigned int last = totalDataClusters() + 1;

    for (unsigned int c = 2; c <= last && found < needed; c++) {
        if (getNextCluster(c) == 0) {
            found++;
        }
    }
    return found >= needed;
}

// Writes len bytes of data into a file starting at byte position offset. The first cluster
// is allocated if the file is empty (*firstCluster == 0) and the chain grows as needed.
// Returns 0 on success, -1 on failure.
static int writeFileData(unsigned int *firstCluster, unsigned int offset,
                         const char *data, size_t len) {
    unsigned int clusterBytes = bytesPerCluster();
    unsigned int cluster = *firstCluster;
    unsigned int inCluster = offset % clusterBytes;
    size_t written = 0;

    if (cluster == 0) {
        cluster = allocCluster();
        if (cluster == 0) {
            return -1;
        }
        *firstCluster = cluster;
    }

    // Walk (and extend if necessary) to the cluster that holds the offset
    for (unsigned int skip = offset / clusterBytes; skip > 0; skip--) {
        cluster = nextOrExtend(cluster);
        if (cluster == 0) {
            return -1;
        }
    }

    while (written < len) {
        size_t chunk = clusterBytes - inCluster;

        if (chunk > len - written) {
            chunk = len - written;
        }
        if (fseek(fp, clusterToOffset(cluster) + inCluster, SEEK_SET) != 0 ||
            fwrite(data + written, 1, chunk, fp) != chunk) {
            return -1;
        }
        written += chunk;
        inCluster = 0;
        if (written < len) {
            cluster = nextOrExtend(cluster);
            if (cluster == 0) {
                return -1;
            }
        }
    }
    fflush(fp);
    return 0;
}

// write [FILENAME] [STRING]: writes STRING into an opened file at its offset, extending the
// file if needed, then moves the offset past the written data
void cmdWrite(tokenlist *tokens) {
    if (tokens->size != 3) {
        printf("Error: Usage: write [FILENAME] \"[STRING]\"\n");
        return;
    }

    char *name = tokens->items[1];
    const char *text = tokens->items[2];
    size_t len = strlen(text);
    DirLoc loc;

    if (!findEntry(cwdCluster, name, &loc)) {
        printf("Error: %s does not exist.\n", name);
        return;
    }
    if (loc.entry.DIR_Attr & ATTR_DIRECTORY) {
        printf("Error: %s is a directory.\n", name);
        return;
    }
    OpenFile *file = findOpenFile(cwdCluster, name);
    if (file == NULL) {
        printf("Error: %s is not opened.\n", name);
        return;
    }
    if (!(file->mode & MODE_WRITE)) {
        printf("Error: %s is not opened for writing.\n", name);
        return;
    }
    if (len == 0) {
        return;
    }

    unsigned long long endPos = (unsigned long long)file->offset + len;
    if (endPos > 0xFFFFFFFFULL) {
        printf("Error: writing to %s would make it larger than the maximum file size.\n", name);
        return;
    }

    // Make sure the disk has room before changing anything
    unsigned int clusterBytes = bytesPerCluster();
    unsigned int oldSize = loc.entry.DIR_FileSize;
    unsigned int haveClusters = (oldSize + clusterBytes - 1) / clusterBytes;
    unsigned int needClusters = (unsigned int)((endPos + clusterBytes - 1) / clusterBytes);

    if (needClusters > haveClusters && !hasFreeClusters(needClusters - haveClusters)) {
        printf("Error: not enough free space to write to %s.\n", name);
        return;
    }

    unsigned int firstCluster = entryFirstCluster(&loc.entry);

    if (writeFileData(&firstCluster, file->offset, text, len) != 0) {
        printf("Error: failed to write to %s.\n", name);
        return;
    }

    // Update the directory entry: size, first cluster (if the file was empty) and timestamps
    if (endPos > oldSize) {
        loc.entry.DIR_FileSize = (unsigned int)endPos;
    }
    loc.entry.DIR_FstClusHi = (unsigned short)(firstCluster >> 16);
    loc.entry.DIR_FstClusLo = (unsigned short)(firstCluster & 0xFFFF);
    loc.entry.DIR_Attr |= ATTR_ARCHIVE;
    stampModified(&loc.entry);
    if (writeEntry(&loc) != 0) {
        printf("Error: failed to update the directory entry of %s.\n", name);
        return;
    }
    file->offset = (unsigned int)endPos;
}

// Renames the entry at srcLoc to newName (which must not exist in the directory yet)
static void renameEntry(DirLoc *srcLoc, const char *newName) {
    unsigned char shortName[11];
    char reason[64];

    if (makeShortName(newName, shortName, reason, sizeof(reason)) != 0) {
        printf("Error: cannot rename to %s: %s.\n", newName, reason);
        return;
    }
    // The old long name would no longer match the new short name, so remove it
    if (deleteLongNameEntries(cwdCluster, srcLoc) != 0) {
        printf("Error: failed to rename the entry.\n");
        return;
    }
    memcpy(srcLoc->entry.DIR_Name, shortName, 11);
    if (!(srcLoc->entry.DIR_Attr & ATTR_DIRECTORY)) {
        srcLoc->entry.DIR_Attr |= ATTR_ARCHIVE;
    }
    if (writeEntry(srcLoc) != 0) {
        printf("Error: failed to rename the entry.\n");
    }
}

// Points the ".." entry of the directory starting at dirCluster to newParent.
// A parent that is the root directory is stored as cluster 0.
static int updateDotDot(unsigned int dirCluster, unsigned int newParent) {
    DirLoc dotdot;
    unsigned int stored = (newParent == bpb.BPB_RootClus) ? 0 : newParent;

    if (!findEntry(dirCluster, "..", &dotdot)) {
        return -1;
    }
    dotdot.entry.DIR_FstClusHi = (unsigned short)(stored >> 16);
    dotdot.entry.DIR_FstClusLo = (unsigned short)(stored & 0xFFFF);
    return writeEntry(&dotdot);
}

// Moves the entry at srcLoc into the directory described by destDir
static void moveEntry(DirLoc *srcLoc, const DIR *destDir) {
    unsigned int destCluster = entryFirstCluster(destDir);
    char name[12];
    DirLoc newLoc;

    if (destCluster == 0) {
        destCluster = bpb.BPB_RootClus;  // ".." of a first-level directory points to the root
    }
    cleanDirName(srcLoc->entry.DIR_Name, name);
    if (findEntry(destCluster, name, NULL)) {
        printf("Error: %s already exists in the destination directory.\n", name);
        return;
    }
    if (findFreeSlot(destCluster, &newLoc) != 0) {
        printf("Error: no free space in the destination directory for %s.\n", name);
        return;
    }

    // Write the new entry first so a failure never loses the file
    newLoc.entry = srcLoc->entry;
    int failed = writeEntry(&newLoc);

    if (!failed && (srcLoc->entry.DIR_Attr & ATTR_DIRECTORY)) {
        failed = updateDotDot(entryFirstCluster(&srcLoc->entry), destCluster);
    }
    if (failed) {
        printf("Error: failed to move %s.\n", name);
        return;
    }

    // Remove the old entry (and its long name entries) by marking them deleted
    if (deleteLongNameEntries(cwdCluster, srcLoc) != 0) {
        printf("Error: failed to remove the old entry of %s.\n", name);
        return;
    }
    srcLoc->entry.DIR_Name[0] = 0xE5;
    if (writeEntry(srcLoc) != 0) {
        printf("Error: failed to remove the old entry of %s.\n", name);
    }
}

// mv [FILENAME/DIRNAME] [NEW_FILENAME/DIRECTORY]: moves an entry into an existing directory
// or, if the target does not exist, renames it
void cmdMv(tokenlist *tokens) {
    if (tokens->size != 3) {
        printf("Error: Usage: mv [FILENAME/DIRNAME] [NEW_FILENAME/DIRECTORY]\n");
        return;
    }

    char *src = tokens->items[1];
    char *dest = tokens->items[2];
    DirLoc srcLoc;
    DirLoc destLoc;

    if (strcmp(src, ".") == 0 || strcmp(src, "..") == 0) {
        printf("Error: '%s' cannot be moved.\n", src);
        return;
    }
    if (!findEntry(cwdCluster, src, &srcLoc)) {
        printf("Error: %s does not exist.\n", src);
        return;
    }
    if (findOpenFile(cwdCluster, src) != NULL) {
        printf("Error: %s is opened. Close it before moving it.\n", src);
        return;
    }

    if (!findEntry(cwdCluster, dest, &destLoc)) {
        renameEntry(&srcLoc, dest);
        return;
    }
    if (!(destLoc.entry.DIR_Attr & ATTR_DIRECTORY)) {
        printf("Error: %s is a file.\n", dest);
        return;
    }
    if (destLoc.cluster == srcLoc.cluster && destLoc.index == srcLoc.index) {
        printf("Error: cannot move %s into itself.\n", src);
        return;
    }
    moveEntry(&srcLoc, &destLoc.entry);
}
