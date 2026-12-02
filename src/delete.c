#include "delete.h"
#include "dirutil.h"
#include "openfiles.h"
#include <string.h>

// Marks every cluster of a chain as free, starting at firstCluster.
// An empty file has first cluster 0, so nothing is freed for it.
static void freeClusterChain(unsigned int firstCluster) {
    unsigned int cluster = firstCluster;

    while (cluster >= 2 && cluster < EOC_THRESHOLD) {
        unsigned int next = getNextCluster(cluster);  // read before the entry is cleared

        freeCluster(cluster);
        cluster = next;
    }
}

// Deletes the directory entry at loc in the current directory, along with the long name
// entries that belong to it. Returns 0 on success, -1 on an I/O error.
static int removeDirEntry(DirLoc *loc) {
    if (deleteLongNameEntries(cwdCluster, loc) != 0) {
        return -1;
    }
    loc->entry.DIR_Name[0] = 0xE5;
    return writeEntry(loc);
}

// Returns 1 if any opened file lives directly inside the directory starting at dirCluster
static int hasOpenFileIn(unsigned int dirCluster) {
    for (int i = 0; i < MAX_OPEN_FILES; i++) {
        if (openFiles[i].inUse && openFiles[i].dirCluster == dirCluster) {
            return 1;
        }
    }
    return 0;
}

// Returns 1 if the directory starting at dirCluster holds nothing except "." and "..".
// Deleted entries, long name entries and the volume label do not count.
static int isDirectoryEmpty(unsigned int dirCluster) {
    unsigned int entriesPerCluster = bytesPerCluster() / DIR_ENTRY_SIZE;
    unsigned int cluster = dirCluster;
    DIR entry;
    char name[12];

    while (cluster >= 2 && cluster < EOC_THRESHOLD) {
        for (unsigned int i = 0; i < entriesPerCluster; i++) {
            fseek(fp, clusterToOffset(cluster) + (long)i * DIR_ENTRY_SIZE, SEEK_SET);
            if (fread(&entry, sizeof(DIR), 1, fp) != 1) {
                return 0;  // if the directory cannot be read, do not risk deleting it
            }
            if (entry.DIR_Name[0] == 0x00) {
                return 1;
            }
            if (entry.DIR_Name[0] == 0xE5 || (entry.DIR_Attr & ATTR_VOLUME_ID)) {
                continue;
            }
            cleanDirName(entry.DIR_Name, name);
            if (strcmp(name, ".") != 0 && strcmp(name, "..") != 0) {
                return 0;
            }
        }
        cluster = getNextCluster(cluster);
    }
    return 1;
}

// rm [FILENAME]: deletes a closed file from the current directory and frees its clusters
void cmdRm(tokenlist *tokens) {
    if (tokens->size != 2) {
        printf("Error: Usage: rm [FILENAME]\n");
        return;
    }

    char *name = tokens->items[1];
    DirLoc loc;

    if (!findEntry(cwdCluster, name, &loc)) {
        printf("Error: %s does not exist.\n", name);
        return;
    }
    if (loc.entry.DIR_Attr & ATTR_DIRECTORY) {
        printf("Error: %s is a directory (use rmdir).\n", name);
        return;
    }
    if (findOpenFile(cwdCluster, name) != NULL) {
        printf("Error: %s is opened. Close it before deleting it.\n", name);
        return;
    }

    // Remove the entry first, so a failure can only leak clusters, never leave an entry
    // that points at free clusters
    unsigned int firstCluster = entryFirstCluster(&loc.entry);

    if (removeDirEntry(&loc) != 0) {
        printf("Error: failed to delete %s.\n", name);
        return;
    }
    freeClusterChain(firstCluster);
}

// rmdir [DIRNAME]: deletes an empty directory from the current directory
void cmdRmdir(tokenlist *tokens) {
    if (tokens->size != 2) {
        printf("Error: Usage: rmdir [DIRNAME]\n");
        return;
    }

    char *name = tokens->items[1];
    DirLoc loc;

    if (strcmp(name, ".") == 0 || strcmp(name, "..") == 0) {
        printf("Error: '%s' cannot be removed.\n", name);
        return;
    }
    if (!findEntry(cwdCluster, name, &loc)) {
        printf("Error: %s does not exist.\n", name);
        return;
    }
    if (!(loc.entry.DIR_Attr & ATTR_DIRECTORY)) {
        printf("Error: %s is not a directory.\n", name);
        return;
    }

    unsigned int dirCluster = entryFirstCluster(&loc.entry);

    if (hasOpenFileIn(dirCluster)) {
        printf("Error: a file in %s is opened. Close it before removing the directory.\n", name);
        return;
    }
    if (!isDirectoryEmpty(dirCluster)) {
        printf("Error: %s is not empty.\n", name);
        return;
    }
    if (removeDirEntry(&loc) != 0) {
        printf("Error: failed to remove %s.\n", name);
        return;
    }
    freeClusterChain(dirCluster);
}
