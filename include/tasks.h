#ifndef TASKS_H
#define TASKS_H

#include "common.h"

/* Her görev sonucu out->result alanına yazar. 0: başarılı, !=0: hata */
typedef int (*task_fn)(TaskResult *out);

typedef struct {
    const char *name;
    task_fn     fn;
} Task;

int task_factorial(TaskResult *out);   /* 20!                         */
int task_fibonacci(TaskResult *out);   /* F(90)                       */
int task_prime_count(TaskResult *out); /* 2.000.000'a kadar asal sayı */
int task_pi(TaskResult *out);          /* Leibniz serisi ile Pi       */
int task_matrix(TaskResult *out);      /* 300x300 matris çarpımı      */

extern const Task TASKS[];
extern const int  TASK_COUNT;

#endif /* TASKS_H */
