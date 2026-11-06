#include <unistd.h>
#include <stdlib.h>

void write_number(long long num) {
    char out[32];
    int i = 0;
    
    if (num == 0) {
        write(STDOUT_FILENO, "0\n", 2);
        return;
    }
    
    int is_negative = 0;
    if (num < 0) {
        is_negative = 1;
        num = -num;
    }
    
    char temp[32];
    int j = 0;
    while (num > 0) {
        temp[j++] = '0' + (num % 10);
        num /= 10;
    }
    
    if (is_negative) {
        temp[j++] = '-';
    }
    
    for (int k = j - 1; k >= 0; k--) {
        out[i++] = temp[k];
    }
    out[i++] = '\n';
    
    write(STDOUT_FILENO, out, i);
}

int main() {
    char buffer[1024];
    ssize_t bytes = 0;

    long long sum = 0;
    long long current_num = 0;
    int in_num = 0;
    int is_negative = 0;
    int has_numbers = 0;

    while ((bytes = read(STDIN_FILENO, buffer, sizeof(buffer))) > 0) {
        for (ssize_t i = 0; i < bytes; i++) {
            char c = buffer[i];

            if (c >= '0' && c <= '9') {
                current_num = current_num * 10 + (c - '0');
                in_num = 1;
                has_numbers = 1;
            } else if (c == '-' && !in_num) {
                is_negative = 1;
                in_num = 1;
                has_numbers = 1;
            } else {
                if (in_num) {
                    if (is_negative) current_num = -current_num;
                    sum += current_num;
                    
                    current_num = 0;
                    in_num = 0;
                    is_negative = 0;
                }
                
                if (c == '\n') {
                    if (has_numbers) {
                        write_number(sum);
                        sum = 0;
                        has_numbers = 0;
                    }
                }
            }
        }
    }

    if (bytes < 0) {
        write(STDERR_FILENO, "error: failed to read from stdin\n", 33);
        exit(EXIT_FAILURE);
    }
    
    if (in_num) {
        if (is_negative) current_num = -current_num;
        sum += current_num;
        write_number(sum);
    } else if (has_numbers) {
        write_number(sum);
    }
    return 0;
}