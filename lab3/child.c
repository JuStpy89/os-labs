#define _POSIX_C_SOURCE 200809L
#include <unistd.h>
#include <stdlib.h>
#include <fcntl.h>
#include <semaphore.h>
#include <sys/mman.h>

#define RESULT_MAX 256

typedef struct {
    int done;
    int length;
    char result[RESULT_MAX];
} SharedData;

void child_error(SharedData *data, sem_t *filled, const char *message) {
    int len = 0;
    while (message[len] != '\0') {
        len++;
    }
    write(STDERR_FILENO, message, len);
    if (data != NULL) {
        data->done = 1;
        if (filled != NULL) {
            sem_post(filled);
        }
    }
    exit(EXIT_FAILURE);
}

int format_number(char *out, long long num) {
    int i = 0;

    if (num == 0) {
        out[i++] = '0';
        out[i++] = '\n';
        return i;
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

    return i;
}

void send_number(SharedData *data, sem_t *filled, sem_t *empty, long long num) {
    if (sem_wait(empty) == -1) {
        child_error(data, filled, "error: sem_wait failed\n");
    }

    data->length = format_number(data->result, num);
    data->done = 0;

    if (sem_post(filled) == -1) {
        child_error(data, filled, "error: sem_post failed\n");
    }
}

int main(int argc, char *argv[]) {
    if (argc != 4) {
        child_error(NULL, NULL, "error: wrong arguments\n");
    }

    int shm_fd = shm_open(argv[1], O_RDWR, 0);
    if (shm_fd == -1) {
        child_error(NULL, NULL, "error: shm_open failed\n");
    }

    SharedData *data = mmap(NULL, sizeof(SharedData), PROT_READ | PROT_WRITE, MAP_SHARED, shm_fd, 0);
    if (data == MAP_FAILED) {
        child_error(NULL, NULL, "error: mmap failed\n");
    }
    close(shm_fd);

    sem_t *filled = sem_open(argv[2], 0);
    if (filled == SEM_FAILED) {
        child_error(data, NULL, "error: sem_open filled failed\n");
    }

    sem_t *empty = sem_open(argv[3], 0);
    if (empty == SEM_FAILED) {
        child_error(data, filled, "error: sem_open empty failed\n");
    }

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
                        send_number(data, filled, empty, sum);
                        sum = 0;
                        has_numbers = 0;
                    }
                }
            }
        }
    }

    if (bytes < 0) {
        child_error(data, filled, "error: failed to read from stdin\n");
    }

    if (in_num) {
        if (is_negative) current_num = -current_num;
        sum += current_num;
        send_number(data, filled, empty, sum);
    } else if (has_numbers) {
        send_number(data, filled, empty, sum);
    }

    if (sem_wait(empty) == -1) {
        child_error(data, filled, "error: sem_wait failed\n");
    }

    data->done = 1;
    data->length = 0;
    if (sem_post(filled) == -1) {
        child_error(data, filled, "error: sem_post failed\n");
    }

    sem_close(filled);
    sem_close(empty);
    munmap(data, sizeof(SharedData));
    return EXIT_SUCCESS;
}
