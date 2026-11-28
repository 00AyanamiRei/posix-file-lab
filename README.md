# copymaster

`copymaster` is an educational C command-line utility for copying files and demonstrating low-level file operations on POSIX-compatible systems. It uses file descriptors and system calls such as `open`, `read`, `write`, `lseek`, `stat`, and `chmod`.

## Features

The program accepts source and destination paths and supports several modes, including regular, byte-by-byte (`--slow`), and buffered (`--fast`) copying; creating and appending to files; inode checks; changing file permissions; creating hard links; deleting the source after copying; changing file size; and attempting to create sparse files. The `--directory` mode writes a text listing of directory entries.

## Requirements

- A POSIX-compatible operating system (for example, Linux)
- GCC
- GNU Make

## Build

Run the following command from the project root:

```sh
make
```

This creates the `copymaster` executable. To remove the object files and executable:

```sh
make clean
```

## Usage

```text
./copymaster [OPTIONS]... SOURCE DEST
```

Examples:

```sh
# Copy a file using the default mode
./copymaster input.txt output.txt

# Copy one byte at a time
./copymaster --slow input.txt output.txt

# Create the destination with the specified octal permissions
./copymaster --create 0644 input.txt output.txt

# Append to an existing destination file
./copymaster --append input.txt output.txt

# Create a hard link
./copymaster --link input.txt hardlink.txt
```

## Options

| Option | Argument | Description |
|---|---|---|
| `-f`, `--fast` | — | Copy using the `fast` mode |
| `-s`, `--slow` | — | Copy one byte at a time |
| `-c`, `--create` | `MODE` | Create the destination file with the specified permissions |
| `-o`, `--overwrite` | — | Overwrite an existing destination file |
| `-a`, `--append` | — | Append data to the destination file |
| `-l`, `--lseek` | `X,POS1,POS2,COUNT` | Copy part of a file using seek positions |
| `-D`, `--directory` | required argument | Write a listing of directory `SOURCE` to `DEST` |
| `-d`, `--delete` | — | Copy the file and then delete the source |
| `-m`, `--chmod` | `MODE` | Copy the file and set permissions on `DEST` |
| `-i`, `--inode` | `INODE` | Check the source inode before copying |
| `-u`, `--umask` | `MASK,...` | Accept a list of umask parameters |
| `-K`, `--link` | — | Create a hard link instead of copying |
| `-t`, `--truncate` | `SIZE` | Copy the file and change the source file's size |
| `-S`, `--sparse` | — | Attempt to copy while skipping zero bytes |

For `--lseek`, `X` is `b` (from the beginning), `e` (from the end), or `c` (from the current position); `POS1` and `POS2` are source and destination positions, and `COUNT` is the number of bytes. Permission `MODE` values use octal notation, for example `0644`.

## Project structure

- `copymaster.c` — main copying logic and file operations.
- `options.c` — command-line option parsing using `getopt_long`.
- `options.h` — option structure and function declarations.
- `Makefile` — build and clean targets.
- `LICENSE` — MIT License terms.

## Known limitations

This is an educational project, and error handling and edge cases are not handled consistently across all modes. In particular, `--directory` is declared by the parser as an option that requires an argument, although the mode's implementation uses the positional `SOURCE` and `DEST` arguments. The `--lseek` parameter values set by the parser do not match those expected by the copy implementation, and `--umask` is parsed but not applied to copying. The program also prints a diagnostic list of options to standard output on every run. Verify results carefully when working with important data.
