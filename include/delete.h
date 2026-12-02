#pragma once

#include "lexer.h"

// Command functions for deleting files and directories
void cmdRm(tokenlist *tokens);
void cmdRmdir(tokenlist *tokens);

