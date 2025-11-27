/*
 * Copyright (C) 2018 The Android Open Source Project
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *      http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

/*
 * apexer is a command line tool for creating an APEX file, a package format
 * for system components.
 *
 * Typical usage: apexer input_dir output.apex
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <dirent.h>
#include <libgen.h>
#include <errno.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <signal.h>

#define MAX_PATH 4096
#define MIN_SIZE_MB 10

struct {
    int force;
    int verbose;
    char manifest[MAX_PATH];
    char input_dir[MAX_PATH];
    char output[MAX_PATH];
} args;

void print_usage(const char *program) {
    printf("Usage: %s [options] INPUT_DIR OUTPUT\n", program);
    printf("Options:\n");
    printf("  -f, --force     force overwriting output\n");
    printf("  -v, --verbose    verbose execution\n");
    printf("  --manifest      path to APEX manifest file (default: manifest.json)\n");
}

int parse_args(int argc, char *argv[]) {
    int i;
    
    // Initialize defaults
    args.force = 0;
    args.verbose = 0;
    strcpy(args.manifest, "manifest.json");
    args.input_dir[0] = '\0';
    args.output[0] = '\0';
    
    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-f") == 0 || strcmp(argv[i], "--force") == 0) {
            args.force = 1;
        } else if (strcmp(argv[i], "-v") == 0 || strcmp(argv[i], "--verbose") == 0) {
            args.verbose = 1;
        } else if (strcmp(argv[i], "--manifest") == 0) {
            if (i + 1 < argc) {
                strcpy(args.manifest, argv[++i]);
            } else {
                fprintf(stderr, "Error: --manifest requires a path argument\n");
                return 0;
            }
        } else if (argv[i][0] != '-') {
            if (args.input_dir[0] == '\0') {
                strcpy(args.input_dir, argv[i]);
            } else if (args.output[0] == '\0') {
                strcpy(args.output, argv[i]);
            } else {
                fprintf(stderr, "Error: Too many arguments\n");
                return 0;
            }
        }
    }
    
    return 1;
}

int run_command(const char *cmd, const char *const argv[], int verbose) {
    int i;
    pid_t pid;
    int status;
    
    if (verbose) {
        printf("Running: ");
        for (i = 0; argv[i] != NULL; i++) {
            printf("%s ", argv[i]);
        }
        printf("\n");
    }
    
    pid = fork();
    if (pid == 0) {
        // Child process
        execvp(cmd, (char *const *)argv);
        // If execvp returns, there was an error
        perror("execvp");
        exit(EXIT_FAILURE);
    } else if (pid < 0) {
        // Fork failed
        perror("fork");
        return -1;
    } else {
        // Parent process
        waitpid(pid, &status, 0);
        if (WIFEXITED(status)) {
            return WEXITSTATUS(status);
        } else {
            return -1;
        }
    }
}

long get_dir_size(const char *dir_name) {
    DIR *dir;
    struct dirent *entry;
    struct stat statbuf;
    char path[MAX_PATH];
    long size = 0;
    
    dir = opendir(dir_name);
    if (dir == NULL) {
        perror("opendir");
        return 0;
    }
    
    while ((entry = readdir(dir)) != NULL) {
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) {
            continue;
        }
        
        snprintf(path, sizeof(path), "%s/%s", dir_name, entry->d_name);
        if (stat(path, &statbuf) == 0) {
            if (S_ISREG(statbuf.st_mode)) {
                size += statbuf.st_size;
            }
        }
    }
    
    closedir(dir);
    return size;
}

int validate_args() {
    struct stat statbuf;
    
    if (access(args.manifest, F_OK) != 0) {
        fprintf(stderr, "Manifest file '%s' does not exist\n", args.manifest);
        return 0;
    }
    
    if (stat(args.manifest, &statbuf) != 0 || !S_ISREG(statbuf.st_mode)) {
        fprintf(stderr, "Manifest file '%s' is not a file\n", args.manifest);
        return 0;
    }
    
    if (access(args.input_dir, F_OK) != 0) {
        fprintf(stderr, "Input directory '%s' does not exist\n", args.input_dir);
        return 0;
    }
    
    if (stat(args.input_dir, &statbuf) != 0 || !S_ISDIR(statbuf.st_mode)) {
        fprintf(stderr, "Input directory '%s' is not a directory\n", args.input_dir);
        return 0;
    }
    
    if (!args.force && access(args.output, F_OK) == 0) {
        fprintf(stderr, "%s already exists. Use --force to overwrite.\n", args.output);
        return 0;
    }
    
    return 1;
}

char *prepare_android_manifest(const char *package_name) {
    char *template = 
        "<?xml version=\"1.0\" encoding=\"utf-8\"?>\n"
        "<manifest xmlns:android=\"http://schemas.android.com/apk/res/android\"\n"
        " package=\"%s\">\n"
        "</manifest>\n";
    
    char *result = malloc(strlen(template) + strlen(package_name) + 1);
    if (result == NULL) {
        perror("malloc");
        return NULL;
    }
    
    sprintf(result, template, package_name);
    return result;
}

int create_apex(const char *work_dir) {
    FILE *fp;
    char line[MAX_PATH];
    char package_name[MAX_PATH];
    char img_file[MAX_PATH];
    char content_dir[MAX_PATH];
    char manifests_dir[MAX_PATH];
    char manifest_file[MAX_PATH];
    char android_manifest_file[MAX_PATH];
    char unaligned_apex_file[MAX_PATH];
    char cwd[MAX_PATH];
    const char *cmd[10];
    int size_in_mb;
    
    if (!validate_args()) {
        return 0;
    }
    
    // Read manifest file to get package name
    fp = fopen(args.manifest, "r");
    if (fp == NULL) {
        perror("fopen");
        return 0;
    }
    
    package_name[0] = '\0';
    while (fgets(line, sizeof(line), fp) != NULL) {
        if (strstr(line, "\"name\"") != NULL) {
            char *start = strstr(line, "\"name\"");
            if (start != NULL) {
                start += 8; // Skip "name":
                char *end = strchr(start, '"');
                if (end != NULL) {
                    int len = end - start;
                    strncpy(package_name, start, len);
                    package_name[len] = '\0';
                    break;
                }
            }
        }
    }
    fclose(fp);
    
    if (package_name[0] == '\0') {
        fprintf(stderr, "Invalid manifest: 'name' does not exist\n");
        return 0;
    }
    
    // Step 1: create an empty ext4 image that is sufficiently big
    // Sufficiently big = twice the size of the input directory
    // For case when input directory is really small, minimum of the
    // size is set to 10MB that is sufficiently large for filesystem metadata
    // and manifests
    size_in_mb = MIN_SIZE_MB;
    long dir_size = get_dir_size(args.input_dir);
    if (dir_size > 0) {
        size_in_mb = (dir_size * 2) / (1024 * 1024);
        if (size_in_mb < MIN_SIZE_MB) {
            size_in_mb = MIN_SIZE_MB;
        }
    }
    
    snprintf(content_dir, sizeof(content_dir), "%s/content", work_dir);
    if (mkdir(content_dir, 0755) != 0 && errno != EEXIST) {
        perror("mkdir");
        return 0;
    }
    
    snprintf(img_file, sizeof(img_file), "%s/image.img", content_dir);
    
    // Run mk2fs
    cmd[0] = "mk2fs";
    cmd[1] = "-O";
    cmd[2] = "^has_journal"; // because image is read-only
    cmd[3] = "-b";
    cmd[4] = "4096"; // block size
    cmd[5] = "-m";
    cmd[6] = "0"; // reserved block percentage
    cmd[7] = "-t";
    cmd[8] = "ext4";
    cmd[9] = NULL;
    
    char size_str[20];
    sprintf(size_str, "%dM", size_in_mb);
    
    const char *mk2fs_cmd[12];
    mk2fs_cmd[0] = "mk2fs";
    mk2fs_cmd[1] = "-O";
    mk2fs_cmd[2] = "^has_journal";
    mk2fs_cmd[3] = "-b";
    mk2fs_cmd[4] = "4096";
    mk2fs_cmd[5] = "-m";
    mk2fs_cmd[6] = "0";
    mk2fs_cmd[7] = "-t";
    mk2fs_cmd[8] = "ext4";
    mk2fs_cmd[9] = img_file;
    mk2fs_cmd[10] = size_str;
    mk2fs_cmd[11] = NULL;
    
    if (run_command("mk2fs", mk2fs_cmd, args.verbose) != 0) {
        fprintf(stderr, "Failed to create ext4 image\n");
        return 0;
    }
    
    // Step 2: Add files to the image file
    const char *e2fsdroid_cmd[6];
    e2fsdroid_cmd[0] = "e2fsdroid";
    e2fsdroid_cmd[1] = "-e"; // input is not android_sparse_file
    e2fsdroid_cmd[2] = "-f";
    e2fsdroid_cmd[3] = args.input_dir;
    e2fsdroid_cmd[4] = img_file;
    e2fsdroid_cmd[5] = NULL;
    
    if (run_command("e2fsdroid", e2fsdroid_cmd, args.verbose) != 0) {
        fprintf(stderr, "Failed to add files to image\n");
        return 0;
    }
    
    // APEX manifest is also included in the image. The manifest is included
    // twice: once inside the image and once outside of the image (but still
    // within the zip container).
    snprintf(manifests_dir, sizeof(manifests_dir), "%s/manifests", work_dir);
    if (mkdir(manifests_dir, 0755) != 0 && errno != EEXIST) {
        perror("mkdir");
        return 0;
    }
    
    snprintf(manifest_file, sizeof(manifest_file), "%s/manifest.json", manifests_dir);
    if (args.verbose) {
        printf("Copying %s to %s\n", args.manifest, manifest_file);
    }
    
    // Copy manifest file
    FILE *src = fopen(args.manifest, "r");
    FILE *dst = fopen(manifest_file, "w");
    if (src == NULL || dst == NULL) {
        perror("fopen");
        return 0;
    }
    
    int c;
    while ((c = fgetc(src)) != EOF) {
        fputc(c, dst);
    }
    fclose(src);
    fclose(dst);
    
    const char *e2fsdroid_manifest_cmd[6];
    e2fsdroid_manifest_cmd[0] = "e2fsdroid";
    e2fsdroid_manifest_cmd[1] = "-e"; // input is not android_sparse_file
    e2fsdroid_manifest_cmd[2] = "-f";
    e2fsdroid_manifest_cmd[3] = manifests_dir;
    e2fsdroid_manifest_cmd[4] = img_file;
    e2fsdroid_manifest_cmd[5] = NULL;
    
    if (run_command("e2fsdroid", e2fsdroid_manifest_cmd, args.verbose) != 0) {
        fprintf(stderr, "Failed to add manifest to image\n");
        return 0;
    }
    
    // Step 3: Resize image file to save space
    const char *resize2fs_cmd[4];
    resize2fs_cmd[0] = "resize2fs";
    resize2fs_cmd[1] = "-M"; // shrink as small as possible
    resize2fs_cmd[2] = img_file;
    resize2fs_cmd[3] = NULL;
    
    if (run_command("resize2fs", resize2fs_cmd, args.verbose) != 0) {
        fprintf(stderr, "Failed to resize image\n");
        return 0;
    }
    
    // Step 4: package image file and APEX manifest as an APK.
    // The AndroidManifest file is automatically generated.
    snprintf(android_manifest_file, sizeof(android_manifest_file), "%s/AndroidManifest.xml", work_dir);
    
    if (args.verbose) {
        printf("Creating AndroidManifest %s\n", android_manifest_file);
    }
    
    char *android_manifest = prepare_android_manifest(package_name);
    if (android_manifest == NULL) {
        return 0;
    }
    
    fp = fopen(android_manifest_file, "w");
    if (fp == NULL) {
        perror("fopen");
        free(android_manifest);
        return 0;
    }
    
    fputs(android_manifest, fp);
    fclose(fp);
    free(android_manifest);
    
    // Copy manifest to the content dir so that it is also accessible
    // without mounting the image
    snprintf(manifest_file, sizeof(manifest_file), "%s/manifest.json", content_dir);
    src = fopen(args.manifest, "r");
    dst = fopen(manifest_file, "w");
    if (src == NULL || dst == NULL) {
        perror("fopen");
        return 0;
    }
    
    while ((c = fgetc(src)) != EOF) {
        fputc(c, dst);
    }
    fclose(src);
    fclose(dst);
    
    snprintf(unaligned_apex_file, sizeof(unaligned_apex_file), "%s/unaligned.apex", work_dir);
    
    const char *aapt2_cmd[8];
    aapt2_cmd[0] = "aapt2";
    aapt2_cmd[1] = "link";
    aapt2_cmd[2] = "--manifest";
    aapt2_cmd[3] = android_manifest_file;
    aapt2_cmd[4] = "-o";
    aapt2_cmd[5] = unaligned_apex_file;
    aapt2_cmd[6] = NULL;
    
    if (run_command("aapt2", aapt2_cmd, args.verbose) != 0) {
        fprintf(stderr, "Failed to create unaligned APEX\n");
        return 0;
    }
    
    // Change to content directory for zip
    if (getcwd(cwd, sizeof(cwd)) == NULL) {
        perror("getcwd");
        return 0;
    }
    
    if (chdir(content_dir) != 0) {
        perror("chdir");
        return 0;
    }
    
    const char *zip_cmd[6];
    zip_cmd[0] = "zip";
    zip_cmd[1] = "-qrX";
    zip_cmd[2] = "-0"; // don't compress
    zip_cmd[3] = unaligned_apex_file;
    zip_cmd[4] = ".";
    zip_cmd[5] = NULL;
    
    if (run_command("zip", zip_cmd, args.verbose) != 0) {
        fprintf(stderr, "Failed to create zip\n");
        chdir(cwd);
        return 0;
    }
    
    chdir(cwd);
    
    // Step 5: Align files at page boundary for efficient access
    const char *zipalign_cmd[6];
    zipalign_cmd[0] = "zipalign";
    zipalign_cmd[1] = "-f";
    zipalign_cmd[2] = "4096"; // 4k alignment
    zipalign_cmd[3] = unaligned_apex_file;
    zipalign_cmd[4] = args.output;
    zipalign_cmd[5] = NULL;
    
    if (run_command("zipalign", zipalign_cmd, args.verbose) != 0) {
        fprintf(stderr, "Failed to align APEX\n");
        return 0;
    }
    
    if (args.verbose) {
        printf("Created %s\n", args.output);
    }
    
    return 1;
}

int main(int argc, char *argv[]) {
    char work_dir[MAX_PATH];
    
    if (!parse_args(argc, argv)) {
        print_usage(argv[0]);
        return EXIT_FAILURE;
    }
    
    if (args.input_dir[0] == '\0' || args.output[0] == '\0') {
        print_usage(argv[0]);
        return EXIT_FAILURE;
    }
    
    // Create temporary working directory
    snprintf(work_dir, sizeof(work_dir), "/tmp/apexerXXXXXX");
    if (mkdtemp(work_dir) == NULL) {
        perror("mkdtemp");
        return EXIT_FAILURE;
    }
    
    int result = create_apex(work_dir);
    
    // Clean up temporary directory
    char cmd[MAX_PATH];
    snprintf(cmd, sizeof(cmd), "rm -rf %s", work_dir);
    system(cmd);
    
    return result ? EXIT_SUCCESS : EXIT_FAILURE;
}