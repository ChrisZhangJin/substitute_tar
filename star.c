#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <dirent.h>
#include <unistd.h>
#include <errno.h>
#include <limits.h>

// Debug macro - set to 1 to enable debug output, 0 to disable
#define DEBUG_OUTPUT 0

#if DEBUG_OUTPUT
#define DEBUG_PRINT(fmt, ...) printf("DEBUG: " fmt, ##__VA_ARGS__)
#else
#define DEBUG_PRINT(fmt, ...) do {} while(0)
#endif

#define MAX_PATH_LENGTH 1024
#define MAX_FILES 1000

typedef struct {
    char filename[MAX_PATH_LENGTH];
    long size;
    int is_directory;
    mode_t permissions;
    int is_symlink;
    char symlink_target[MAX_PATH_LENGTH];
} file_info_t;

typedef struct {
    int file_count;
    int capacity;
    file_info_t *files;
} archive_header_t;

int create_archive(const char *archive_name, const char **file_paths, int file_count, int verbose, int *actual_file_count);
int extract_archive(const char *archive_name, const char *output_dir, int verbose);
int add_file_to_archive(FILE *archive, const char *file_path);
int extract_file_from_archive(FILE *archive, const char *output_dir);
void print_usage(const char *program_name);
int is_directory(const char *path);
long get_file_size(const char *path);
mode_t get_file_permissions(const char *path);
int is_symlink_file(const char *path);
int get_symlink_target(const char *path, char *target, size_t target_size);
int scan_directory_recursively(const char *dir_path, const char *base_path, archive_header_t *header, int *current_index, int verbose);

