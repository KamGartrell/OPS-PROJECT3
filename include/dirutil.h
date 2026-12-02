#pragma once

#include "fat32.h"

// Attribute for a regular file (archive bit set, as created by most OSes)
#define ATTR_ARCHIVE   0x20

// Most long-name entries that can belong to one short entry (255 characters, 13 per entry)
#define MAX_LONG_NAME_ENTRIES 20

// Size of a directory entry on disk and the value written to mark end-of-chain
#define DIR_ENTRY_SIZE 32
#define FAT_EOC        0x0FFFFFFF

// Location of a directory entry inside the image
typedef struct {
    DIR entry;             // copy of the entry
    unsigned int cluster;  // cluster of the directory that holds the entry
    unsigned int index;    // index of the entry inside that cluster
} DirLoc;

// ---- FAT helpers ----
unsigned int totalDataClusters(void);
unsigned int bytesPerCluster(void);
int writeFatEntry(unsigned int cluster, unsigned int value);
unsigned int allocCluster(void);
int freeCluster(unsigned int cluster);
int zeroCluster(unsigned int cluster);
void adjustFsInfoFreeCount(int delta);

// ---- Directory helpers ----
int makeShortName(const char *name, unsigned char out[11], char *errMsg, size_t errLen);
int findEntry(unsigned int dirCluster, const char *name, DirLoc *loc);
int findFreeSlot(unsigned int dirCluster, DirLoc *loc);
int writeEntry(const DirLoc *loc);
void fillEntry(DIR *entry, const unsigned char name[11], unsigned char attr,
               unsigned int firstCluster, unsigned int size);
unsigned int entryFirstCluster(const DIR *entry);
void stampModified(DIR *entry);
int deleteLongNameEntries(unsigned int dirCluster, const DirLoc *shortLoc);

