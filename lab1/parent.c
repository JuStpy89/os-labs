#include <unistd.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <fcntl.h>

int main() {
    char file_name[256];
    ssize_t file_name_len = read(STDIN_FILENO, file_name, sizeof(file_name) - 1);
    if (file_name_len <= 0) {
        write(STDERR_FILENO, "error: failed to read file name\n", 32);
        exit(EXIT_FAILURE);
    }

    if (file_name[file_name_len - 1] == '\n') {
        file_name[file_name_len - 1] = '\0';
    } else {
        file_name[file_name_len] = '\0';
    }

    int file_fd = open(file_name, O_RDONLY);
    if (file_fd == -1) {
        write(STDERR_FILENO, "error: failed to open file\n", 27);
        exit(EXIT_FAILURE);
    }
    
    int child_to_parent[2];
    if (pipe(child_to_parent) == -1) {
        write(STDERR_FILENO, "error: pipe failed\n", 19);
        exit(EXIT_FAILURE);
    }

    pid_t pid = fork();
    if (pid == -1) {
        write(STDERR_FILENO, "error: fork failed\n", 19);
        exit(EXIT_FAILURE);
    }

    if (pid == 0) {
        close(child_to_parent[0]);

        if (dup2(file_fd, STDIN_FILENO) == -1) {
            write(STDERR_FILENO, "error: dup2 stdin failed\n", 25);
            exit(EXIT_FAILURE);
        }
        close(file_fd);
        
        if (dup2(child_to_parent[1], STDOUT_FILENO) == -1) {
            write(STDERR_FILENO, "error: dup2 stdout failed\n", 26);
            exit(EXIT_FAILURE);
        }
        close(child_to_parent[1]);
        
        execl("./child", "child", NULL);
        
        write(STDERR_FILENO, "error: execl failed\n", 20);
        exit(EXIT_FAILURE);
    }

    close(file_fd);
    close(child_to_parent[1]);

    char buffer[1024];
    ssize_t bytes = 0;
    ssize_t written = 0;

    while ((bytes = read(child_to_parent[0], buffer, sizeof(buffer))) > 0) {
        written = write(STDOUT_FILENO, buffer, bytes);
        if (written != bytes) {
            write(STDERR_FILENO, "error: failed to write to stdout\n", 33);
            exit(EXIT_FAILURE);
        }
    }
    
    if (bytes < 0) {
        write(STDERR_FILENO, "error: failed to read from child\n", 33);
        exit(EXIT_FAILURE);
    }
    close(child_to_parent[0]);
    
    wait(NULL);
    return 0;
}