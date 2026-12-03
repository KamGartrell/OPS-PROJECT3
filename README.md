# FAT32 File System Utility

A C-based, shell-like utility for reading, navigating, and modifying FAT32 file system images without corrupting the disk image. It supports mounting an image, inspecting boot sector metadata, navigating directories, creating and deleting files/directories, and performing file I/O.

## Group Members
- **Kameryn Gartrell**: ksg22b@fsu.edu
- **Matthew Chen**: mc23c@fsu.edu
- **Tyler Dussault**: tjd22@fsu.edu

## Division of Labor

### Part 1: Mounting the Image
- **Responsibilities**: Mounted the FAT32 image, parsed the Boot Sector (BPB), built the shell loop and prompt, and implemented `info` and `exit`.
- **Assigned to**: Kameryn Gartrell

### Part 2: Navigation
- **Responsibilities**: Implemented FAT cluster traversal, directory entry parsing, and the `ls` and `cd` commands with path tracking and error handling.
- **Assigned to**: Kameryn Gartrell

### Part 3: Create
- **Responsibilities**: Wrote the shared FAT/directory helpers (`dirutil`): FAT writes to every FAT copy, free-cluster allocation, FSInfo free count upkeep, directory entry lookup, free-slot search (growing the directory when full) and 8.3 name conversion. Implemented `mkdir` (allocates a cluster and writes `.`/`..`) and `creat` (0-byte file entry).
- **Assigned to**: Matthew Chen

### Part 4: Read
- **Responsibilities**: Implemented the open file table (max 10 files, keyed by directory cluster + name) and the `open`, `close`, `lsof`, `lseek` and `read` commands. `read` follows the FAT cluster chain and clamps reads to the end of the file.
- **Assigned to**: Matthew Chen

### Part 5: Update
- **Responsibilities**: Implemented `write` (writes a quoted string at the open file's offset, growing the cluster chain and updating the directory entry as needed) and `mv` (renames an entry or moves it into a directory, updating `..` for moved directories and removing leftover long-name entries). Added quoted-argument parsing to the tokenizer.
- **Assigned to**: Tyler Dussault

### Part 6: Delete
- **Responsibilities**: Implemented `rm` (removes the directory entry and frees the file's cluster chain) and `rmdir` (removes an empty directory with no opened files inside), with errors for missing, wrong-type and opened targets.
- **Assigned to**: Tyler Dussault

## File Listing
```
filesys/
│
├── src/
│ ├── lexer.c
│ ├── fat32.c
│ ├── dirutil.c
│ ├── create.c
│ ├── openfiles.c
│ ├── read.c
│ ├── update.c
│ ├── delete.c
│ └── main.c
│
├── include/
│ ├── lexer.h
| ├── update.h
| ├── delete.h
│ ├── fat32.h
│ ├── dirutil.h
│ ├── create.h
│ ├── openfiles.h
│ └── read.h
│
├── README.md
└── Makefile

## How to Compile & Execute

```
### Requirements
- **Compiler**: `gcc` (C99 standard)
- **Dependencies**: Standard C library only

### Compilation
```bash
make
```
This compiles all source files in `src/` and produces the `filesys` executable in the `bin/` directory. To remove object files and the executable, run `make clean`.

### Execution
```bash
./bin/filesys [FAT32_IMAGE]
```
## Bugs
- None known.

## Considerations
- Github Copilot helped with syntax formatting and documentation
- Google Gemini helped with documentation and help with architecture/concepts of project