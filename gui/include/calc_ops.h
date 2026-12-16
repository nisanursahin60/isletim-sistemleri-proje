#ifndef CALC_OPS_H
#define CALC_OPS_H

/*
 * calc_ops.h
 * Hesap makinesinin islemleri. Bu dosya GTK'dan bagimsizdir:
 * hesaplamalar Child Process icinde calisir.
 */

#include <stddef.h>
#include <sys/types.h>

#define CALC_TEXT_LEN 128

typedef enum {
    OP_ADD = 0,   /* a + b                         */
    OP_SUB,       /* a - b                         */
    OP_MUL,       /* a * b                         */
    OP_DIV,       /* a / b   (b = 0 -> hata)       */
    OP_POW,       /* a ^ b                         */
    OP_FACT,      /* a!      (0..20)               */
    OP_FIB,       /* F(a)    (0..93)               */
    OP_PRIME,     /* [2, a] arasi asal sayisi      */
    OP_GCD,       /* EBOB / EKOK (a, b)            */
    OP_PI,        /* Leibniz ile pi, a terim       */
    OP_COUNT
} CalcOp;

typedef struct {
    const char *name;      /* Arayuzde gorunen ad          */
    int         needs_b;   /* Ikinci sayi gerekli mi?      */
    double      demo_a;    /* "Hepsini calistir" ornegi    */
    double      demo_b;
} CalcOpInfo;

extern const CalcOpInfo CALC_OPS[OP_COUNT];

/* Child -> Parent pipe mesaji (sabit boyutlu, PIPE_BUF'tan kucuk) */
typedef struct {
    int    job_id;
    pid_t  pid;
    int    op;
    double a, b;
    int    ok;                     /* 1: basarili, 0: hata */
    char   text[CALC_TEXT_LEN];    /* Sonuc veya hata metni */
    double elapsed_ms;
} CalcResult;

/*
 * Islemi hesaplar, sonucu 'out' icine yazar.
 * Donus: 0 basarili, 1 hata (gecersiz girdi, sifira bolme vb.)
 */
int calc_compute(int op, double a, double b, char *out, size_t len);

/* "12 + 30", "20!" gibi okunabilir girdi metni uretir. */
void calc_format_input(int op, double a, double b, char *out, size_t len);

#endif /* CALC_OPS_H */