#ifndef TESTING
int main(int argc, char *argv[]) {
    int verbose = 0;
    const char *archive_name = NULL;
    const char **file_paths = NULL;
    int file_count = 0;
    int operation = 0; // 0=none, 1=create, 2=extract, 3=list
    const char *output_dir = NULL; // Output directory for extraction
    
    if (argc < 2) {
        print_usage(argv[0]);
        return 1;
    }
    
    // Parse command line arguments
    for (int i = 1; i < argc; i++) {
        if (argv[i][0] == '-') {
            // Handle combined options like -cvf
            if (strlen(argv[i]) > 2) {
                // Parse combined options (e.g., -cv)
                for (int j = 1; argv[i][j] != '\0'; j++) {
                    switch (argv[i][j]) {
                        case 'c':
                            operation = 1; // create
                            break;
                        case 'x':
                            operation = 2; // extract
                            break;
                        case 't':
                            operation = 3; // list
                            break;
                        case 'v':
                            verbose = 1;
                            break;
                        case 'f':
                            // -f in combined options, next argument should be filename
                            if (i + 1 < argc) {
                                archive_name = argv[i + 1];
                                i++; // Skip next argument
                            } else {
                                fprintf(stderr, "Error: -f requires archive name\n");
                                return 1;
                            }
                            goto next_arg;
                        default:
                            fprintf(stderr, "Error: Unknown option '%c'\n", argv[i][j]);
                            print_usage(argv[0]);
                            return 1;
                    }
                }
            } else if (strcmp(argv[i], "-f") == 0) {
                // Handle -f option separately
                if (i + 1 < argc) {
                    archive_name = argv[i + 1];
                    i++; // Skip next argument
                } else {
                    fprintf(stderr, "Error: -f requires archive name\n");
                    return 1;
                }
            } else if (strcmp(argv[i], "-C") == 0) {
                // Handle -C option for output directory
                if (i + 1 < argc) {
                    output_dir = argv[i + 1];
                    i++; // Skip next argument
                } else {
                    fprintf(stderr, "Error: -C requires directory name\n");
                    return 1;
                }
            } else {
                // Single option
                switch (argv[i][1]) {
                    case 'c':
                        operation = 1; // create
                        break;
                    case 'x':
                        operation = 2; // extract
                        break;
                    case 't':
                        operation = 3; // list
                        break;
                    case 'v':
                        verbose = 1;
                        break;
                    default:
                        fprintf(stderr, "Error: Unknown option '%c'\n", argv[i][1]);
                        print_usage(argv[0]);
                        return 1;
                }
            }
        } else if (operation == 0) {
            // First non-option argument should be archive name if not specified with -f
            if (archive_name == NULL) {
                archive_name = argv[i];
            }
        } else if (operation == 1) {
            if (archive_name == NULL) {
                // Archive name not specified yet, this must be it
                archive_name = argv[i];
            } else if (file_paths == NULL) {
                // For create operation, collect file paths
                file_paths = (const char **)&argv[i];
                file_count = argc - i;
                break;
            }
        } else if (operation == 2 || operation == 3) {
            if (archive_name == NULL) {
                // Archive name not specified yet, this must be it
                archive_name = argv[i];
            }
        }
        next_arg:
        continue;
    }
    
    // Validate arguments
    if (operation == 0) {
        fprintf(stderr, "Error: No operation specified (use -c, -x, or -t)\n");
        print_usage(argv[0]);
        return 1;
    }
    
    if (archive_name == NULL) {
        fprintf(stderr, "Error: No archive name specified (use -f or provide as argument)\n");
        print_usage(argv[0]);
        return 1;
    }
    
    if (operation == 1) { // Create
        if (file_count == 0) {
            fprintf(stderr, "Error: No files specified for creation\n");
            print_usage(argv[0]);
            return 1;
        }
        
        if (verbose) {
            printf("Creating archive '%s' with %d files:\n", archive_name, file_count);
            for (int i = 0; i < file_count; i++) {
                printf("  %s\n", file_paths[i]);
            }
        }
        
        // Create archive and get actual file count
        int actual_file_count = 0;
        if (create_archive(archive_name, file_paths, file_count, verbose, &actual_file_count) == 0) {
            if (verbose) {
                printf("Archive '%s' created successfully with %d files\n", archive_name, actual_file_count);
            } else {
                printf("Archive created successfully\n");
            }
            return 0;
        } else {
            return 1;
        }
    } else if (operation == 2) { // Extract
        if (verbose) {
            if (output_dir) {
                printf("Extracting archive '%s' to directory '%s'...\n", archive_name, output_dir);
            } else {
                printf("Extracting archive '%s'...\n", archive_name);
            }
        }
        
        if (extract_archive(archive_name, output_dir, verbose) == 0) {
            if (verbose) {
                if (output_dir) {
                    printf("Archive '%s' extracted successfully to '%s'\n", archive_name, output_dir);
                } else {
                    printf("Archive '%s' extracted successfully\n", archive_name);
                }
            } else {
                printf("Archive extracted successfully\n");
            }
            return 0;
        } else {
            return 1;
        }
    } else if (operation == 3) { // List
        if (verbose) {
            printf("Listing contents of archive '%s':\n", archive_name);
        }
        
        FILE *archive = fopen(archive_name, "rb");
        if (!archive) {
            fprintf(stderr, "Cannot open archive '%s'\n", archive_name);
            return 1;
        }
        
        archive_header_t header;
        if (fread(&header.file_count, sizeof(int), 1, archive) != 1) {
            fprintf(stderr, "Invalid archive format\n");
            fclose(archive);
            return 1;
        }
        if (fread(&header.capacity, sizeof(int), 1, archive) != 1) {
            fprintf(stderr, "Invalid archive format\n");
            fclose(archive);
            return 1;
        }
        
        // Allocate memory for files array
        header.files = (file_info_t *)malloc(header.capacity * sizeof(file_info_t));
        if (!header.files) {
            fprintf(stderr, "Error: Failed to allocate memory for files\n");
            fclose(archive);
            return 1;
        }
        
        // Read the files array
        if (fread(header.files, sizeof(file_info_t), header.file_count, archive) != (size_t)(header.file_count)) {
            fprintf(stderr, "Error: Failed to read files from archive\n");
            free(header.files);
            fclose(archive);
            return 1;
        }
        
        if (!verbose) {
            printf("Archive contents:\n");
        }
        for (int i = 0; i < header.file_count; i++) {
            char type_char = 'f';
            if (header.files[i].is_directory) type_char = 'd';
            else if (header.files[i].is_symlink) type_char = 'l';
            
            printf("%c %s", type_char, header.files[i].filename);
            
            if (header.files[i].is_symlink) {
                printf(" -> %s", header.files[i].symlink_target);
            } else if (!header.files[i].is_directory) {
                printf(" (%ld bytes)", header.files[i].size);
            }
            
            printf(" [%04o]\n", header.files[i].permissions & 07777);
        }
        
        free(header.files);
        fclose(archive);
        return 0;
    }
    
    return 1;
}
#endif

