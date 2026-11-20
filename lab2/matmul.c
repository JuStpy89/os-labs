#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <time.h>
#include <math.h>

typedef struct {
    double re;
    double im;
} complex_t;

complex_t *A, *B, *C_seq, *C_par;
int N, M, P;

typedef struct {
    int start;
    int end;
} thread_arg;

void count_row(complex_t *C, int i)
{
    for (int j = 0; j < P; j++) {
        double re = 0, im = 0;
        for (int k = 0; k < M; k++) {
            complex_t a = A[i * M + k];
            complex_t b = B[k * P + j];
            re += a.re * b.re - a.im * b.im;
            im += a.re * b.im + a.im * b.re;
        }
        C[i * P + j].re = re;
        C[i * P + j].im = im;
    }
}

void *thread_func(void *arg)
{
    thread_arg *t = (thread_arg *)arg;
    for (int i = t->start; i < t->end; i++)
        count_row(C_par, i);
    return NULL;
}

double now_ms()
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1000.0 + ts.tv_nsec / 1e6;
}

int main(int argc, char *argv[])
{
    if (argc != 5) {
        printf("использование: %s <потоки> <N> <M> <P>\n", argv[0]);
        return 1;
    }
    int threads = atoi(argv[1]);
    N = atoi(argv[2]);
    M = atoi(argv[3]);
    P = atoi(argv[4]);

    if (threads < 1 || N < 1 || M < 1 || P < 1) {
        printf("параметры должны быть больше нуля\n");
        return 1;
    }

    srand(time(NULL));

    A = malloc(sizeof(complex_t) * N * M);
    B = malloc(sizeof(complex_t) * M * P);
    C_seq = malloc(sizeof(complex_t) * N * P);
    C_par = malloc(sizeof(complex_t) * N * P);
    if (!A || !B || !C_seq || !C_par) {
        printf("не хватило памяти\n");
        return 1;
    }

    for (int i = 0; i < N * M; i++) {
        A[i].re = rand() % 21 - 10;
        A[i].im = rand() % 21 - 10;
    }
    for (int i = 0; i < M * P; i++) {
        B[i].re = rand() % 21 - 10;
        B[i].im = rand() % 21 - 10;
    }

    double t1 = now_ms();
    for (int i = 0; i < N; i++)
        count_row(C_seq, i);
    double time_seq = now_ms() - t1;

    pthread_t *tid = malloc(sizeof(pthread_t) * threads);
    thread_arg *args = malloc(sizeof(thread_arg) * threads);

    int rows_per_thread = N / threads;
    int extra = N % threads;
    int start = 0;

    double t2 = now_ms();
    for (int i = 0; i < threads; i++) {
        int rows = rows_per_thread;
        if (i < extra)
            rows++;
        args[i].start = start;
        args[i].end = start + rows;
        start += rows;

        pthread_create(&tid[i], NULL, thread_func, &args[i]);
    }
    for (int i = 0; i < threads; i++)
        pthread_join(tid[i], NULL);
    double time_par = now_ms() - t2;

    free(tid);
    free(args);

    int ok = 1;
    for (int i = 0; i < N * P; i++) {
        if (fabs(C_seq[i].re - C_par[i].re) > 1e-6 ||
            fabs(C_seq[i].im - C_par[i].im) > 1e-6) {
            ok = 0;
            break;
        }
    }
    if (ok)
        printf("проверка пройдена\n");
    else
        printf("ошибка: результаты не совпадают!\n");

    double speedup = time_seq / time_par;
    double efficiency = speedup / threads;

    printf("последовательно: %.3f мс\n", time_seq);
    printf("параллельно (%d потоков): %.3f мс\n", threads, time_par);
    printf("ускорение: %.2f\n", speedup);
    printf("эффективность: %.3f\n", efficiency);

    free(A);
    free(B);
    free(C_seq);
    free(C_par);
    return 0;
}