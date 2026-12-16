/*
 * calc_ops.c
 * Hesap makinesi islemleri. Her biri ayri bir Child Process icinde calisir.
 */

#include "calc_ops.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

const CalcOpInfo CALC_OPS[OP_COUNT] = {
    [OP_ADD]   = { "Toplama (a + b)",            1, 12,        30 },
    [OP_SUB]   = { "Çıkarma (a - b)",            1, 100,       58 },
    [OP_MUL]   = { "Çarpma (a × b)",             1, 123,       456 },
    [OP_DIV]   = { "Bölme (a ÷ b)",              1, 22,        7 },
    [OP_POW]   = { "Üs alma (a ^ b)",            1, 2,         32 },
    [OP_FACT]  = { "Faktöriyel (a!)",            0, 20,        0 },
    [OP_FIB]   = { "Fibonacci F(a)",             0, 90,        0 },
    [OP_PRIME] = { "Asal sayı say [2, a]",       0, 10000000,  0 },
    [OP_GCD]   = { "EBOB / EKOK (a, b)",         1, 84,        36 },
    [OP_PI]    = { "Pi tahmini (a terim)",       0, 300000000, 0 },
};

/* x tamsayi mi ve [min, max] araliginda mi? */
static int is_int_in(double x, double min, double max)
{
    return x == floor(x) && x >= min && x <= max;
}

int calc_compute(int op, double a, double b, char *out, size_t len)
{
    switch (op) {
    case OP_ADD:
        snprintf(out, len, "%.10g", a + b);
        return 0;

    case OP_SUB:
        snprintf(out, len, "%.10g", a - b);
        return 0;

    case OP_MUL:
        snprintf(out, len, "%.10g", a * b);
        return 0;

    case OP_DIV:
        if (b == 0.0) {
            snprintf(out, len, "HATA: sıfıra bölme");
            return 1;
        }
        snprintf(out, len, "%.10g", a / b);
        return 0;

    case OP_POW: {
        double r = pow(a, b);
        if (isnan(r) || isinf(r)) {
            snprintf(out, len, "HATA: sonuç tanımsız veya çok büyük");
            return 1;
        }
        snprintf(out, len, "%.10g", r);
        return 0;
    }

    case OP_FACT: {
        if (!is_int_in(a, 0, 20)) {
            snprintf(out, len, "HATA: a, 0-20 arası tamsayı olmalı");
            return 1;
        }
        unsigned long long f = 1;
        for (int i = 2; i <= (int)a; i++)
            f *= (unsigned long long)i;
        snprintf(out, len, "%llu", f);
        return 0;
    }

    case OP_FIB: {
        if (!is_int_in(a, 0, 93)) {
            snprintf(out, len, "HATA: a, 0-93 arası tamsayı olmalı");
            return 1;
        }
        unsigned long long x = 0, y = 1;
        for (int i = 0; i < (int)a; i++) {
            unsigned long long t = x + y;
            x = y;
            y = t;
        }
        snprintf(out, len, "%llu", x);
        return 0;
    }

    case OP_PRIME: {
        if (!is_int_in(a, 2, 100000000)) {
            snprintf(out, len, "HATA: a, 2-100.000.000 arası tamsayı olmalı");
            return 1;
        }
        long limit = (long)a;
        char *comp = calloc((size_t)limit + 1, 1);
        if (!comp) {
            snprintf(out, len, "HATA: bellek ayrılamadı");
            return 1;
        }
        long count = 0;
        for (long i = 2; i <= limit; i++) {
            if (!comp[i]) {
                count++;
                for (long j = i * i; j <= limit; j += i)
                    comp[j] = 1;
            }
        }
        free(comp);
        snprintf(out, len, "%ld asal sayı", count);
        return 0;
    }

    case OP_GCD: {
        if (!is_int_in(a, 1, 1e15) || !is_int_in(b, 1, 1e15)) {
            snprintf(out, len, "HATA: a ve b pozitif tamsayı olmalı");
            return 1;
        }
        unsigned long long x = (unsigned long long)a, y = (unsigned long long)b;
        while (y != 0) {
            unsigned long long t = x % y;
            x = y;
            y = t;
        }
        unsigned long long gcd = x;
        double lcm = (a / (double)gcd) * b;
        snprintf(out, len, "EBOB = %llu, EKOK = %.0f", gcd, lcm);
        return 0;
    }

    case OP_PI: {
        if (!is_int_in(a, 1, 10000000000.0)) {
            snprintf(out, len, "HATA: a, 1-10.000.000.000 arası tamsayı olmalı");
            return 1;
        }
        long long terms = (long long)a;
        double sum = 0.0;
        for (long long k = 0; k < terms; k++) {
            double t = 1.0 / (2.0 * (double)k + 1.0);
            sum += (k % 2 == 0) ? t : -t;
        }
        snprintf(out, len, "%.12f", 4.0 * sum);
        return 0;
    }

    default:
        snprintf(out, len, "HATA: bilinmeyen işlem");
        return 1;
    }
}

void calc_format_input(int op, double a, double b, char *out, size_t len)
{
    switch (op) {
    case OP_ADD:   snprintf(out, len, "%.10g + %.10g", a, b);  break;
    case OP_SUB:   snprintf(out, len, "%.10g - %.10g", a, b);  break;
    case OP_MUL:   snprintf(out, len, "%.10g × %.10g", a, b);  break;
    case OP_DIV:   snprintf(out, len, "%.10g ÷ %.10g", a, b);  break;
    case OP_POW:   snprintf(out, len, "%.10g ^ %.10g", a, b);  break;
    case OP_FACT:  snprintf(out, len, "%.10g!", a);            break;
    case OP_FIB:   snprintf(out, len, "F(%.10g)", a);          break;
    case OP_PRIME: snprintf(out, len, "[2, %.10g]", a);        break;
    case OP_GCD:   snprintf(out, len, "(%.10g, %.10g)", a, b); break;
    case OP_PI:    snprintf(out, len, "%.10g terim", a);       break;
    default:       snprintf(out, len, "?");                    break;
    }
}