int create_archive(const char *archive_name, const char **file_paths, int file_count, int verbose, int *actual_file_count) {
    FILE *archive = fopen(archive_name, "wb");
    if (!archive) return 1;
    
    archive_header_t header;
    header.file_count = 0;
    header.capacity = MAX_FILES; // Initialize capacity
    header.files = (file_info_t *)malloc(header.capacity * sizeof(file_info_t));
    if (!header.files) {
        fclose(archive);
        return 1;
    }
    
    for (int i = 0; i < file_count && header.file_count < header.capacity; i++) {
        strncpy(header.files[header.file_count].filename, file_paths[i], MAX_PATH_LENGTH - 1);
        header.files[header.file_count].filename[MAX_PATH_LENGTH - 1] = '\0';
        
        // Get file permissions
        header.files[header.file_count].permissions = get_file_permissions(file_paths[i]);
        
        // Check if it's a symbolic link
        if (is_symlink_file(file_paths[i])) {
            header.files[header.file_count].is_symlink = 1;
            header.files[header.file_count].is_directory = 0;
            header.files[header.file_count].size = 0;
            get_symlink_target(file_paths[i], header.files[header.file_count].symlink_target, MAX_PATH_LENGTH);
            if (verbose) {
                printf("  %s -> %s\n", file_paths[i], header.files[header.file_count].symlink_target);
            }
            header.file_count++;
        } else if (is_directory(file_paths[i])) {
            // For directories, we need to scan them recursively
            if (verbose) {
                printf("  %s/\n", file_paths[i]);
            }
            
            // Add the directory itself first
            header.files[header.file_count].is_symlink = 0;
            header.files[header.file_count].is_directory = 1;
            header.files[header.file_count].size = 0;
            header.files[header.file_count].symlink_target[0] = '\0';
            header.file_count++;
            
            // Now scan the directory recursively
            if (scan_directory_recursively(file_paths[i], file_paths[i], &header, &header.file_count, verbose) != 0) {
                fclose(archive);
                free(header.files); // Free allocated memory
                return 1;
            }
        } else {
            header.files[header.file_count].is_symlink = 0;
            header.files[header.file_count].is_directory = 0;
            header.files[header.file_count].size = get_file_size(file_paths[i]);
            header.files[header.file_count].symlink_target[0] = '\0';
            
            // Check if file size is valid (file exists and is readable)
            if (header.files[header.file_count].size < 0) {
                fprintf(stderr, "Error: Cannot access file '%s': %s\n", file_paths[i], strerror(errno));
                fclose(archive);
                free(header.files);
                return 1;
            }
            
            if (verbose) {
                printf("  %s (%ld bytes)\n", file_paths[i], header.files[header.file_count].size);
            }
            header.file_count++;
        }
        
        if (header.file_count >= header.capacity) {
            // Reallocate memory if capacity is reached
            header.capacity *= 2; // Double capacity
            file_info_t *new_files = (file_info_t *)realloc(header.files, header.capacity * sizeof(file_info_t));
            if (!new_files) {
                fprintf(stderr, "Error: Failed to reallocate memory for files\n");
                fclose(archive);
                free(header.files); // Free allocated memory
                return 1;
            }
            header.files = new_files;
        }
    }
    
    fwrite(&header.file_count, sizeof(int), 1, archive);
    fwrite(&header.capacity, sizeof(int), 1, archive);
    fwrite(header.files, sizeof(file_info_t), header.file_count, archive);
    
    for (int i = 0; i < header.file_count; i++) {
        if (!header.files[i].is_directory && !header.files[i].is_symlink) {
            add_file_to_archive(archive, header.files[i].filename);
        }
    }
    
    // Set the actual file count
    *actual_file_count = header.file_count;
    
    fclose(archive);
    free(header.files); // Free allocated memory
    return 0;
}

