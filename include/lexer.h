#pragma once

#include <stdlib.h>
#include <stdbool.h>

// Structure to hold a list of tokens
typedef struct {
    char ** items;
    size_t size;
} tokenlist;

// Function declarations for token management
char * getInput(void);
tokenlist * getTokens(char *input);
tokenlist * newTokenlist(void);
void addToken(tokenlist *tokens, char *item);
void freeTokens(tokenlist *tokens);
