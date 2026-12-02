#include "create.h"
#include "delete.h"
#include "fat32.h"
#include "lexer.h"
#include "openfiles.h"
#include "read.h"
#include "update.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Main function that initializes the FAT32 file system and handles user commands
int main(int argc, char *argv[]) {
    if (argc != 2) {
        printf("invalid number of arguments.\n");
        return -1;
    }

    if (mountFat32(argv[1]) != 0) {
        printf("%s does not exist.\n", argv[1]);
        return -1;
    }
    
    // Main command loop to process user input
    while (1) {
        if (cwdPath[0] == '\0') {
            printf("%s/> ", imgName);
        } else {
            printf("%s/%s/> ", imgName, cwdPath);
        }

        char *input = getInput();
        if (input == NULL) {
            // End of input (e.g. Ctrl-D): leave the shell like "exit" would
            printf("\n");
            break;
        }
        tokenlist *tokens = getTokens(input);

        // Process the command based on the first token
        if (tokens->size > 0) {
            char *cmd = tokens->items[0];
            // Handle the "exit" command to terminate the program
            if (strcmp(cmd, "exit") == 0) {
                free(input);
                freeTokens(tokens);
                break;
            } else if (strcmp(cmd, "info") == 0) {
                wrapper(cmdInfo, tokens);
            } else if (strcmp(cmd, "ls") == 0) {
                wrapper(cmdls, tokens);
            } else if (strcmp(cmd, "cd") == 0) {
                wrapper(cmdCd, tokens);
            } else if (strcmp(cmd, "mkdir") == 0) {
                wrapper(cmdMkdir, tokens);
            } else if (strcmp(cmd, "creat") == 0) {
                wrapper(cmdCreat, tokens);
            } else if (strcmp(cmd, "open") == 0) {
                wrapper(cmdOpen, tokens);
            } else if (strcmp(cmd, "close") == 0) {
                wrapper(cmdClose, tokens);
            } else if (strcmp(cmd, "lsof") == 0) {
                wrapper(cmdLsof, tokens);
            } else if (strcmp(cmd, "lseek") == 0) {
                wrapper(cmdLseek, tokens);
            } else if (strcmp(cmd, "read") == 0) {
                wrapper(cmdRead, tokens);
            } else if (strcmp(cmd, "write") == 0) {
                wrapper(cmdWrite, tokens);
            } else if (strcmp(cmd, "mv") == 0) {
                wrapper(cmdMv, tokens);
            } else if (strcmp(cmd, "rm") == 0) {
                wrapper(cmdRm, tokens);
            } else if (strcmp(cmd, "rmdir") == 0) {
                wrapper(cmdRmdir, tokens);
            } else {
                printf("Error: unknown command '%s'.\n", cmd);
            }
        }

        free(input);
        freeTokens(tokens);
    }

    fclose(fp);
    return 0;
}
