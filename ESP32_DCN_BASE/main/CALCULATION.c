/*
 * CALCULATION.c
 *
 * Reads the formula from left to right: SUM = PRODUCT + PRODUCT ..., PRODUCT = ONE * ONE ..., ONE = number, name,
 * function or ( SUM ). DEPTH limits the brackets, so a formula cannot use up the stack.
 */
#include <ctype.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "CALCULATION.h"

#define DEPTH_MAX 8
#define NAME_MAX_ 24

typedef struct {
    const char *AT;
    CALC_NAME_t GET;
    void *ARG;
    const char *WHY;
    int DEPTH;
} CALC_t;

static double SUM(CALC_t *C);

static double BAD(CALC_t *C, const char *WHY) {
    if (C->WHY == NULL) {
        C->WHY = WHY;
    }
    return 0;
}

static bool NEXT_IS(CALC_t *C, char X) {
    while (*C->AT == ' ') {
        C->AT++;
    }
    if (*C->AT != X) {
        return false;
    }
    C->AT++;
    return true;
}

/* After the opening bracket, up to the closing one. */
static double FUNCTION(CALC_t *C, const char *NAME) {
    /* ARGS: how many values. 0: one or more. */
    static const struct {
        const char *NAME;
        int ARGS;
    } LIST[] = {{"MIN", 0}, {"MAX", 0}, {"AVG", 0}, {"ABS", 1}, {"SQRT", 1}, {"ROUND", 1}, {"TRUNC", 1}, {"EXP", 1},
                {"LN", 1},  {"SIN", 1}, {"COS", 1}, {"TAN", 1}, {"MOD", 2},  {"POW", 2},   {"LIMIT", 3}, {"SEL", 3}};
    const int COUNT = sizeof(LIST) / sizeof(LIST[0]);
    double A[3] = {0};
    int F = 0;
    while (F < COUNT && strcasecmp(LIST[F].NAME, NAME) != 0) {
        F++;
    }
    if (F == COUNT) {
        return BAD(C, "HAS AN UNKNOWN FUNCTION");
    }
    double V = A[0] = SUM(C);
    int N = 1;
    while (C->WHY == NULL && NEXT_IS(C, ',')) {
        double X = SUM(C);
        V = F == 0 ? fmin(V, X) : F == 1 ? fmax(V, X) : V + X;
        if (N < 3) {
            A[N] = X;
        }
        N++;
    }
    if (!NEXT_IS(C, ')')) {
        return BAD(C, "HAS NO CLOSING BRACKET");
    }
    if (LIST[F].ARGS > 0 && N != LIST[F].ARGS) {
        return BAD(C, N > LIST[F].ARGS ? "HAS A FUNCTION WITH TOO MANY VALUES" : "HAS A FUNCTION WITH TOO FEW VALUES");
    }
    switch (F) {
    case 0:
    case 1:
        return V;
    case 2:
        return V / N;
    case 3:
        return fabs(V);
    case 4:
        return sqrt(V);
    case 5:
        return round(V);
    case 6:
        return trunc(V);
    case 7:
        return exp(V);
    case 8:
        return log(V);
    case 9:
        return sin(V);
    case 10:
        return cos(V);
    case 11:
        return tan(V);
    case 12:
        return fmod(A[0], A[1]);
    case 13:
        return pow(A[0], A[1]);
    case 14: // LIMIT(lowest, value, highest), as in IEC 61131-3
        return fmin(fmax(A[1], A[0]), A[2]);
    default: // SEL(switch, value for 0, value for 1)
        return A[0] != 0 ? A[2] : A[1];
    }
}

static double NAME_VALUE(CALC_t *C) {
    char NAME[NAME_MAX_];
    size_t N = 0;
    double V = 0;
    while (isalnum((unsigned char)*C->AT) || *C->AT == '_') {
        if (N == sizeof(NAME) - 1) {
            return BAD(C, "HAS A NAME THAT IS TOO LONG");
        }
        NAME[N++] = *C->AT++;
    }
    NAME[N] = '\0';
    if (NEXT_IS(C, '(')) {
        return FUNCTION(C, NAME);
    }
    return C->GET(NAME, &V, C->ARG) ? V : BAD(C, "HAS A NAME WITHOUT A VALUE");
}

static double ONE(CALC_t *C) {
    double V = 0;
    if (C->WHY != NULL) {
        return 0;
    }
    if (++C->DEPTH > DEPTH_MAX) {
        return BAD(C, "HAS TOO MANY BRACKETS");
    }
    if (NEXT_IS(C, '-')) {
        V = -ONE(C);
    } else if (NEXT_IS(C, '(')) {
        V = SUM(C);
        if (!NEXT_IS(C, ')')) {
            BAD(C, "HAS NO CLOSING BRACKET");
        }
    } else if (isdigit((unsigned char)*C->AT) || *C->AT == '.') {
        char *END;
        V = strtod(C->AT, &END);
        if (END == C->AT) {
            BAD(C, "HAS A WRONG NUMBER");
        }
        C->AT = END;
    } else if (isalpha((unsigned char)*C->AT) || *C->AT == '_') {
        V = NAME_VALUE(C);
    } else {
        BAD(C, *C->AT == '\0' ? "IS NOT COMPLETE" : "HAS A CHARACTER THAT DOES NOT FIT");
    }
    C->DEPTH--;
    return V;
}

static double PRODUCT(CALC_t *C) {
    double V = ONE(C);
    while (C->WHY == NULL) {
        if (NEXT_IS(C, '*')) {
            V *= ONE(C);
        } else if (NEXT_IS(C, '/')) {
            V /= ONE(C); // by zero: no finite result, see CALCULATE
        } else {
            break;
        }
    }
    return V;
}

static double SUM(CALC_t *C) {
    double V = PRODUCT(C);
    while (C->WHY == NULL) {
        if (NEXT_IS(C, '+')) {
            V += PRODUCT(C);
        } else if (NEXT_IS(C, '-')) {
            V -= PRODUCT(C);
        } else {
            break;
        }
    }
    return V;
}

const char *CALCULATE(const char *FORMULA, CALC_NAME_t GET, void *ARG, double *OUT) {
    CALC_t C = {.AT = FORMULA, .GET = GET, .ARG = ARG};
    double V = SUM(&C);
    if (C.WHY == NULL && !NEXT_IS(&C, '\0')) {
        BAD(&C, "HAS A CHARACTER THAT DOES NOT FIT");
    }
    if (C.WHY == NULL && !isfinite(V)) {
        BAD(&C, "HAS NO RESULT, FOR EXAMPLE A DIVISION BY 0");
    }
    *OUT = V;
    return C.WHY;
}
