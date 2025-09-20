# Star

A simple C implementation of core tar functionality that focuses on the essential features: gathering files into a single archive and extracting them back.

## Overview

This project implements a lightweight alternative to the `tar` command with a focus on simplicity and core functionality. It provides three main operations:

- **Create archive** (`-c`): Gather multiple files and directories into a single archive file
- **Extract archive** (`-x`): Extract all files and directories from an archive
- **List contents** (`-t`): Display the contents of an archive without extracting

## Features

- ✅ Simple and lightweight implementation
- ✅ Support for both files and directories
- ✅ Preserves file sizes and directory structure
- ✅ **File permission preservation**
- ✅ **Symbolic link support**
- ✅ No encryption/compression (pure file gathering)
- ✅ Cross-platform C code
- ✅ Comprehensive unit tests
- ✅ Easy to build and use

## Architecture

The tool uses a simple archive format:

```
[Archive Header] [File 1 Data] [File 2 Data] ... [File N Data]
```

The archive header contains metadata about all files including:
- Number of files
- Filename, size, and type (file/directory) for each entry

## Building

### Prerequisites

- GCC compiler
- Make utility
- Linux/Unix environment (uses POSIX system calls)

### Compilation

```bash
# Build the main executable
make

# Build and run tests
make test

# Clean build artifacts
make clean
```

## Usage

### Basic Commands

```bash
# Create an archive
./star -c archive.star file1.txt file2.txt directory1/
./star -cvf archive.star file1.txt file2.txt directory1/

# Extract an archive
./star -x archive.star
./star -xvf archive.star

# List archive contents
./star -t archive.star
./star -tvf archive.star
```

### Examples

```bash
# Archive multiple files
./star -c project.star main.c header.h Makefile src/
./star -cvf project.star main.c header.h Makefile src/

# Archive everything in current directory
./star -c backup.star *
./star -cvf backup.star *

# Extract to current directory (preserves original folder structure)
./star -x backup.star
./star -xvf backup.star

# View what's in an archive
./star -t backup.star
./star -tvf backup.star
```

## Command Line Options

Star supports the following command line options:

- **-c**: Create archive
- **-x**: Extract archive  
- **-t**: List archive contents
- **-f**: Specify archive file name
- **-v**: Verbose output (shows detailed information)

Options can be combined (e.g., `-cvf`) or used separately. The `-f` option allows you to specify the archive name explicitly, while without it, the first non-option argument is treated as the archive name.

## Folder Structure Preservation

Star preserves the original folder structure when extracting files. For example:

```bash
# Create archive with files in different directories
./star -c archive.star /tmp/file1.txt /home/user/file2.txt

# Extract in a new directory
mkdir test_dir && cd test_dir
../star -x ../archive.star

# Result: files are extracted with their original paths
# test_dir/tmp/file1.txt
# test_dir/home/user/file2.txt
```

**Note**: For security reasons, absolute paths that would create files outside the current directory may not work as expected.

## File Format

The archive uses a custom `.star` format (Substitute TAR) with the following structure:

```
Archive Header (sizeof(archive_header_t)):
  - file_count: int
  - files[]: array of file_info_t structures
    - filename: char[MAX_PATH_LENGTH]
    - size: long
    - is_directory: int

File Data:
  - Raw file contents concatenated sequentially
```

## Limitations

- Maximum 1000 files per archive
- Maximum filename length: 1024 characters
- No compression or encryption
- No sparse file support
- No hard link support
- No extended attributes support

## Testing

The project includes comprehensive unit tests that verify:

- File and directory detection
- File size calculation
- Archive creation and extraction
- Empty file handling
- Large file handling
- Directory structure preservation
- **File permission preservation**
- **Symbolic link handling**

Run tests with:
```bash
make test
```

## Implementation Details

### Key Functions

- `create_archive()`: Creates archive from file list
- `extract_archive()`: Extracts all files from archive
- `add_file_to_archive()`: Adds single file to archive
- `is_directory()`: Checks if path is a directory
- `get_file_size()`: Gets file size in bytes

### Error Handling

- Graceful failure on file access errors
- Validation of archive format
- Directory creation during extraction
- Buffer overflow protection

## Comparison with Standard Tar

| Feature | Standard Tar | Substitute Tar(Star) |
|---------|--------------|----------------|
| File gathering | ✅ | ✅ |
| Directory support | ✅ | ✅ |
| Compression | ✅ | ❌ |
| Encryption | ✅ | ❌ |
| Symbolic links | ✅ | ✅ |
| File permissions | ✅ | ✅ |
| Archive formats | Multiple | Single (.star) |
| Complexity | High | Low |
| Dependencies | Many | Minimal |

## Contributing

This is a simple educational project, but contributions are welcome:

1. Fork the repository
2. Create a feature branch
3. Make your changes
4. Add tests for new functionality
5. Submit a pull request

## License

This project is open source and available under the MIT License.

## Future Enhancements

Potential improvements that could be added:

- [ ] Compression support (gzip, bzip2)
- [ ] File permission preservation
- [ ] Symbolic link support
- [ ] Progress indicators
- [ ] Archive verification
- [ ] Streaming support for large files
- [ ] Cross-platform Windows support

## Troubleshooting

### Common Issues

**"Cannot create archive"**
- Check file permissions
- Ensure files exist and are readable
- Verify sufficient disk space

**"Invalid archive format"**
- Archive file may be corrupted
- File may not be a valid .star archive

**"Too many files"**
- Archive contains more than 1000 files
- Consider splitting into multiple archives

### Debug Mode

Build with debug information:
```bash
make CFLAGS="-Wall -Wextra -std=c99 -g -DDEBUG"
```

## Performance

The tool is designed for simplicity over performance, but handles typical use cases efficiently:

- Small files (< 1MB): Near-instant
- Medium files (1-100MB): Seconds
- Large files (> 100MB): May take several minutes

For production use with large files, consider using the standard `tar` command with compression.
