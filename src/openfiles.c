#include "openfiles.h"
#include "dirutil.h"
#include <stdlib.h>
#include <string.h>

OpenFile openFiles[MAX_OPEN_FILES];

// Returns the open file table entry for name inside dirCluster, or NULL if it is not open
OpenFile *findOpenFile(unsigned int dirCluster, const char *name) {
    for (int i = 0; i < MAX_OPEN_FILES; i++) {
        if (openFiles[i].inUse && openFiles[i].dirCluster == dirCluster &&
            strEqNocase(openFiles[i].name, name)) {
            return &openFiles[i];
        }
    }
    return NULL;
}

// Parses a non-negative decimal number. Returns 0 on success, -1 if text is not a valid number.
int parseUnsigned(const char *text, unsigned long *value) {
    char *end = NULL;

    if (text[0] < '0' || text[0] > '9') {
        return -1;
    }
    unsigned long parsed = strtoul(text, &end, 10);
    if (*end != '\0' || parsed > 0xFFFFFFFFUL) {
        return -1;
    }
    *value = parsed;
    return 0;
}

// Converts a flag such as -r or -wr into MODE_ bits. Returns 0 if the flag is invalid.
static int parseMode(const char *flag) {
    if (strcmp(flag, "-r") == 0) {
        return MODE_READ;
    }
    if (strcmp(flag, "-w") == 0) {
        return MODE_WRITE;
    }
    if (strcmp(flag, "-rw") == 0 || strcmp(flag, "-wr") == 0) {
        return MODE_READ | MODE_WRITE;
    }
    return 0;
}

// open [FILENAME] [FLAGS]: adds a file in the current directory to the open file table
void cmdOpen(tokenlist *tokens) {
    if (tokens->size != 3) {
        printf("Error: Usage: open [FILENAME] [FLAGS]\n");
        return;
    }

    char *name = tokens->items[1];
    char *flag = tokens->items[2];
    int mode = parseMode(flag);
    DirLoc loc;

    if (mode == 0) {
        printf("Error: invalid mode %s (use -r, -w, -rw or -wr).\n", flag);
        return;
    }
    if (!findEntry(cwdCluster, name, &loc)) {
        printf("Error: %s does not exist.\n", name);
        return;
    }
    if (loc.entry.DIR_Attr & ATTR_DIRECTORY) {
        printf("Error: %s is a directory.\n", name);
        return;
    }
    if (findOpenFile(cwdCluster, name) != NULL) {
        printf("Error: %s is already opened.\n", name);
        return;
    }

    // Take the first free slot in the table
    for (int i = 0; i < MAX_OPEN_FILES; i++) {
        if (openFiles[i].inUse) {
            continue;
        }
        OpenFile *file = &openFiles[i];
        char cleanName[12];

        cleanDirName(loc.entry.DIR_Name, cleanName);
        file->inUse = 1;
        strcpy(file->name, cleanName);
        file->dirCluster = cwdCluster;
        file->mode = mode;
        snprintf(file->flag, sizeof(file->flag), "%s", flag);
        file->offset = 0;
        if (cwdPath[0] == '\0') {
            snprintf(file->path, sizeof(file->path), "%s/%s", imgName, cleanName);
        } else {
            snprintf(file->path, sizeof(file->path), "%s/%s/%s", imgName, cwdPath, cleanName);
        }
        return;
    }
    printf("Error: too many open files (maximum is %d).\n", MAX_OPEN_FILES);
}

// close [FILENAME]: removes a file in the current directory from the open file table
void cmdClose(tokenlist *tokens) {
    if (tokens->size != 2) {
        printf("Error: Usage: close [FILENAME]\n");
        return;
    }

    char *name = tokens->items[1];

    if (!findEntry(cwdCluster, name, NULL)) {
        printf("Error: %s does not exist.\n", name);
        return;
    }
    OpenFile *file = findOpenFile(cwdCluster, name);
    if (file == NULL) {
        printf("Error: %s is not opened.\n", name);
        return;
    }
    memset(file, 0, sizeof(OpenFile));
}

// lsof: lists every opened file with its index, name, mode, offset and path
void cmdLsof(tokenlist *tokens) {
    if (tokens->size != 1) {
        printf("Error: lsof takes no arguments.\n");
        return;
    }

    int count = 0;

    for (int i = 0; i < MAX_OPEN_FILES; i++) {
        if (!openFiles[i].inUse) {
            continue;
        }
        if (count == 0) {
            printf("%-6s %-12s %-5s %-10s %s\n", "INDEX", "NAME", "MODE", "OFFSET", "PATH");
        }
        printf("%-6d %-12s %-5s %-10u %s\n", i, openFiles[i].name, openFiles[i].flag,
               openFiles[i].offset, openFiles[i].path);
        count++;
    }
    if (count == 0) {
        printf("No files are currently opened.\n");
    }
}

// lseek [FILENAME] [OFFSET]: sets the offset used by the next read or write of an opened file
void cmdLseek(tokenlist *tokens) {
    if (tokens->size != 3) {
        printf("Error: Usage: lseek [FILENAME] [OFFSET]\n");
        return;
    }

    char *name = tokens->items[1];
    unsigned long newOffset = 0;
    DirLoc loc;

    if (parseUnsigned(tokens->items[2], &newOffset) != 0) {
        printf("Error: invalid offset %s.\n", tokens->items[2]);
        return;
    }
    if (!findEntry(cwdCluster, name, &loc)) {
        printf("Error: %s does not exist.\n", name);
        return;
    }
    OpenFile *file = findOpenFile(cwdCluster, name);
    if (file == NULL) {
        printf("Error: %s is not opened.\n", name);
        return;
    }
    if (newOffset > loc.entry.DIR_FileSize) {
        printf("Error: offset %lu is larger than the size of %s (%u bytes).\n", newOffset,
               name, loc.entry.DIR_FileSize);
        return;
    }
    file->offset = (unsigned int)newOffset;
}
