# FAT32 File System Utility

A user-space, shell-like utility written in C that mounts a FAT32 image file and
lets the user navigate and modify it (create, read, update and delete files and
directories) without corrupting the image. All changes are written directly to
the image file and persist after the program exits.

## Group Members
Alexander Petrov - ACP22M

## Division of Labor

### Part 1: Mounting the Image
- **Responsibilities**: Parse the command-line argument and open the image, read and
  validate the boot sector (BPB), compute region offsets and cluster counts, implement
  the shell prompt and command dispatch, and the `info` and `exit` commands.
- **Assigned to**: Alexander Petrov

### Part 2: Navigation
- **Responsibilities**: Directory traversal across cluster chains, short-name
  conversion, tracking the current working directory and prompt path, and the `cd`
  and `ls` commands.
- **Assigned to**: Alexander Petrov

### Part 3: Create
- **Responsibilities**: Free-cluster allocation, adding directory entries (growing a
  directory by a cluster when it is full), creating "." and ".." entries, and the
  `mkdir` and `creat` commands.
- **Assigned to**: Alexander Petrov

### Part 4: Read
- **Responsibilities**: The open file table, mode flags, and reading file data across
  cluster chains; the `open`, `close`, `lsof`, `lseek` and `read` commands.
- **Assigned to**: Alexander Petrov

### Part 5: Update
- **Responsibilities**: Writing file data at an offset and extending the cluster chain
  as needed, updating size and timestamps in the directory entry; the `write` and
  `mv` commands (rename and move into a directory).
- **Assigned to**:Alexander Petrov

### Part 6: Delete
- **Responsibilities**: Freeing cluster chains in every FAT copy, marking directory
  entries deleted (including any long-name entries), emptiness and open-file checks;
  the `rm` and `rmdir` commands.
- **Assigned to**:Alexander Petrov

## File Listing
```
filesys/
│
├── src/
│   ├── main.c             # argument check, mount, shell loop, command dispatch
│   ├── lexer.c            # input reading and tokenizing (from starter code)
│   ├── fat32.c            # mounting, BPB, FAT read/write, cluster allocation
│   ├── directory.c        # short names, directory entries, cwd state
│   ├── open_files.c       # open file table
│   ├── file_io.c          # reading/writing file data across cluster chains
│   ├── command_utils.c    # shared argument validation
│   ├── cmd_mount.c        # Part 1: info, exit
│   ├── cmd_navigation.c   # Part 2: cd, ls
│   ├── cmd_create.c       # Part 3: mkdir, creat
│   ├── cmd_read.c         # Part 4: open, close, lsof, lseek, read
│   ├── cmd_update.c       # Part 5: write, mv
│   └── cmd_delete.c       # Part 6: rm, rmdir
│
├── include/
│   ├── lexer.h
│   ├── fat32.h
│   ├── directory.h
│   ├── open_files.h
│   ├── file_io.h
│   └── commands.h
│
├── README.md
└── Makefile
```

## How to Compile & Execute

### Requirements
- **Compiler**: `gcc` (C99). Only the standard C library is used.
- **Dependencies**: None.

### Compilation
```bash
make
```
This builds the executable `bin/filesys` (object files go in `obj/`).
`make clean` removes both directories.

### Execution
```bash
./bin/filesys fat32.img
```
This mounts `fat32.img` and opens the shell. The prompt shows the image name
and the current path, e.g. `fat32.img/>` at the root or `fat32.img/RED/>`
inside `RED`. `make run` does the same with `fat32.img` in the current directory.

### Commands
| Command | Description |
|---|---|
| `info` | Print root cluster, bytes/sector, sectors/cluster, data clusters, FAT entries, image size |
| `exit` | Close all files and the image, then quit |
| `cd DIRNAME` | Change into a directory in the cwd (`..` goes up) |
| `ls` | List the cwd, including `.` and `..` |
| `mkdir DIRNAME` | Create a directory |
| `creat FILENAME` | Create an empty file |
| `open FILENAME -r\|-w\|-rw\|-wr` | Open a file (offset starts at 0) |
| `close FILENAME` | Close an open file |
| `lsof` | List open files (index, name, mode, offset, path) |
| `lseek FILENAME OFFSET` | Set a file's offset |
| `read FILENAME SIZE` | Print SIZE bytes from the offset (stops at end of file) |
| `write FILENAME "STRING"` | Write STRING at the offset, extending the file if needed |
| `mv SOURCE DEST` | Move into DEST if it is a directory, otherwise rename to DEST |
| `rm FILENAME` | Delete a file and free its clusters |
| `rmdir DIRNAME` | Delete an empty directory and free its cluster(s) |

## Bugs
- No known bugs. The implementation was checked with `fsck.fat -n` after creating,
  writing, moving and deleting, and with `valgrind` (no leaks or memory errors).

## Extra Credit
- None attempted.

## Considerations
- **Names**: names are case-insensitive and stored in upper case, as FAT requires.
  A name may have up to 8 characters plus an optional `.EXT` of up to 3; anything
  longer or containing characters FAT does not allow is rejected with an error.
  Long-name entries already on the image are skipped when listing and searching.
- **Integrity**: every FAT update is written to all FAT copies, and the reserved
  top 4 bits of each entry are preserved. The FSInfo free-cluster count and
  next-free hint are kept up to date. When a cluster is allocated it is zeroed and
  marked end-of-chain before it is linked to the previous cluster.
- **Deleting**: `rm`/`rmdir` free the cluster chain first, then mark the entry
  deleted (`0x00` if no entries follow it, otherwise `0xE5`). Any long-name entries
  belonging to the deleted entry are also marked deleted so no orphans are left.
- **mv**: a new entry is written in the destination before the old one is removed.
  Moving a directory also updates its `..` entry to point at the new parent.
  Open files cannot be moved, nor can directories that contain open files.
- **Open files** are identified by their directory and name, so files with the same
  name in different directories can be open at the same time (limit 10). The `lsof`
  path is the directory the file was opened from.
- **write** takes the text between the opening and closing quotes exactly, including
  spaces; no newline is added.
- **lseek** rejects an offset larger than the file size and leaves the offset unchanged.
- Reaching end of input (Ctrl-D) closes the image the same way `exit` does.
