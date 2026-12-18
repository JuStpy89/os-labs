#define _POSIX_C_SOURCE 200809L
#include <unistd.h>
#include <fcntl.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>

#define MAX_JOBS 100
#define MAX_DEPS 32
#define MAX_ID 9999
#define COMMAND_MAX 256
#define BUFFER_SIZE 131072

typedef struct {
    int id;
    char command[COMMAND_MAX];
    int deps[MAX_DEPS];
    int dep_count;
} Job;

Job jobs[MAX_JOBS];
int job_count = 0;
int run_order[MAX_JOBS];
int graph[MAX_JOBS][MAX_JOBS];
int max_parallel = MAX_JOBS;

void print_text(int fd, const char *text) {
    if (write(fd, text, strlen(text)) < 0) {
        exit(EXIT_FAILURE);
    }
}

void print_number(int fd, int value) {
    char text[16];
    int i = 15;

    text[i] = '\0';
    if (value == 0) {
        i--;
        text[i] = '0';
    }
    while (value > 0) {
        i--;
        text[i] = (char)('0' + value % 10);
        value = value / 10;
    }
    print_text(fd, &text[i]);
}

void error_exit(const char *message) {
    print_text(STDERR_FILENO, message);
    exit(EXIT_FAILURE);
}

char *skip_spaces(char *p) {
    while (*p == ' ' || *p == '\n' || *p == '\t' || *p == '\r') {
        p++;
    }
    return p;
}

char *find_key(char *text, char *key) {
    char pattern[32];
    char *p = text;

    strcpy(pattern, "\"");
    strcat(pattern, key);
    strcat(pattern, "\"");

    while ((p = strstr(p, pattern)) != NULL) {
        char *colon = skip_spaces(p + strlen(pattern));

        if (*colon == ':') {
            return colon + 1;
        }
        p++;
    }
    return NULL;
}

int get_id(char *text, int *out) {
    char *p = find_key(text, "id");
    int value = 0;

    if (p == NULL) {
        return 0;
    }
    p = skip_spaces(p);
    if (*p < '0' || *p > '9') {
        return 0;
    }
    while (*p >= '0' && *p <= '9') {
        value = value * 10 + (*p - '0');
        if (value > MAX_ID) {
            return 0;
        }
        p++;
    }
    p = skip_spaces(p);
    if (*p != ',' && *p != '}' && *p != '\0') {
        return 0;
    }
    *out = value;
    return 1;
}

int get_max_parallel(char *text) {
    char *p = find_key(text, "max_parallel");
    int value = 0;

    if (p == NULL) {
        return MAX_JOBS;
    }
    p = skip_spaces(p);
    if (*p < '0' || *p > '9') {
        error_exit("error: invalid max_parallel\n");
    }
    while (*p >= '0' && *p <= '9') {
        value = value * 10 + (*p - '0');
        if (value > MAX_JOBS) {
            error_exit("error: invalid max_parallel\n");
        }
        p++;
    }
    p = skip_spaces(p);
    if (*p != ',' && *p != '}' && *p != '\0') {
        error_exit("error: invalid max_parallel\n");
    }
    if (value == 0) {
        error_exit("error: invalid max_parallel\n");
    }
    return value;
}

char *matching(char *start) {
    char open_ch = *start;
    char close_ch = (open_ch == '{') ? '}' : ']';
    int depth = 0;
    int in_string = 0;

    for (char *p = start; *p != '\0'; p++) {
        if (in_string) {
            if (*p == '\\' && p[1] != '\0') {
                p++;
            } else if (*p == '"') {
                in_string = 0;
            }
        } else if (*p == '"') {
            in_string = 1;
        } else if (*p == open_ch) {
            depth++;
        } else if (*p == close_ch) {
            depth--;
            if (depth == 0) {
                return p;
            }
        }
    }
    return NULL;
}

int get_string(char *text, char *key, char *out, int size) {
    char *p;
    int i = 0;

    p = find_key(text, key);
    if (p == NULL) {
        return 0;
    }
    p = skip_spaces(p);
    if (*p != '"') {
        return 0;
    }
    p++;

    while (*p != '\0' && *p != '"') {
        char c = *p++;

        if (c == '\\' && *p != '\0') {
            char escaped = *p++;

            if (escaped == 'n') {
                c = '\n';
            } else if (escaped == 't') {
                c = '\t';
            } else if (escaped == 'r') {
                c = '\r';
            } else {
                c = escaped;
            }
        }
        if (i >= size - 1) {
            return 0;
        }
        out[i] = c;
        i++;
    }
    if (*p != '"') {
        return 0;
    }
    out[i] = '\0';
    return 1;
}

