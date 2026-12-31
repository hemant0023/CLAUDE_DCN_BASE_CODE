/*
 * SETTINGS_TABLE.h
 *
 * The engine for all settings. SETTINGS_TOPICS.c has one table for each topic, and one line in a table describes
 * one setting: name, type, limits, choices, unit, default. Load, save, check, defaults, the API answer and the
 * schema for the web page all come from this line.
 *
 * In NVS each value is stored with its name. So a new version of the program can add, remove or move settings:
 * saved values stay, new ones get their default, and damaged data gives the defaults and a warning.
 *
 * CHANGE 2026-12-29: values that are fixed in the code, with FIXED in their line.
 * REASON: Czarai: these settings have no page. To change one, change its DEFAULT and build again. Without FIXED it is
 * a normal setting again.
 *
 * Locks: readers take a short lock for the copy only. Changes run one after the other. No lock is held for readers
 * while NVS is written.
 */
#ifndef MAIN_SETTINGS_TABLE_H_
#define MAIN_SETTINGS_TABLE_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <esp_err.h>
#include "cJSON.h"
#include "JSON_HELPER.h"
#include "SETTINGS_TOPICS.h"

typedef enum {
    FIELD_BOOL,
    FIELD_U8,
    FIELD_I8,
    FIELD_U16,
    FIELD_U32,
    FIELD_CHOICE, // uint8_t, the place in CHOICES. Add new choices only at the end
    FIELD_TEXT,   // char[SIZE]. With CHOICES only these texts are allowed
} FIELD_TYPE_t;

typedef struct {
    const char *NAME; // also the JSON name
    FIELD_TYPE_t TYPE;
    uint16_t OFFSET;          // place in the struct of the topic
    uint16_t SIZE;            // of one value, in bytes
    uint8_t REPEAT;           // number of values, more than 1 is a JSON list
    int64_t MIN, MAX;         // numbers: limits. Text: MIN is the shortest length when it is not empty
    int64_t DEFAULT;          // for a list: of every value
    const char *DEFAULT_TEXT; // NULL: empty
    JSON_RULE_t RULE;         // allowed characters of a text
    const char *const *CHOICES;
    uint8_t CHOICE_COUNT;
    uint8_t DECIMALS; // of a number. 2: the struct, MIN, MAX and DEFAULT have 250 for 2.50. JSON has 2.5
    const char *UNIT; // NULL: none
    bool SECRET;      // never sent back, only <NAME>_SET
    bool RESTART;     // works after a restart of the device
    bool KEEP;        // set once: stays when the topic goes back to its defaults, or is restored from a backup
    bool FIXED;       // the value is only in the code: DEFAULT is used, and no page, file or address shows or changes it
} FIELD_t;

typedef struct {
    const char *NAME; // "MQTT"
    const char *KEY;  // in NVS, at most 15 characters
    uint16_t VERSION; // one higher when the meaning of a saved value changes
    uint16_t SIZE;    // of the struct
    const FIELD_t *FIELDS;
    uint8_t COUNT;
    void (*DEFAULTS)(void *S);                     // defaults that are different for each device. May be NULL
    bool (*CHECK)(const void *S, JSON_WHY_t *WHY); // rules for several fields together. May be NULL
    bool FIXED;                                    // all fields are FIXED
} SETTINGS_TOPIC_t;

typedef struct {
    bool CHANGED;     // false: the values were the same, nothing written
    bool RESTART;     // a changed value needs a restart of the device
    char FIELDS[160]; // names of the changed fields, for the activity log
} SETTINGS_RESULT_t;

esp_err_t SETTINGS_INIT(void); // after NVS and DEVICE_IDENTITY_INIT
const SETTINGS_TOPIC_t *SETTINGS_TOPIC(SETTINGS_ID_t ID);

void SETTINGS_GET(SETTINGS_ID_t ID, void *OUT); // copy of the values in use. OUT is the struct of the topic
void SETTINGS_DEFAULTS(SETTINGS_ID_t ID, void *OUT);
bool SETTINGS_SAVED(SETTINGS_ID_t ID); // false: nothing stored, the defaults are in use

/* Checks all fields of IN, saves, then uses the new values and sends the event SETTINGS_CHANGED with the ID.
 * Fields that are not in IN keep their value. Unknown fields are refused.
 * ESP_ERR_INVALID_ARG: WHY has the reason, nothing is changed. Another error: not saved, nothing is changed. */
esp_err_t SETTINGS_CHANGE(SETTINGS_ID_t ID, const cJSON *IN, SETTINGS_RESULT_t *RESULT, JSON_WHY_t *WHY);
esp_err_t SETTINGS_RESET(SETTINGS_ID_t ID, SETTINGS_RESULT_t *RESULT); // back to the defaults
/* Like SETTINGS_CHANGE, but fields that are not in IN get their default. Secrets that are not in IN stay. */
esp_err_t SETTINGS_RESTORE(SETTINGS_ID_t ID, const cJSON *IN, SETTINGS_RESULT_t *RESULT, JSON_WHY_t *WHY);

/* The caller deletes the object. NULL: no memory. */
cJSON *SETTINGS_JSON(SETTINGS_ID_t ID, const void *S); // secrets only as <NAME>_SET
cJSON *SETTINGS_SCHEMA(SETTINGS_ID_t ID);
/* The values in use without any trace of secrets. Values that are different for each device (a name with the MAC
 * address) are left out while they have their default, so the backup also fits another device. */
cJSON *SETTINGS_BACKUP_JSON(SETTINGS_ID_t ID);
bool SETTINGS_FIXED(SETTINGS_ID_t ID, int FIELD); // only in the code. FIELD: the place in FIELDS

#endif /* MAIN_SETTINGS_TABLE_H_ */
