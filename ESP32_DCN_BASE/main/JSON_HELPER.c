/*
 * JSON_HELPER.c - see JSON_HELPER.h
 */
#include "JSON_HELPER.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

bool JSON_NUMBER(const cJSON *O, const char *KEY, double *OUT){
    const cJSON *V = cJSON_GetObjectItem(O, KEY);
    double D;
    if (cJSON_IsNumber(V)) D = V->valuedouble;
    else if (cJSON_IsString(V)){
        char *END;
        D = strtod(V->valuestring, &END);
        if (END == V->valuestring) return false;
        while (*END == ' ') END++;
        if (*END) return false;
    }
    else return false;
    if (!isfinite(D)) return false;
    *OUT = D;
    return true;
}

int JSON_INT(const cJSON *O, const char *KEY, int DEF){
    const cJSON *V = cJSON_GetObjectItem(O, KEY);
    if (cJSON_IsNumber(V)) return V->valueint;
    if (cJSON_IsString(V)){
        char *END;
        long L = strtol(V->valuestring, &END, 10);
        if (END != V->valuestring) return (int)L;
    }
    return DEF;
}

bool JSON_TEXT(const cJSON *O, const char *KEY, char *OUT, size_t SIZE){
    const cJSON *V = cJSON_GetObjectItem(O, KEY);
    char NUMBER[32];
    const char *T = NULL;
    if (cJSON_IsString(V)) T = V->valuestring;
    else if (cJSON_IsNumber(V)){
        if (V->valuedouble == (double)(long)V->valuedouble) snprintf(NUMBER, sizeof(NUMBER), "%ld", (long)V->valuedouble);
        else snprintf(NUMBER, sizeof(NUMBER), "%.2f", V->valuedouble);
        T = NUMBER;
    }
    if (!T || strlen(T) >= SIZE) return false;
    strlcpy(OUT, T, SIZE);
    return true;
}

#define REFUSE(...) do { snprintf(WHY->TEXT, sizeof(WHY->TEXT), __VA_ARGS__); return false; } while (0)

/* Not there, null or "". Then *RESULT is the answer of the check. */
static bool FIELD_EMPTY(const cJSON *V, const char *KEY, bool NEEDED, bool *RESULT, JSON_WHY_t *WHY){
    if (V && !cJSON_IsNull(V) && !(cJSON_IsString(V) && !V->valuestring[0])) return false;
    if (NEEDED) snprintf(WHY->TEXT, sizeof(WHY->TEXT), "%s IS MISSING", KEY);
    *RESULT = !NEEDED;
    return true;
}

bool JSON_FIELD_INT(const cJSON *O, const char *KEY, int MIN, int MAX, bool NEEDED, int *OUT, JSON_WHY_t *WHY){
    bool R; double D;
    if (FIELD_EMPTY(cJSON_GetObjectItem(O, KEY), KEY, NEEDED, &R, WHY)) return R;
    if (!JSON_NUMBER(O, KEY, &D) || D != floor(D) || D < MIN || D > MAX) REFUSE("%s MUST BE A WHOLE NUMBER FROM %d TO %d", KEY, MIN, MAX);
    *OUT = (int)D;
    return true;
}

bool JSON_FIELD_U32(const cJSON *O, const char *KEY, uint32_t MIN, uint32_t MAX, bool NEEDED, uint32_t *OUT, JSON_WHY_t *WHY){
    bool R; double D;
    if (FIELD_EMPTY(cJSON_GetObjectItem(O, KEY), KEY, NEEDED, &R, WHY)) return R;
    if (!JSON_NUMBER(O, KEY, &D) || D != floor(D) || D < MIN || D > MAX) REFUSE("%s MUST BE A WHOLE NUMBER FROM %lu TO %lu", KEY, (unsigned long)MIN, (unsigned long)MAX);
    *OUT = (uint32_t)D;
    return true;
}