int add_file_to_archive(FILE *archive, const char *file_path) {
    FILE *file = fopen(file_path, "rb");
    if (!file) return 1;
    
    char buffer[4096];
    size_t bytes_read;
    
    while ((bytes_read = fread(buffer, 1, sizeof(buffer), file)) > 0) {
        fwrite(buffer, 1, bytes_read, archive);
    }
    
    fclose(file);
    return 0;
}

int extract_archive(const char *archive_name, const char *output_dir, int verbose) {
    FILE *archive = fopen(archive_name, "rb");
    if (!archive) return 1;
    
    // Change to output directory if specified
    if (output_dir != NULL) {
        if (chdir(output_dir) != 0) {
            fprintf(stderr, "Error: Cannot change to directory '%s': %s\n", output_dir, strerror(errno));
            fclose(archive);
            return 1;
        }
    }
    
    archive_header_t header;
    if (fread(&header.file_count, sizeof(int), 1, archive) != 1) {
        fclose(archive);
        return 1;
    }
    if (fread(&header.capacity, sizeof(int), 1, archive) != 1) {
        fclose(archive);
        return 1;
    }
    
    // Allocate memory for files array
    header.files = (file_info_t *)malloc(header.capacity * sizeof(file_info_t));
    if (!header.files) {
        fprintf(stderr, "Error: Failed to allocate memory for files\n");
        fclose(archive);
        return 1;
    }
    
    // Read the files array
    if (fread(header.files, sizeof(file_info_t), header.file_count, archive) != (size_t)(header.file_count)) {
        fprintf(stderr, "Error: Failed to read files from archive\n");
        free(header.files);
        fclose(archive);
        return 1;
    }
    
    for (int i = 0; i < header.file_count; i++) {
        
        char file_path[MAX_PATH_LENGTH];
        strncpy(file_path, header.files[i].filename, MAX_PATH_LENGTH - 1);
        file_path[MAX_PATH_LENGTH - 1] = '\0';
        
        // If output_dir is specified and the path is absolute (starts with /),
        // strip the leading slash to make it relative to the output directory
        if (output_dir != NULL && file_path[0] == '/') {
            // Remove leading slash to make path relative
            memmove(file_path, file_path + 1, strlen(file_path));
            if (strlen(file_path) == 0) {
                // If the path was just "/", skip this entry
                continue;
            }
        }
        
        if (verbose) {
            if (header.files[i].is_directory) {
                printf("  %s/\n", file_path);
            } else if (header.files[i].is_symlink) {
                printf("  %s -> %s\n", file_path, header.files[i].symlink_target);
            } else {
                printf("  %s (%ld bytes)\n", file_path, header.files[i].size);
            }
        }
        
        if (header.files[i].is_symlink) {
            // Create symbolic link
            if (symlink(header.files[i].symlink_target, file_path) != 0) {
                fprintf(stderr, "Warning: Failed to create symlink '%s' -> '%s': %s\n", 
                        file_path, header.files[i].symlink_target, strerror(errno));
            }
        } else if (header.files[i].is_directory) {
            // Create directory
            if (mkdir(file_path, header.files[i].permissions) != 0 && errno != EEXIST) {
                fprintf(stderr, "Warning: Failed to create directory '%s': %s\n", file_path, strerror(errno));
            }
        } else {
            // Create parent directories if needed
            char temp_path[MAX_PATH_LENGTH];
            strncpy(temp_path, file_path, MAX_PATH_LENGTH - 1);
            temp_path[MAX_PATH_LENGTH - 1] = '\0';
            
            // Create parent directories by processing each path component
            for (int j = 0; temp_path[j] != '\0'; j++) {
                if (temp_path[j] == '/') {
                    temp_path[j] = '\0';
                    if (strlen(temp_path) > 0) {
                        if (mkdir(temp_path, 0755) != 0 && errno != EEXIST) {
                            fprintf(stderr, "Warning: Failed to create directory '%s': %s\n", temp_path, strerror(errno));
                        }
                    }
                    temp_path[j] = '/';
                }
            }
            
            // Create regular file
            FILE *output_file = fopen(file_path, "wb");
            if (output_file) {
                DEBUG_PRINT("Reading %ld bytes from archive for file: %s\n", header.files[i].size, file_path);
                char buffer[4096];
                long remaining = header.files[i].size;
                
                while (remaining > 0) {
                    size_t to_read = (remaining > (long)sizeof(buffer)) ? sizeof(buffer) : (size_t)remaining;
                    size_t bytes_read = fread(buffer, 1, to_read, archive);
                    
                    if (bytes_read == 0) {
                        DEBUG_PRINT("fread returned 0 bytes, breaking loop to prevent infinite loop\n");
                        break;
                    }
                    
                    fwrite(buffer, 1, bytes_read, output_file);
                    remaining -= (long)bytes_read;
                }
                fclose(output_file);
                DEBUG_PRINT("File written successfully: %s\n", file_path);
                
                // Set file permissions
                if (chmod(file_path, header.files[i].permissions) != 0) {
                    fprintf(stderr, "Warning: Failed to set permissions on '%s': %s\n", file_path, strerror(errno));
                }
            } else {
                fprintf(stderr, "Failed to open output file: %s\n", file_path);
            }
        }
    }
    
    free(header.files);
    fclose(archive);
    return 0;
}

