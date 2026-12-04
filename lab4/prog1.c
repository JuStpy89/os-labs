#include "library.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

void print_text(int fd, const char *text) {
    write(fd, text, strlen(text));
}

void print_result(float result) {
    char buffer[64];
    snprintf(buffer, sizeof(buffer), "result: %.6f\n", result);
    print_text(STDOUT_FILENO, buffer);
}

int main() {
    char buffer[256];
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
            } else if (command == 1) {
                float a = strtof(ptr, &ptr);
                float b = strtof(ptr, &ptr);
                float e = strtof(ptr, &ptr);
                print_result(sin_integral(a, b, e));
            } else if (command == 2) {
                float a = strtof(ptr, &ptr);
                float b = strtof(ptr, &ptr);
                print_result(area(a, b));
            } else {
                print_text(STDERR_FILENO, "error: unknown command\n");
            }
            line = strtok(NULL, "\n");
        }
    }
    return 0;
}
