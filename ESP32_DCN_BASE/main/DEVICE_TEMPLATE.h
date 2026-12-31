/*
 * DEVICE_TEMPLATE.h
 *
 * A template describes one model of a Modbus device as data: its values with register, number type, scale and unit,
 * and its commands. A new model needs a template and no new program. Address /api/v1/templates.
 *
 * Ready templates are in the program (the file of the category, for example ENERGY_METER.c) and cannot be changed,
 * only copied under another ID. Own templates are in the flash partition "templates", one JSON text each.
 * A template with the part LOGIC is a program like in a PLC, see LOGIC.h.
 */
#ifndef MAIN_DEVICE_TEMPLATE_H_
#define MAIN_DEVICE_TEMPLATE_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <esp_err.h>
#include "cJSON.h"
#include "JSON_HELPER.h"

#define TEMPLATE_ID_LEN 15
#define POINT_NAME_LEN 15
#define LABEL_LEN 31
#define UNIT_LEN 9
#define TEMPLATE_POINTS_MAX 64
#define TEMPLATE_COMMANDS_MAX 8
#define FORMULA_LEN 63
#define NOTE_LEN 127
#define CATEGORY_ENERGY 0 // place in the list of categories
#define SLIDES_MAX 10
#define SLIDE_LEN 23
typedef char SLIDE_t[SLIDE_LEN + 1]; // heading of a slide of the template

typedef enum {
    POINT_BOOL,
    POINT_U16,
    POINT_I16,
    POINT_U32,
    POINT_I32,
    POINT_F32,
    POINT_U64,
    POINT_I64,
    POINT_F64,
    POINT_TYPES,
} POINT_TYPE_t;

/* A B C D: the first register has the high part, the high byte first. This is the order of the Modbus standard. */
typedef enum { ORDER_ABCD, ORDER_CDAB, ORDER_BADC, ORDER_DCBA, ORDER_COUNT } WORD_ORDER_t;
extern const char *const WORD_ORDERS[ORDER_COUNT];

typedef struct {
    char NAME[POINT_NAME_LEN + 1]; // the same in all devices with this template
    char LABEL[LABEL_LEN + 1];     // for people. Empty: NAME is shown
    char UNIT[UNIT_LEN + 1];
    char FORMULA[FORMULA_LEN + 1]; // calculated from other values of this device, see CALCULATION.h
    uint8_t FUNCTION; // 1 to 4. 0: calculated
    uint8_t TYPE;     // POINT_TYPE_t
    uint8_t ORDER;    // WORD_ORDER_t
    int8_t BIT;       // 0 to 15: only this bit of the register. -1: the whole value
    uint8_t DECIMALS;
    uint8_t SLIDE; // 1 to SLIDES_MAX. 0: on no slide
    bool WRITE;
    bool DOT; // SCALE and DECIMALS follow the value DP of this device, the decimal places that the slave shows
    uint16_t ADDRESS;     // in the request, starts with 0
    double SCALE, OFFSET; // value = register * SCALE + OFFSET
    double MIN, MAX;      // for writing
    double RAW_MIN, RAW_MAX; // limits of the register: outside there is no value, for example with a broken wire
    /* From here on only a device fills in the values. */
    bool USED; // false: not read
    bool HAS_LOW, HAS_HIGH;
    double LOW, HIGH; // alarm limits
} POINT_t;

typedef struct {
    char NAME[POINT_NAME_LEN + 1];
    char LABEL[LABEL_LEN + 1];
    uint8_t FUNCTION; // 5, 6 or 16
    uint16_t ADDRESS;
    uint16_t VALUE;
} COMMAND_t;

typedef struct {
    char ID[TEMPLATE_ID_LEN + 1];
    char NAME[LABEL_LEN + 1];
    char MAKER[LABEL_LEN + 1];
    char NOTE[NOTE_LEN + 1]; // what one must know to connect it
    SLIDE_t SLIDES[SLIDES_MAX];
    uint8_t SLIDE_COUNT;
    uint8_t CATEGORY;
    uint8_t MAX_REGISTERS; // in one read
    uint8_t READ_GAPS;     // so many registers without a value may be read with the others
    bool WRITE_MULTIPLE;   // function 16 also for one register
    bool LOGIC;            // a logic program, see LOGIC.h. POINTS come from its tags
    uint8_t POINT_COUNT;
    uint8_t COMMAND_COUNT;
    COMMAND_t COMMANDS[TEMPLATE_COMMANDS_MAX];
    POINT_t POINTS[TEMPLATE_POINTS_MAX];
} TEMPLATE_t;

esp_err_t TEMPLATES_START(void);
void TEMPLATES_HTTP_REGISTER(void);
/* The caller frees it. NULL: not found or no memory. */
TEMPLATE_t *TEMPLATE_GET(const char *ID);
/* The part LOGIC. The caller deletes it. NULL: it has none, or not found. */
cJSON *TEMPLATE_LOGIC_GET(const char *ID);

/* ENERGY_METER, SENSOR and so on, see CATEGORY of a template. */
const char *CATEGORY_NAME(uint8_t CATEGORY);

uint8_t POINT_REGISTERS(uint8_t TYPE); // 1, 2 or 4
double POINT_DECODE(const POINT_t *P, const uint16_t *REGISTERS);
/* The registers for a value. false: WHY has the reason. */
bool POINT_ENCODE(const POINT_t *P, double VALUE, uint16_t OUT[4], JSON_WHY_t *WHY);
/* Rounded to the decimals of the point. */
double POINT_ROUND(const POINT_t *P, double VALUE);

/* Checks of one JSON object against the names it may have. */
bool JSON_ONLY(const cJSON *O, const char *const *NAMES, size_t COUNT, JSON_WHY_t *WHY);
/* Adds "(POINTS, LINE 3)" to the reason. Always false. */
bool JSON_WHY_LINE(const char *WHAT, int LINE, JSON_WHY_t *WHY);
/* A number that may be missing. FOUND may be NULL. */
bool JSON_FIELD_DOUBLE(const cJSON *O, const char *KEY, double *OUT, bool *FOUND, JSON_WHY_t *WHY);

#endif /* MAIN_DEVICE_TEMPLATE_H_ */