int extract_file_from_archive(FILE *archive, const char *output_dir) {
    (void)archive;   // Suppress unused parameter warning
    (void)output_dir; // Suppress unused parameter warning
    return 0; // Simplified for this implementation
}

int is_directory(const char *path) {
    struct stat statbuf;
    if (stat(path, &statbuf) != 0) return 0;
    return S_ISDIR(statbuf.st_mode);
}

long get_file_size(const char *path) {
    struct stat statbuf;
    if (stat(path, &statbuf) != 0) return -1;
    return statbuf.st_size;
}

mode_t get_file_permissions(const char *path) {
    struct stat statbuf;
    if (stat(path, &statbuf) != 0) return 0644; // Default permissions if stat fails
    return statbuf.st_mode;
}

int is_symlink_file(const char *path) {
    struct stat statbuf;
    if (lstat(path, &statbuf) != 0) return 0;
    return S_ISLNK(statbuf.st_mode);
}

int get_symlink_target(const char *path, char *target, size_t target_size) {
    ssize_t len = readlink(path, target, target_size - 1);
    if (len == -1) {
        target[0] = '\0';
        return 1;
    }
    target[len] = '\0';
    return 0;
}

int scan_directory_recursively(const char *dir_path, const char *base_path, archive_header_t *header, int *current_index, int verbose) {
    DIR *dir;
    struct dirent *entry;
    struct stat statbuf;
    char full_path[MAX_PATH_LENGTH];
    char relative_path[MAX_PATH_LENGTH];

    if ((dir = opendir(dir_path)) == NULL) {
        fprintf(stderr, "Error: Cannot open directory '%s': %s\n", dir_path, strerror(errno));
        return 1;
    }

    while ((entry = readdir(dir)) != NULL) {
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) {
            continue;
        }

        snprintf(full_path, MAX_PATH_LENGTH, "%s/%s", dir_path, entry->d_name);
        
        // Build relative path correctly
        if (strcmp(base_path, dir_path) == 0) {
            // We're at the root level, build path from base_path
            snprintf(relative_path, MAX_PATH_LENGTH, "%s/%s", base_path, entry->d_name);
        } else {
            // We're in a subdirectory, build the path from base_path
            snprintf(relative_path, MAX_PATH_LENGTH, "%s/%s", base_path, entry->d_name);
        }

        if (lstat(full_path, &statbuf) != 0) {
            fprintf(stderr, "Error: Cannot lstat '%s': %s\n", full_path, strerror(errno));
            continue;
        }

        // Set the filename for this entry
        strncpy(header->files[*current_index].filename, relative_path, MAX_PATH_LENGTH - 1);
        header->files[*current_index].filename[MAX_PATH_LENGTH - 1] = '\0';
        header->files[*current_index].permissions = statbuf.st_mode;

        if (S_ISDIR(statbuf.st_mode)) {
            if (verbose) {
                printf("  %s/\n", relative_path);
            }
            header->files[*current_index].is_symlink = 0;
            header->files[*current_index].is_directory = 1;
            header->files[*current_index].size = 0;
            header->files[*current_index].symlink_target[0] = '\0';
            (*current_index)++;
            if (*current_index >= header->capacity) {
                // Reallocate memory if capacity is reached
                header->capacity *= 2; // Double capacity
                file_info_t *new_files = (file_info_t *)realloc(header->files, header->capacity * sizeof(file_info_t));
                if (!new_files) {
                    fprintf(stderr, "Error: Failed to reallocate memory for files\n");
                    closedir(dir);
                    return 1;
                }
                header->files = new_files;
            }
            // For subdirectories, pass the current relative path as the new base
            scan_directory_recursively(full_path, relative_path, header, current_index, verbose);
        } else if (S_ISLNK(statbuf.st_mode)) {
            ssize_t link_len = readlink(full_path, header->files[*current_index].symlink_target, MAX_PATH_LENGTH - 1);
            if (link_len != -1) {
                header->files[*current_index].symlink_target[link_len] = '\0';
            } else {
                header->files[*current_index].symlink_target[0] = '\0';
            }
            
            if (verbose) {
                printf("  %s -> %s\n", relative_path, header->files[*current_index].symlink_target);
            }
            header->files[*current_index].is_symlink = 1;
            header->files[*current_index].is_directory = 0;
            header->files[*current_index].size = 0;
            (*current_index)++;
            if (*current_index >= header->capacity) {
                // Reallocate memory if capacity is reached
                header->capacity *= 2; // Double capacity
                file_info_t *new_files = (file_info_t *)realloc(header->files, header->capacity * sizeof(file_info_t));
                if (!new_files) {
                    fprintf(stderr, "Error: Failed to reallocate memory for files\n");
                    closedir(dir);
                    return 1;
                }
                header->files = new_files;
            }
        } else {
            if (verbose) {
                printf("  %s (%ld bytes)\n", relative_path, statbuf.st_size);
            }
            header->files[*current_index].is_symlink = 0;
            header->files[*current_index].is_directory = 0;
            header->files[*current_index].size = statbuf.st_size;
            header->files[*current_index].symlink_target[0] = '\0';
            (*current_index)++;
            if (*current_index >= header->capacity) {
                // Reallocate memory if capacity is reached
                header->capacity *= 2; // Double capacity
                file_info_t *new_files = (file_info_t *)realloc(header->files, header->capacity * sizeof(file_info_t));
                if (!new_files) {
                    fprintf(stderr, "Error: Failed to reallocate memory for files\n");
                    closedir(dir);
                    return 1;
                }
                header->files = new_files;
            }
        }
    }
    closedir(dir);
    return 0;
}

void print_usage(const char *program_name) {
    printf("Usage: %s [OPTION] [ARCHIVE] [FILES...]\n", program_name);
    printf("       %s [OPTION] -f ARCHIVE [FILES...]\n", program_name);
    printf("\nOptions:\n");
    printf("  -c    Create archive\n");
    printf("  -x    Extract archive\n");
    printf("  -t    List archive contents\n");
    printf("  -f    Specify archive file name\n");
    printf("  -v    Verbose output\n");
    printf("  -C    Change to directory before extracting (extract only)\n");
    printf("\nExamples:\n");
    printf("  %s -cvf archive.star file1.txt file2.txt\n", program_name);
    printf("  %s -tvf archive.star\n", program_name);
    printf("  %s -xvf archive.star\n", program_name);
    printf("  %s -xvf archive.star -C /path/to/output\n", program_name);
    printf("  %s -c archive.star file1.txt file2.txt\n", program_name);
}
