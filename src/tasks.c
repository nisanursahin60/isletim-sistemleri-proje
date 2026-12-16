/*
 * tasks.c
 * Arayuzdeki "Tum islemleri paralel calistir" ile ayni 10 gorev.
 * Girdi degerleri calc_ops.c'deki ornek (demo) degerlerdir.
 */
#include "tasks.h"
#include "calc_ops.h"

const Task TASKS[] = {
    { OP_ADD },
    { OP_SUB },
    { OP_MUL },
    { OP_DIV },
    { OP_POW },
    { OP_FACT },
    { OP_FIB },
    { OP_PRIME },
    { OP_GCD },
    { OP_PI },
};
const int TASK_COUNT = (int)(sizeof(TASKS) / sizeof(TASKS[0]));

/* Girdiler arayuzle ayni olsun diye CALC_OPS'taki ornek degerler kullanilir */
static double arg_a(int id) { return CALC_OPS[TASKS[id].op].demo_a; }
static double arg_b(int id) { return CALC_OPS[TASKS[id].op].demo_b; }

const char *task_name(int id)
{
    return CALC_OPS[TASKS[id].op].name;
}

void task_input(int id, char *out, size_t len)
{
    calc_format_input(TASKS[id].op, arg_a(id), arg_b(id), out, len);
}

int task_run(int id, TaskResult *out)
{
    return calc_compute(TASKS[id].op, arg_a(id), arg_b(id),
                        out->result, RESULT_STR_LEN);
}
