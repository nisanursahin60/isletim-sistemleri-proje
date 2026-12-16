#include "tasks.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const Task TASKS[] = {
    { "Faktoriyel",   task_factorial   },
    { "Fibonacci",    task_fibonacci   },
    { "Asal Sayim",   task_prime_count },
    { "Pi Hesabi",    task_pi          },
    { "Matris Carp.", task_matrix      },
};
const int TASK_COUNT = (int)(sizeof(TASKS) / sizeof(TASKS[0]));

/* 1) 20! -> unsigned long long'a sığan en büyük faktöriyel */
int task_factorial(TaskResult *out)
{
    const int n = 20;
    unsigned long long f = 1;
    for (int i = 2; i <= n; i++)
        f *= (unsigned long long)i;
    snprintf(out->result, RESULT_STR_LEN, "%d! = %llu", n, f);
    return 0;
}

/* 2) Fibonacci (iteratif) */
int task_fibonacci(TaskResult *out)
{
    const int n = 90;
    unsigned long long a = 0, b = 1;
    for (int i = 0; i < n; i++) {
        unsigned long long t = a + b;
        a = b;
        b = t;
    }
    snprintf(out->result, RESULT_STR_LEN, "F(%d) = %llu", n, a);
    return 0;
}

/* 3) Eratosthenes eleği ile asal sayım */
int task_prime_count(TaskResult *out)
{
    const int limit = 2000000;
    char *is_comp = calloc((size_t)limit + 1, 1);
    if (!is_comp) {
        snprintf(out->result, RESULT_STR_LEN, "bellek ayrilamadi");
        return 1;
    }
    int count = 0;
    for (long i = 2; i <= limit; i++) {
        if (!is_comp[i]) {
            count++;
            for (long j = i * i; j <= limit; j += i)
                is_comp[j] = 1;
        }
    }
    free(is_comp);
    snprintf(out->result, RESULT_STR_LEN, "[2, %d] arasi %d asal", limit, count);
    return 0;
}

/* 4) Leibniz serisi: pi/4 = 1 - 1/3 + 1/5 - ... */
int task_pi(TaskResult *out)
{
    const long terms = 50000000L;
    double sum = 0.0;
    for (long k = 0; k < terms; k++) {
        double term = 1.0 / (2.0 * (double)k + 1.0);
        sum += (k % 2 == 0) ? term : -term;
    }
    snprintf(out->result, RESULT_STR_LEN, "pi ~ %.10f (%ld terim)", 4.0 * sum, terms);
    return 0;
}

/* 5) N x N matris çarpımı, sonuç matrisinin izi (trace) raporlanır */
int task_matrix(TaskResult *out)
{
    const int n = 300;
    double *A = malloc(sizeof(double) * n * n);
    double *B = malloc(sizeof(double) * n * n);
    double *C = calloc((size_t)n * n, sizeof(double));
    if (!A || !B || !C) {
        free(A); free(B); free(C);
        snprintf(out->result, RESULT_STR_LEN, "bellek ayrilamadi");
        return 1;
    }

    for (int i = 0; i < n; i++)
        for (int j = 0; j < n; j++) {
            A[i * n + j] = (double)((i + j) % 10);
            B[i * n + j] = (double)((i * j) % 10);
        }

    /* i-k-j sırası: önbellek dostu */
    for (int i = 0; i < n; i++)
        for (int k = 0; k < n; k++) {
            double a = A[i * n + k];
            for (int j = 0; j < n; j++)
                C[i * n + j] += a * B[k * n + j];
        }

    double trace = 0.0;
    for (int i = 0; i < n; i++)
        trace += C[i * n + i];

    free(A); free(B); free(C);
    snprintf(out->result, RESULT_STR_LEN, "%dx%d, iz(C) = %.0f", n, n, trace);
    return 0;
}
