#pragma once

#include "lexer.h"

// The project guarantees at most 10 files are opened at once
#define MAX_OPEN_FILES 10

// Access mode bits for an open file
#define MODE_READ  0x1
#define MODE_WRITE 0x2

// One entry in the open file table. A file is identified by the cluster of the
// directory that contains it plus its name. The size and first cluster are NOT
// cached here, so they are always looked up from the directory entry (a write
// may change them).
typedef struct {
    int inUse;
    char name[12];          // upper case, trailing spaces removed
    unsigned int dirCluster;
    int mode;               // MODE_READ and/or MODE_WRITE
    char flag[4];           // flag as typed by the user: -r, -w, -rw or -wr
    unsigned int offset;
    char path[1300];        // image name followed by the path of the file
} OpenFile;

extern OpenFile openFiles[MAX_OPEN_FILES];

// Helpers shared by commands that need to know which files are open
OpenFile *findOpenFile(unsigned int dirCluster, const char *name);
int parseUnsigned(const char *text, unsigned long *value);

// Command functions for opening files and tracking their state
void cmdOpen(tokenlist *tokens);
void cmdClose(tokenlist *tokens);
void cmdLsof(tokenlist *tokens);
void cmdLseek(tokenlist *tokens);
