/*
 * JSON_HELPER.h
 *
 * Reading and building JSON in one place. Numbers may arrive as number or as text ("5"), so
 * every reader here accepts both. Used by the settings, network and report files.
 *
 *   reading:   JSON_INT, JSON_TEXT, JSON_NUMBER
 *   checking:  JSON_FIELD_INT, _U32, _TEXT, _RULE, _BOOL, _CHOICE
 *   building:  JSON_NUM, JSON_STR, JSON_OBJ, JSON_OBJ_N   (cJSON_Add... with short names)
 */
#ifndef MAIN_JSON_HELPER_H_
#define MAIN_JSON_HELPER_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "cJSON.h"

/* DEF when the field is missing or not a number. */
int    JSON_INT(const cJSON *O, const char *KEY, int DEF);
/* false when the field is missing, is not a number, or has text behind the number. */
bool   JSON_NUMBER(const cJSON *O, const char *KEY, double *OUT);
/* false when the field is missing, of another type, or longer than OUT. */
bool   JSON_TEXT(const cJSON *O, const char *KEY, char *OUT, size_t SIZE);

/*
 * Checked fields. The reason is written to WHY and false comes back when the value is not
 * usable. A missing field is only an error when NEEDED is true, else OUT keeps its value.
 *
 * Every reason is a sentence of one of these forms. DCN_API.c takes FIELD and ALLOWED for the
 * web page out of it, so other checks must write their reasons the same way:
 *   FIELD MUST BE ...          FIELD MAY ONLY HAVE ...
 *   FIELD IS MISSING / EMPTY   FIELD IS TOO LONG, AT MOST 24 CHARACTERS
 */
typedef struct { char TEXT[160]; } JSON_WHY_t;

/* Which characters a text may have. Control characters are refused in every text. */
typedef enum {
    RULE_ANY,          // every printable character, other languages too
    RULE_NAME,         // English letters, digits, space and . _ - ( ) / & + # %   (goes into CSV files)
    RULE_CODE,         // letters, digits, _ -
    RULE_DIGITS,       // 0-9
    RULE_PHONE,        // digits, space, + -   and 6 to 15 digits
    RULE_EMAIL,        // name@company.com
    RULE_HOST,         // letters, digits, . - _ :
    RULE_IP,           // 192.168.1.10
    RULE_HEX,          // 0-9 A-F
    RULE_COLOUR,       // #RRGGBB
    RULE_NO_QUOTES,    // like RULE_ANY without " and backslash (goes into commands of the GSM module)
} JSON_RULE_t;

bool   JSON_FIELD_INT(const cJSON *O, const char *KEY, int MIN, int MAX, bool NEEDED, int *OUT, JSON_WHY_t *WHY);
bool   JSON_FIELD_U32(const cJSON *O, const char *KEY, uint32_t MIN, uint32_t MAX, bool NEEDED, uint32_t *OUT, JSON_WHY_t *WHY);
bool   JSON_FIELD_TEXT(const cJSON *O, const char *KEY, char *OUT, size_t SIZE, bool NEEDED, JSON_WHY_t *WHY);
bool   JSON_FIELD_RULE(const cJSON *O, const char *KEY, char *OUT, size_t SIZE, bool NEEDED, JSON_RULE_t RULE, JSON_WHY_t *WHY);
bool   JSON_FIELD_BOOL(const cJSON *O, const char *KEY, bool *OUT, JSON_WHY_t *WHY);
/* OUT gets the place of the text in LIST. */
bool   JSON_FIELD_CHOICE(const cJSON *O, const char *KEY, const char *const *LIST, int COUNT, int *OUT, JSON_WHY_t *WHY);
/* The check of JSON_FIELD_RULE for a text that is already there. Empty text is fine. */
bool   JSON_RULE_OK(const char *KEY, const char *TEXT, JSON_RULE_t RULE, JSON_WHY_t *WHY);

/* The allowed characters in words, for the schema of a settings page. */
const char *JSON_RULE_NAME(JSON_RULE_t RULE);

/* A day that exists: 31 February is refused. Years 2024 to 2099. */
bool   DATE_OK(int YEAR, int MONTH, int DAY);

#define JSON_NUM(O, KEY, V)  cJSON_AddNumberToObject((O), (KEY), (V))
#define JSON_STR(O, KEY, V)  cJSON_AddStringToObject((O), (KEY), (V))
#define JSON_OBJ(O, KEY)     cJSON_AddObjectToObject((O), (KEY))
/* Adds the object "NAME_N", for example "DISPLAY_1". */
cJSON *JSON_OBJ_N(cJSON *O, const char *NAME, int N);
/* Reads the object "NAME_N". NULL when missing. */
const cJSON *JSON_GET_N(const cJSON *O, const char *NAME, int N);

#endif /* MAIN_JSON_HELPER_H_ */
