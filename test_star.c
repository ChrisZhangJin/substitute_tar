#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#include <assert.h>

// Include the functions we want to test
extern int create_archive(const char *archive_name, const char **file_paths, int file_count);
extern int extract_archive(const char *archive_name);
extern int is_directory(const char *path);
extern long get_file_size(const char *path);
extern mode_t get_file_permissions(const char *path);
extern int is_symlink_file(const char *path);
extern int get_symlink_target(const char *path, char *target, size_t target_size);

// Test helper functions
void create_test_file(const char *filename, const char *content) {
    FILE *file = fopen(filename, "w");
    if (file) {
        fputs(content, file);
        fclose(file);
    }
}

void create_test_directory(const char *dirname) {
    mkdir(dirname, 0755);
}

void cleanup_test_files() {
    system("rm -rf test_dir test_file1.txt test_file2.txt test_archive.star");
    system("rm -f perm_test.txt perm_archive.star");
    system("rm -f symlink_target.txt test_symlink symlink_archive.star");
    system("rm -f empty.txt empty_archive.star large.txt large_archive.star");
}

int test_is_directory() {
    printf("Testing is_directory function...\n");
    
    // Test with non-existent path
    assert(is_directory("nonexistent") == 0);
    
    // Test with file
    create_test_file("test_file1.txt", "test content");
    assert(is_directory("test_file1.txt") == 0);
    
    // Test with directory
    create_test_directory("test_dir");
    assert(is_directory("test_dir") == 1);
    
    printf("✓ is_directory function passed\n");
    return 0;
}

int test_get_file_size() {
    printf("Testing get_file_size function...\n");
    
    // Test with non-existent file
    assert(get_file_size("nonexistent") == -1);
    
    // Test with existing file
    create_test_file("test_file2.txt", "hello world");
    long size = get_file_size("test_file2.txt");
    assert(size == 11); // "hello world" is 11 characters
    
    printf("✓ get_file_size function passed\n");
    return 0;
}

int test_create_and_extract_archive() {
    printf("Testing create_archive and extract_archive functions...\n");
    
    // Create test files and directories
    create_test_file("test_file1.txt", "This is test file 1");
    create_test_file("test_file2.txt", "This is test file 2");
    create_test_directory("test_dir");
    
    // Create archive
    const char *files[] = {"test_file1.txt", "test_file2.txt", "test_dir"};
    int result = create_archive("test_archive.star", files, 3);
    assert(result == 0);
    
    // Check if archive file exists
    struct stat st;
    assert(stat("test_archive.star", &st) == 0);
    assert(st.st_size > 0);
    
    // Extract archive
    result = extract_archive("test_archive.star");
    assert(result == 0);
    
    // Check if extracted files exist
    assert(stat("test_file1.txt", &st) == 0);
    assert(stat("test_file2.txt", &st) == 0);
    assert(stat("test_dir", &st) == 0);
    
    // Check file contents
    FILE *file1 = fopen("test_file1.txt", "r");
    assert(file1 != NULL);
    char buffer[100];
    fgets(buffer, sizeof(buffer), file1);
    fclose(file1);
    assert(strcmp(buffer, "This is test file 1") == 0);
    
    printf("✓ create_archive and extract_archive functions passed\n");
    return 0;
}

int test_archive_with_empty_files() {
    printf("Testing archive with empty files...\n");
    
    // Create empty file
    create_test_file("empty.txt", "");
    
    const char *files[] = {"empty.txt"};
    int result = create_archive("empty_archive.star", files, 1);
    assert(result == 0);
    
    // Extract and verify
    result = extract_archive("empty_archive.star");
    assert(result == 0);
    
    struct stat st;
    assert(stat("empty.txt", &st) == 0);
    assert(st.st_size == 0);
    
    printf("✓ Empty file handling passed\n");
    return 0;
}

int test_archive_with_large_file() {
    printf("Testing archive with large file...\n");
    
    // Create a larger test file
    FILE *large_file = fopen("large.txt", "w");
    assert(large_file != NULL);
    
    char buffer[1024];
    memset(buffer, 'A', sizeof(buffer));
    
    for (int i = 0; i < 100; i++) {
        fwrite(buffer, 1, sizeof(buffer), large_file);
    }
    fclose(large_file);
    
    const char *files[] = {"large.txt"};
    int result = create_archive("large_archive.star", files, 1);
    assert(result == 0);
    
    // Extract and verify
    result = extract_archive("large_archive.star");
    assert(result == 0);
    
    struct stat st;
    assert(stat("large.txt", &st) == 0);
    assert(st.st_size == 1024 * 100);
    
    printf("✓ Large file handling passed\n");
    return 0;
}

int test_file_permissions() {
    printf("Testing file permissions...\n");
    
    // Create test file with specific permissions
    system("touch perm_test.txt");
    system("chmod 0755 perm_test.txt");
    
    const char *files[] = {"perm_test.txt"};
    int result = create_archive("perm_archive.star", files, 1);
    assert(result == 0);
    
    // Extract and verify permissions
    result = extract_archive("perm_archive.star");
    assert(result == 0);
    
    struct stat st;
    assert(stat("perm_test.txt", &st) == 0);
    assert((st.st_mode & 07777) == 0755);
    
    printf("✓ File permissions handling passed\n");
    return 0;
}

int test_symlink_handling() {
    printf("Testing symbolic link handling...\n");
    
    // Create test file and symlink
    system("echo 'target content' > symlink_target.txt");
    system("ln -s symlink_target.txt test_symlink");
    
    const char *files[] = {"symlink_target.txt", "test_symlink"};
    int result = create_archive("symlink_archive.star", files, 2);
    assert(result == 0);
    
    // Extract and verify symlink
    result = extract_archive("symlink_archive.star");
    assert(result == 0);
    
    struct stat st;
    assert(lstat("test_symlink", &st) == 0);
    assert(S_ISLNK(st.st_mode));
    
    // Check symlink target
    char target[256];
    ssize_t len = readlink("test_symlink", target, sizeof(target) - 1);
    assert(len > 0);
    target[len] = '\0';
    assert(strcmp(target, "symlink_target.txt") == 0);
    
    printf("✓ Symbolic link handling passed\n");
    return 0;
}

int main() {
    printf("Starting unit tests for substitute_tar...\n\n");
    
    int tests_passed = 0;
    int total_tests = 7;
    
    // Run tests
    if (test_is_directory() == 0) tests_passed++;
    if (test_get_file_size() == 0) tests_passed++;
    if (test_create_and_extract_archive() == 0) tests_passed++;
    if (test_archive_with_empty_files() == 0) tests_passed++;
    if (test_archive_with_large_file() == 0) tests_passed++;
    if (test_file_permissions() == 0) tests_passed++;
    if (test_symlink_handling() == 0) tests_passed++;
    
    // Cleanup
    cleanup_test_files();
    system("rm -f large.txt large_archive.star empty_archive.star");
    
    printf("\n=== Test Results ===\n");
    printf("Tests passed: %d/%d\n", tests_passed, total_tests);
    
    if (tests_passed == total_tests) {
        printf("🎉 All tests passed! 🎉\n");
        return 0;
    } else {
        printf("❌ Some tests failed!\n");
        return 1;
    }
}