int get_deps(char *text, Job *job) {
    char *p = find_key(text, "deps");

    if (p == NULL) {
        return 1;
    }
    p = skip_spaces(p);
    if (*p != '[') {
        return 0;
    }
    p++;

    while (1) {
        int value = 0;

        p = skip_spaces(p);
        if (*p == ']') {
            return 1;
        }
        if (*p < '0' || *p > '9' || job->dep_count == MAX_DEPS) {
            return 0;
        }
        while (*p >= '0' && *p <= '9') {
            value = value * 10 + (*p - '0');
            if (value > MAX_ID) {
                return 0;
            }
            p++;
        }
        job->deps[job->dep_count] = value;
        job->dep_count++;

        p = skip_spaces(p);
        if (*p == ']') {
            return 1;
        }
        if (*p != ',') {
            return 0;
        }
        p++;
        if (*skip_spaces(p) == ']') {
            return 0;
        }
    }
}

void parse_job(char *text) {
    Job *job;

    if (job_count == MAX_JOBS) {
        error_exit("error: too many jobs\n");
    }
    job = &jobs[job_count];
    memset(job, 0, sizeof(Job));

    if (!get_id(text, &job->id) ||
        !get_string(text, "command", job->command, COMMAND_MAX) ||
        !get_deps(text, job)) {
        error_exit("error: failed to parse jobs.json\n");
    }
    if (job->command[0] == '\0') {
        error_exit("error: job has no id or command\n");
    }
    job_count++;
}

void parse_jobs(char *buffer) {
    char *jobs_field = strstr(buffer, "\"jobs\"");
    char *array_end;
    char *p;

    if (jobs_field == NULL) {
        error_exit("error: no jobs field\n");
    }
    p = strchr(jobs_field, '[');
    if (p == NULL) {
        error_exit("error: jobs must be an array\n");
    }
    array_end = matching(p);
    if (array_end == NULL) {
        error_exit("error: invalid jobs array\n");
    }

    p++;
    while (p < array_end) {
        char *start = strchr(p, '{');
        char *end;
        char saved;

        if (start == NULL || start >= array_end) {
            break;
        }
        end = matching(start);
        if (end == NULL || end > array_end) {
            error_exit("error: invalid job object\n");
        }
        saved = *end;
        *end = '\0';
        parse_job(start);
        *end = saved;
        p = end + 1;
    }

    if (job_count == 0) {
        error_exit("error: no jobs\n");
    }
}

void check_dag(void) {
    int in[MAX_JOBS] = {0};
    int out[MAX_JOBS] = {0};
    int work[MAX_JOBS];
    int seen[MAX_JOBS] = {0};
    int queue[MAX_JOBS];
    int starts = 0;
    int ends = 0;
    int head = 0;
    int tail = 0;
    int done = 0;

    for (int i = 0; i < job_count; i++) {
        for (int j = 0; j < i; j++) {
            if (jobs[i].id == jobs[j].id) {
                error_exit("error: duplicate job id\n");
            }
        }
        for (int j = 0; j < jobs[i].dep_count; j++) {
            int dep_id = jobs[i].deps[j];
            int dep = -1;

            for (int k = 0; k < job_count; k++) {
                if (jobs[k].id == dep_id) {
                    dep = k;
                    break;
                }
            }
            if (dep == -1 || dep == i) {
                error_exit("error: invalid dependency\n");
            }
            jobs[i].deps[j] = dep;
            in[i]++;
            out[dep]++;
            graph[i][dep] = 1;
            graph[dep][i] = 1;
        }
    }

    for (int i = 0; i < job_count; i++) {
        work[i] = in[i];
        if (in[i] == 0) {
            starts++;
            queue[tail] = i;
            tail++;
        }
        if (out[i] == 0) {
            ends++;
        }
    }

    while (head < tail) {
        int v = queue[head];

        head++;
        run_order[done] = v;
        done++;
        for (int i = 0; i < job_count; i++) {
            for (int j = 0; j < jobs[i].dep_count; j++) {
                if (jobs[i].deps[j] == v) {
                    work[i]--;
                    if (work[i] == 0) {
                        queue[tail] = i;
                        tail++;
                    }
                }
            }
        }
    }

    if (done != job_count) {
        error_exit("error: cycle in graph\n");
    }
    if (starts == 0) {
        error_exit("error: no start job\n");
    }
    if (ends == 0) {
        error_exit("error: no end job\n");
    }

    head = 0;
    tail = 0;
    queue[tail] = 0;
    tail++;
    seen[0] = 1;
    while (head < tail) {
        int v = queue[head];

        head++;
        for (int i = 0; i < job_count; i++) {
            if (graph[v][i] == 1 && seen[i] == 0) {
                seen[i] = 1;
                queue[tail] = i;
                tail++;
            }
        }
    }

    for (int i = 0; i < job_count; i++) {
        if (seen[i] == 0) {
            error_exit("error: graph is not connected\n");
        }
    }
}

