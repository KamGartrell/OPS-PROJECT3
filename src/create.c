#include "create.h"
#include "dirutil.h"
#include <string.h>

// Creates a new directory entry called name in the current working directory.
// On success the entry is written last, so a failure part way never leaves a
// half-created entry behind.
static void createDirectory(const char *name, const unsigned char shortName[11]) {
    DirLoc slot;
    DirLoc dot;
    unsigned int parent = (cwdCluster == bpb.BPB_RootClus) ? 0 : cwdCluster;
    unsigned int newCluster = allocCluster();

    if (newCluster == 0) {
        printf("Error: no free clusters available to create %s.\n", name);
        return;
    }
    if (findFreeSlot(cwdCluster, &slot) != 0) {
        freeCluster(newCluster);
        printf("Error: no free space in the current directory for %s.\n", name);
        return;
    }

    // The new cluster starts with the "." and ".." entries
    const unsigned char dotName[11] = {'.', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' '};
    const unsigned char dotdotName[11] = {'.', '.', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' '};

    dot.cluster = newCluster;
    dot.index = 0;
    fillEntry(&dot.entry, dotName, ATTR_DIRECTORY, newCluster, 0);
    int failed = writeEntry(&dot);

    dot.index = 1;
    fillEntry(&dot.entry, dotdotName, ATTR_DIRECTORY, parent, 0);
    failed |= writeEntry(&dot);

    fillEntry(&slot.entry, shortName, ATTR_DIRECTORY, newCluster, 0);
    failed |= writeEntry(&slot);

    if (failed) {
        printf("Error: failed to write directory %s to the image.\n", name);
    }
}

// mkdir [DIRNAME]: creates a directory in the current working directory
void cmdMkdir(tokenlist *tokens) {
    if (tokens->size != 2) {
        printf("Error: Usage: mkdir [DIRNAME]\n");
        return;
    }

    char *name = tokens->items[1];
    unsigned char shortName[11];
    char reason[64];

    if (makeShortName(name, shortName, reason, sizeof(reason)) != 0) {
        printf("Error: cannot create %s: %s.\n", name, reason);
        return;
    }
    if (findEntry(cwdCluster, name, NULL)) {
        printf("Error: %s already exists.\n", name);
        return;
    }
    createDirectory(name, shortName);
}

// creat [FILENAME]: creates an empty (0 byte) file in the current working directory.
// An empty file owns no clusters, so its first cluster is 0.
void cmdCreat(tokenlist *tokens) {
    if (tokens->size != 2) {
        printf("Error: Usage: creat [FILENAME]\n");
        return;
    }

    char *name = tokens->items[1];
    unsigned char shortName[11];
    char reason[64];
    DirLoc slot;

    if (makeShortName(name, shortName, reason, sizeof(reason)) != 0) {
        printf("Error: cannot create %s: %s.\n", name, reason);
        return;
    }
    if (findEntry(cwdCluster, name, NULL)) {
        printf("Error: %s already exists.\n", name);
        return;
    }
    if (findFreeSlot(cwdCluster, &slot) != 0) {
        printf("Error: no free space in the current directory for %s.\n", name);
        return;
    }

    fillEntry(&slot.entry, shortName, ATTR_ARCHIVE, 0, 0);
    if (writeEntry(&slot) != 0) {
        printf("Error: failed to write file %s to the image.\n", name);
    }
}
