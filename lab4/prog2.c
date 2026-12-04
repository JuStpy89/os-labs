#include "library.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <dlfcn.h>

void *handle = NULL;
sin_integral_func *sin_integral_ptr = NULL;
area_func *area_ptr = NULL;

void print_text(int fd, const char *text) {
    write(fd, text, strlen(text));
}

void print_result(float result) {
    char buffer[64];
    snprintf(buffer, sizeof(buffer), "result: %.6f\n", result);
    print_text(STDOUT_FILENO, buffer);
}

int load_library(const char *path) {
    handle = dlopen(path, RTLD_NOW);
    if (handle == NULL) {
        print_text(STDERR_FILENO, "error: failed to load library\n");
        return 0;
    }
    sin_integral_ptr = (sin_integral_func *)dlsym(handle, "sin_integral");
    area_ptr = (area_func *)dlsym(handle, "area");
    if (sin_integral_ptr == NULL || area_ptr == NULL) {
        dlclose(handle);
        print_text(STDERR_FILENO, "error: failed to find function\n");
        return 0;
    }
    return 1;
}

int main() {
    int current = 0;
    char buffer[256];

    if (!load_library("./lib1.so")) {
        return 1;
    }

    while (1) {
        ssize_t bytes = read(STDIN_FILENO, buffer, sizeof(buffer) - 1);
        if (bytes == -1) {
            print_text(STDERR_FILENO, "error: failed to read from stdin\n");
            return 1;
        }
        if (bytes == 0) {
            break;
        }
        buffer[bytes] = '\0';

        char *line = strtok(buffer, "\n");
        while (line != NULL) {
            char *ptr;
            int command = (int)strtol(line, &ptr, 10);
            if (ptr == line) {
                print_text(STDERR_FILENO, "error: failed to read command\n");
            } else if (command == 0) {
                dlclose(handle);
                if (current == 0) {
                    current = 1;
                    if (!load_library("./lib2.so")) {
                        return 1;
                    }
                    print_text(STDOUT_FILENO, "switched implementation to lib2\n");
                } else {
                    current = 0;
                    if (!load_library("./lib1.so")) {
                        return 1;
                    }
                    print_text(STDOUT_FILENO, "switched implementation to lib1\n");
                }
            } else if (command == 1) {
                float a = strtof(ptr, &ptr);
                float b = strtof(ptr, &ptr);
                float e = strtof(ptr, &ptr);
                print_result(sin_integral_ptr(a, b, e));
            } else if (command == 2) {
                float a = strtof(ptr, &ptr);
                float b = strtof(ptr, &ptr);
                print_result(area_ptr(a, b));
            } else {
                print_text(STDERR_FILENO, "error: unknown command\n");
            }
            line = strtok(NULL, "\n");
        }
    }
    dlclose(handle);
    return 0;
}
