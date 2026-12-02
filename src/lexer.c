#include "lexer.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Function to read a line of input from the user, handling lines longer than 4 characters.
// Returns NULL when the end of the input is reached and no more data is available.
char *getInput(void) {
	char *buffer = NULL;
	int bufsize = 0;
	int gotData = 0;
	char line[5];

	// Read input in chunks of 4 characters until a newline is encountered
	while (fgets(line, 5, stdin) != NULL) {
		int addBy = 0;
		gotData = 1;
		char *newln = strchr(line, '\n');
		if (newln != NULL)
			addBy = newln - line;
		else
			addBy = 5 - 1;
		buffer = (char *)realloc(buffer, bufsize + addBy);
		memcpy(&buffer[bufsize], line, addBy);
		bufsize += addBy;
		if (newln != NULL)
			break;
	}
	if (!gotData) {
		return NULL;
	}
	buffer = (char *)realloc(buffer, bufsize + 1);
	buffer[bufsize] = 0;
	return buffer;
}

// Function to create a new tokenlist structure
tokenlist *newTokenlist(void) {
	tokenlist *tokens = (tokenlist *)malloc(sizeof(tokenlist));
	tokens->size = 0;
	tokens->items = (char **)malloc(sizeof(char *));
	tokens->items[0] = NULL; /* make NULL terminated */
	return tokens;
}

// Function to add a token to the tokenlist
void addToken(tokenlist *tokens, char *item) {
	int i = tokens->size;

	tokens->items = (char **)realloc(tokens->items, (i + 2) * sizeof(char *));
	tokens->items[i] = (char *)malloc(strlen(item) + 1);
	tokens->items[i + 1] = NULL;
	strcpy(tokens->items[i], item);

	tokens->size += 1;
}

// Function to tokenize the input string into a tokenlist.
// Tokens are separated by whitespace. Text inside double quotes is kept together as a
// single token (spaces included) and the quotes themselves are not part of the token.
tokenlist *getTokens(char *input) {
	size_t len = strlen(input);
	char *tok = (char *)malloc(len + 1);
	tokenlist *tokens = newTokenlist();
	size_t i = 0;

	while (i < len) {
		size_t n = 0;

		while (i < len && isspace((unsigned char)input[i]))
			i++;
		if (i >= len)
			break;

		if (input[i] == '"') {
			i++;  // skip the opening quote
			while (i < len && input[i] != '"')
				tok[n++] = input[i++];
			if (i < len)
				i++;  // skip the closing quote
		} else {
			while (i < len && !isspace((unsigned char)input[i]))
				tok[n++] = input[i++];
		}
		tok[n] = '\0';
		addToken(tokens, tok);
	}
	free(tok);
	return tokens;
}

// Function to free the memory allocated for a tokenlist
void freeTokens(tokenlist *tokens) {
	for (size_t i = 0; i < tokens->size; i++)
		free(tokens->items[i]);
	free(tokens->items);
	free(tokens);
}
