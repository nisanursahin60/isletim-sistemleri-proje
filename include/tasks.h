#ifndef TASKS_H
#define TASKS_H

/*
 * tasks.h
 * Terminal programinin gorev tablosu. Hesaplamalarin kendisi
 * gui/src/calc_ops.c icindedir; boylece terminal programi ve
 * arayuz ayni 10 islemi ayni kodla yapar.
 */

#include <stddef.h>
#include "common.h"

typedef struct {
    int op;         /* CalcOp (calc_ops.h); girdiler CALC_OPS'taki ornek degerler */
} Task;

extern const Task TASKS[];
extern const int  TASK_COUNT;

/* Gorevin adi ("Toplama (a + b)" gibi) */
const char *task_name(int id);

/* Gorevin okunabilir girdisi ("12 + 30" gibi) */
void task_input(int id, char *out, size_t len);

/* Gorevi calistirir, sonucu out->result'a yazar. 0: basarili, 1: hata */
int task_run(int id, TaskResult *out);

#endif /* TASKS_H */
