/*
 * CALCULATION.h
 *
 * Calculated values: a formula with the names of other values, for example "U1*I1*0.001" or "MAX(T1,T2)-T3".
 *   numbers, names, + - * / ( ), and MIN(a,b,...) MAX(a,b,...) AVG(a,b,...) ABS(a) SQRT(a)
 *   ROUND(a) TRUNC(a) EXP(a) LN(a) SIN(a) COS(a) TAN(a) MOD(a,b) POW(a,b) LIMIT(lowest,a,highest) SEL(switch,a for 0,b for 1)
 */
#ifndef MAIN_CALCULATION_H_
#define MAIN_CALCULATION_H_

#include <stdbool.h>
#include <stddef.h>

/* The value of a name. false: this name does not exist or has no value now. */
typedef bool (*CALC_NAME_t)(const char *NAME, double *OUT, void *ARG);

/* NULL: OUT has the result. Else the reason: a mistake in the formula, or a value that is missing. */
const char *CALCULATE(const char *FORMULA, CALC_NAME_t GET, void *ARG, double *OUT);

#endif /* MAIN_CALCULATION_H_ */
