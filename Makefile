SRC := src
OBJ := obj
BIN := bin
EXECUTABLE := filesys
IMG ?= fat32.img

SRCS := $(wildcard $(SRC)/*.c)
OBJS := $(patsubst $(SRC)/%.c,$(OBJ)/%.o,$(SRCS))
DEPS := $(OBJS:.o=.d)
INCS := -Iinclude/
DIRS := $(OBJ)/ $(BIN)/
EXEC := $(BIN)/$(EXECUTABLE)

CC := gcc
CFLAGS := -g -Wall -std=c99 -MMD -MP $(INCS)
LDFLAGS :=

all: $(EXEC)

$(EXEC): $(OBJS)
	$(CC) $(OBJS) -o $(EXEC) $(LDFLAGS)

$(OBJ)/%.o: $(SRC)/%.c
	$(CC) $(CFLAGS) -c $< -o $@

# Usage: make run IMG=path/to/fat32.img
run: $(EXEC)
	$(EXEC) $(IMG)

clean:
	rm -f $(OBJ)/*.o $(OBJ)/*.d $(EXEC)

# Rebuild objects when a header they include changes
-include $(DEPS)

$(shell mkdir -p $(DIRS))

.PHONY: run clean all
