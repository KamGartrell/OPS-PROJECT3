#include "read.h"
#include "dirutil.h"
#include "openfiles.h"
#include <string.h>

#define READ_CHUNK 4096

// Prints up to count bytes of a file's data starting at offset, following the cluster chain.
// Returns the number of bytes actually printed.
static unsigned int printFileData(unsigned int firstCluster, unsigned int offset,
                                  unsigned int count) {
    unsigned int clusterBytes = bytesPerCluster();
    unsigned int cluster = firstCluster;
    unsigned int inCluster = offset % clusterBytes;
    unsigned int printed = 0;
    int lastChar = '\n';
    unsigned char buffer[READ_CHUNK];

    // Skip whole clusters that lie before the offset
    for (unsigned int skip = offset / clusterBytes; skip > 0; skip--) {
        if (cluster < 2 || cluster >= EOC_THRESHOLD) {
            break;
        }
        cluster = getNextCluster(cluster);
    }

    while (printed < count && cluster >= 2 && cluster < EOC_THRESHOLD) {
        unsigned int want = count - printed;
        unsigned int inThisCluster = clusterBytes - inCluster;

        if (want > inThisCluster) {
            want = inThisCluster;
        }
        while (want > 0) {
            unsigned int piece = want < READ_CHUNK ? want : READ_CHUNK;

            fseek(fp, clusterToOffset(cluster) + inCluster, SEEK_SET);
            size_t got = fread(buffer, 1, piece, fp);
            if (got == 0) {
                return printed;
            }
            fwrite(buffer, 1, got, stdout);
            lastChar = buffer[got - 1];
            printed += (unsigned int)got;
            inCluster += (unsigned int)got;
            want -= (unsigned int)got;
        }
        inCluster = 0;
        cluster = getNextCluster(cluster);
    }

    // Keep the next prompt on its own line
    if (printed > 0 && lastChar != '\n') {
        printf("\n");
    }
    return printed;
}

// read [FILENAME] [SIZE]: prints SIZE bytes (or up to end of file) starting at the file's offset
// and moves the offset forward by the number of bytes read
void cmdRead(tokenlist *tokens) {
    if (tokens->size != 3) {
        printf("Error: Usage: read [FILENAME] [SIZE]\n");
        return;
    }

    char *name = tokens->items[1];
    unsigned long size = 0;
    DirLoc loc;

    if (parseUnsigned(tokens->items[2], &size) != 0) {
        printf("Error: invalid size %s.\n", tokens->items[2]);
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
    OpenFile *file = findOpenFile(cwdCluster, name);
    if (file == NULL) {
        printf("Error: %s is not opened.\n", name);
        return;
    }
    if (!(file->mode & MODE_READ)) {
        printf("Error: %s is not opened for reading.\n", name);
        return;
    }

    // Never read past the end of the file
    unsigned int fileSize = loc.entry.DIR_FileSize;
    unsigned int available = file->offset < fileSize ? fileSize - file->offset : 0;
    unsigned int count = size < available ? (unsigned int)size : available;

    if (count == 0) {
        return;
    }
    file->offset += printFileData(entryFirstCluster(&loc.entry), file->offset, count);
}
