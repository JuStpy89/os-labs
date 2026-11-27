#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <unistd.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <semaphore.h>
#include <sys/mman.h>

#define RESULT_MAX 256

typedef struct {
    int done;
    int length;
    char result[RESULT_MAX];
} SharedData;

void parent_error(const char *message) {
    int len = 0;
    while (message[len] != '\0') {
        len++;
    }
    write(STDERR_FILENO, message, len);
    exit(EXIT_FAILURE);
}

int main() {
    char file_name[256];
    ssize_t file_name_len = read(STDIN_FILENO, file_name, sizeof(file_name) - 1);
    if (file_name_len <= 0) {
        parent_error("error: failed to read file name\n");
    }

    if (file_name[file_name_len - 1] == '\n') {
        file_name[file_name_len - 1] = '\0';
    } else {
        file_name[file_name_len] = '\0';
    }

    int file_fd = open(file_name, O_RDONLY);
    if (file_fd == -1) {
        parent_error("error: failed to open file\n");
    }

    char shm_name[64];
    char filled_name[64];
    char empty_name[64];
    snprintf(shm_name, sizeof(shm_name), "/lab3_shm_%d", getpid());
    snprintf(filled_name, sizeof(filled_name), "/lab3_filled_%d", getpid());
    snprintf(empty_name, sizeof(empty_name), "/lab3_empty_%d", getpid());

    shm_unlink(shm_name);
    sem_unlink(filled_name);
    sem_unlink(empty_name);

    int shm_fd = shm_open(shm_name, O_CREAT | O_RDWR, 0600);
    if (shm_fd == -1) {
        parent_error("error: shm_open failed\n");
    }

    if (ftruncate(shm_fd, sizeof(SharedData)) == -1) {
        parent_error("error: ftruncate failed\n");
    }

    SharedData *data = mmap(NULL, sizeof(SharedData), PROT_READ | PROT_WRITE, MAP_SHARED, shm_fd, 0);
    if (data == MAP_FAILED) {
        parent_error("error: mmap failed\n");
    }
    close(shm_fd);
    data->done = 0;

    sem_t *filled = sem_open(filled_name, O_CREAT, 0600, 0);
    sem_t *empty = sem_open(empty_name, O_CREAT, 0600, 1);
    if (filled == SEM_FAILED || empty == SEM_FAILED) {
        parent_error("error: sem_open failed\n");
    }

    pid_t pid = fork();
    if (pid == -1) {
        parent_error("error: fork failed\n");
    }

    if (pid == 0) {
        if (dup2(file_fd, STDIN_FILENO) == -1) {
            data->done = 1;
            sem_post(filled);
            parent_error("error: dup2 stdin failed\n");
        }
        close(file_fd);

        execl("./child", "child", shm_name, filled_name, empty_name, NULL);

        data->done = 1;
        sem_post(filled);
        parent_error("error: execl failed\n");
    }

    close(file_fd);

    while (1) {
        if (sem_wait(filled) == -1) {
            parent_error("error: sem_wait failed\n");
        }
        if (data->done) {
            break;
        }

        ssize_t written = write(STDOUT_FILENO, data->result, data->length);
        if (written != data->length) {
            parent_error("error: failed to write to stdout\n");
        }

        if (sem_post(empty) == -1) {
            parent_error("error: sem_post failed\n");
        }
    }

    int status = 0;
    if (wait(&status) == -1) {
        parent_error("error: wait failed\n");
    }

    sem_close(filled);
    sem_close(empty);
    sem_unlink(filled_name);
    sem_unlink(empty_name);
    munmap(data, sizeof(SharedData));
    shm_unlink(shm_name);

    if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