bool JSON_FIELD_BOOL(const cJSON *O, const char *KEY, bool *OUT, JSON_WHY_t *WHY){
    const cJSON *V = cJSON_GetObjectItem(O, KEY);
    if (!V || cJSON_IsNull(V)) return true;
    if (!cJSON_IsBool(V)) REFUSE("%s MUST BE TRUE OR FALSE", KEY);
    *OUT = cJSON_IsTrue(V);
    return true;
}

bool JSON_FIELD_CHOICE(const cJSON *O, const char *KEY, const char *const *LIST, int COUNT, int *OUT, JSON_WHY_t *WHY){
    const cJSON *V = cJSON_GetObjectItem(O, KEY);
    bool R;
    if (FIELD_EMPTY(V, KEY, false, &R, WHY)) return R;
    if (cJSON_IsString(V)) for (int i = 0; i < COUNT; i++) if (strcasecmp(V->valuestring, LIST[i]) == 0){ *OUT = i; return true; }
    size_t N = snprintf(WHY->TEXT, sizeof(WHY->TEXT), "%s MUST BE", KEY);
    for (int i = 0; i < COUNT && N < sizeof(WHY->TEXT); i++) N += snprintf(WHY->TEXT + N, sizeof(WHY->TEXT) - N, "%s%s", i ? " OR " : " ", LIST[i]);
    return false;
}

