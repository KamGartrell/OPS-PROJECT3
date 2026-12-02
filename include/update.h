#pragma once

#include "lexer.h"

// Command functions for updating files and directory entries
void cmdWrite(tokenlist *tokens);
void cmdMv(tokenlist *tokens);

