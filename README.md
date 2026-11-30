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
- **Responsibilities**: [Description]
- **Assigned to**: Tyler Dussault

### Part 6: Delete
- **Responsibilities**: [Description]
- **Assigned to**: Tyler Dussault

### Extra Credit
- **Responsibilities**: [Description]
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
│ └── main.c
│
├── include/
│ ├── lexer.h
│ ├── fat32.h
│ ├── dirutil.h
│ ├── create.h
│ ├── openfiles.h
│ └── read.h
│
├── README.md
└── Makefile
```
## How to Compile & Execute

### Requirements
- **Compiler**: e.g., `gcc` for C/C++, `rustc` for Rust.
- **Dependencies**: List any libraries or frameworks necessary (rust only).

### Compilation
For a C/C++ example:
```bash
make
```
This will build the executable in ...
### Execution
```bash
make run
```
This will run the program ...

## Bugs
- **Bug 1**: This is bug 1.
- **Bug 2**: This is bug 2.
- **Bug 3**: This is bug 3.

## Extra Credit
- **Extra Credit 1**: [Extra Credit Option]
- **Extra Credit 2**: [Extra Credit Option]
- **Extra Credit 3**: [Extra Credit Option]

## Considerations
[Description]