void kill_running(pid_t pids[]) {
    for (int i = 0; i < job_count; i++) {
        if (pids[i] > 0) {
            kill(-pids[i], SIGKILL);
        }
    }
}

void run_dag(void) {
    int finished[MAX_JOBS] = {0};
    int launched[MAX_JOBS] = {0};
    pid_t pids[MAX_JOBS] = {0};
    int running = 0;
    int completed = 0;

    while (completed < job_count) {
        for (int k = 0; k < job_count && running < max_parallel; k++) {
            int i = run_order[k];
            int ready = 1;

            if (launched[i]) {
                continue;
            }
            for (int j = 0; j < jobs[i].dep_count; j++) {
                if (!finished[jobs[i].deps[j]]) {
                    ready = 0;
                    break;
                }
            }
            if (!ready) {
                continue;
            }

            {
                pid_t pid = fork();

                if (pid == -1) {
                    kill_running(pids);
                    error_exit("error: fork failed\n");
                }
                if (pid == 0) {
                    setpgid(0, 0);
                    execl("/bin/sh", "sh", "-c", jobs[i].command, (char *)NULL);
                    _exit(127);
                }
                setpgid(pid, pid);
                launched[i] = 1;
                pids[i] = pid;
                running++;
            }
        }

        if (running == 0) {
            error_exit("error: scheduler stuck\n");
        }

        {
            int status = 0;
            pid_t pid = waitpid(-1, &status, 0);
            int i = -1;

            if (pid == -1) {
                kill_running(pids);
                error_exit("error: waitpid failed\n");
            }
            for (int j = 0; j < job_count; j++) {
                if (pids[j] == pid) {
                    i = j;
                    break;
                }
            }
            if (i == -1) {
                kill_running(pids);
                error_exit("error: waitpid failed\n");
            }
            if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
                kill_running(pids);
                print_text(STDERR_FILENO, "error: job ");
                print_number(STDERR_FILENO, jobs[i].id);
                print_text(STDERR_FILENO, " failed\n");
                exit(EXIT_FAILURE);
            }
            pids[i] = 0;
            finished[i] = 1;
            running--;
            completed++;
            print_text(STDOUT_FILENO, "job ");
            print_number(STDOUT_FILENO, jobs[i].id);
            print_text(STDOUT_FILENO, " done\n");
        }
    }
}

int main(int argc, char **argv) {
    static char buffer[BUFFER_SIZE];
    const char *path = "jobs.json";
    int file_fd;
    ssize_t bytes;

    if (argc > 1) {
        path = argv[1];
    }
    file_fd = open(path, O_RDONLY);
    if (file_fd == -1) {
        error_exit("error: failed to open config file\n");
    }
    bytes = read(file_fd, buffer, BUFFER_SIZE - 1);
    if (bytes == BUFFER_SIZE - 1) {
        char extra;

        if (read(file_fd, &extra, 1) > 0) {
            error_exit("error: config file is too large\n");
        }
    }
    close(file_fd);
    if (bytes == 0) {
        error_exit("error: config file is empty\n");
    }
    if (bytes < 0) {
        error_exit("error: failed to read config file\n");
    }
    buffer[bytes] = '\0';

    parse_jobs(buffer);
    max_parallel = get_max_parallel(buffer);
    check_dag();
    run_dag();

    print_text(STDOUT_FILENO, "dag completed\n");
    return EXIT_SUCCESS;
}