bool DATE_OK(int YEAR, int MONTH, int DAY){
    static const uint8_t DAYS[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    return YEAR >= 2024 && YEAR <= 2099 && MONTH >= 1 && MONTH <= 12 && DAY >= 1 && DAY <= DAYS[MONTH - 1] + (MONTH == 2 && YEAR % 4 == 0);
}

/* Only letters, digits and the characters of EXTRA. */
static bool ONLY(const char *T, const char *EXTRA){
    for (; *T; T++) if ((unsigned char)*T > 126 || (!isalnum((unsigned char)*T) && !strchr(EXTRA, *T))) return false;
    return true;
}

static bool IS_IP(const char *T){
    unsigned A, B, C, D; char X;
    return ONLY(T, ".") && strlen(T) < 16 && sscanf(T, "%u.%u.%u.%u%c", &A, &B, &C, &D, &X) == 4 && A < 256 && B < 256 && C < 256 && D < 256;
}

static bool IS_EMAIL(const char *T){
    const char *AT = strchr(T, '@'), *DOT = strrchr(T, '.');
    return ONLY(T, "@._+-") && AT && AT != T && !strchr(AT + 1, '@') && DOT > AT + 1 && DOT[1] && DOT[2];
}

bool JSON_RULE_OK(const char *KEY, const char *T, JSON_RULE_t RULE, JSON_WHY_t *WHY){
    if (!T[0]) return true;
    for (const char *P = T; *P; P++) if ((unsigned char)*P < 32 || *P == 127) REFUSE("%s MAY ONLY HAVE PRINTABLE CHARACTERS", KEY);
    switch (RULE){
        case RULE_ANY:       return true;
        case RULE_NAME:      if (ONLY(T, " ._-()/&+#%")) return true; REFUSE("%s MAY ONLY HAVE ENGLISH LETTERS, DIGITS, SPACE AND . _ - ( ) / & + # %%", KEY);
        case RULE_CODE:      if (ONLY(T, "_-")) return true; REFUSE("%s MAY ONLY HAVE LETTERS, DIGITS, _ AND -", KEY);
        case RULE_DIGITS:    if (T[strspn(T, "0123456789")] == '\0') return true; REFUSE("%s MAY ONLY HAVE DIGITS", KEY);
        case RULE_HOST:      if (ONLY(T, ".-_:")) return true; REFUSE("%s MAY ONLY HAVE LETTERS, DIGITS AND . - _ :", KEY);
        case RULE_HEX:
            if (T[strspn(T, "0123456789abcdefABCDEF")] == '\0') {
                return true;
            }
            REFUSE("%s MAY ONLY HAVE 0 TO 9 AND A TO F", KEY);
        case RULE_COLOUR:
            if (T[0] == '#' && strlen(T) == 7 && strspn(T + 1, "0123456789abcdefABCDEF") == 6) {
                return true;
            }
            REFUSE("%s MUST BE A COLOUR LIKE #1F2937", KEY);
        case RULE_NO_QUOTES: if (!strpbrk(T, "\"\\")) return true; REFUSE("%s MAY ONLY HAVE CHARACTERS OTHER THAN QUOTES AND BACKSLASH", KEY);
        case RULE_IP:        if (IS_IP(T)) return true; REFUSE("%s MUST BE AN ADDRESS LIKE 192.168.1.10", KEY);
        case RULE_EMAIL:     if (IS_EMAIL(T)) return true; REFUSE("%s MUST BE AN EMAIL ADDRESS LIKE name@company.com", KEY);
        case RULE_PHONE: {
            int N = 0;
            for (const char *P = T; *P; P++) if (isdigit((unsigned char)*P)) N++;
            if (T[strspn(T, "0123456789 +-")] == '\0' && N >= 6 && N <= 15) return true;
            REFUSE("%s MUST BE A PHONE NUMBER OF 6 TO 15 DIGITS, SPACE + AND - ARE ALLOWED", KEY);
        }
    }
    return true;
}

const char *JSON_RULE_NAME(JSON_RULE_t RULE) {
    switch (RULE) {
    case RULE_ANY:
        return "ANY";
    case RULE_NAME:
        return "ENGLISH LETTERS, DIGITS, SPACE AND . _ - ( ) / & + # %";
    case RULE_CODE:
        return "LETTERS, DIGITS, _ AND -";
    case RULE_DIGITS:
        return "DIGITS";
    case RULE_PHONE:
        return "PHONE NUMBER";
    case RULE_EMAIL:
        return "EMAIL ADDRESS";
    case RULE_HOST:
        return "LETTERS, DIGITS AND . - _ :";
    case RULE_IP:
        return "IP ADDRESS";
    case RULE_HEX:
        return "0 TO 9 AND A TO F";
    case RULE_COLOUR:
        return "#RRGGBB";
    case RULE_NO_QUOTES:
        return "ANY EXCEPT QUOTES AND BACKSLASH";
    }
    return "ANY";
}

bool JSON_FIELD_RULE(const cJSON *O, const char *KEY, char *OUT, size_t SIZE, bool NEEDED, JSON_RULE_t RULE, JSON_WHY_t *WHY){
    const cJSON *V = cJSON_GetObjectItem(O, KEY);
    if (!V || cJSON_IsNull(V)){
        if (NEEDED) REFUSE("%s IS MISSING", KEY);
        return true;
    }
    if (!cJSON_IsString(V) && !cJSON_IsNumber(V)) REFUSE("%s MUST BE TEXT", KEY);
    if (NEEDED && cJSON_IsString(V) && !V->valuestring[0]) REFUSE("%s IS EMPTY", KEY);
    if (cJSON_IsString(V) && !JSON_RULE_OK(KEY, V->valuestring, RULE, WHY)) return false;
    if (!JSON_TEXT(O, KEY, OUT, SIZE)) REFUSE("%s IS TOO LONG, AT MOST %d CHARACTERS", KEY, (int)SIZE - 1);
    return true;
}

bool JSON_FIELD_TEXT(const cJSON *O, const char *KEY, char *OUT, size_t SIZE, bool NEEDED, JSON_WHY_t *WHY){
    return JSON_FIELD_RULE(O, KEY, OUT, SIZE, NEEDED, RULE_ANY, WHY);
}

cJSON *JSON_OBJ_N(cJSON *O, const char *NAME, int N){
    char KEY[32];
    snprintf(KEY, sizeof(KEY), "%s_%d", NAME, N);
    return cJSON_AddObjectToObject(O, KEY);
}

const cJSON *JSON_GET_N(const cJSON *O, const char *NAME, int N){
    char KEY[32];
    snprintf(KEY, sizeof(KEY), "%s_%d", NAME, N);
    return cJSON_GetObjectItem(O, KEY);
}
