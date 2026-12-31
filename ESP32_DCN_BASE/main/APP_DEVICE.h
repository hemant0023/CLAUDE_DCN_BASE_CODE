/*
 * APP_DEVICE.h
 *
 * The connected devices (slaves). Each one has a name, a template, a port and a slave address, and may change the
 * names, scales and limits of its values, and have alarms with outputs (SLAVE_ALARM.h). Many devices can be on one RS485 line.
 *   GET, POST        /api/v1/devices            list, new device
 *   GET, PUT, DELETE /api/v1/devices/<number>
 *   GET              /api/v1/devices/live       present values, ?DEVICE=<number> for one device
 *   GET              /api/v1/live-data          the same in the form of the first DCN program, see OLD_FORM_JSON
 *   POST             /api/v1/devices/command    a job, {"DEVICE":1,"POINT":"SV","VALUE":25} or
 * {"DEVICE":1,"COMMAND":"RUN"}
 *   POST             /api/v1/devices/alarm      acknowledges the alarm of one slave or of all, see SLAVE_ALARM.h
 *
 * This file holds only the list of ready templates and devices. DEVICE_SCAN.c reads the values. What a template
 * cannot describe is in one file for each category.
 */
#ifndef MAIN_APP_DEVICE_H_
#define MAIN_APP_DEVICE_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <esp_err.h>
#include "DCN_API.h"
#include "DEVICE_TEMPLATE.h"
#include "MODBUS_CONFIGURATION.h"
#include "SLAVE_ALARM.h"

/* Texts of the ready templates, one list for each category file. The last text is NULL. */
extern const char *const ENERGY_METER_TEMPLATES[];
extern const char *const SENSOR_TEMPLATES[];
extern const char *const PID_CONTROLLER_TEMPLATES[];
extern const char *const WATER_TEMPLATES[];
extern const char *const IO_TEMPLATES[];
/* Makes a text from JSON that is written without quotes around it. In the second form macros are used first, so it
 * cannot have true or false, which are macros too. */
#define TEMPLATE_TEXT(...) #__VA_ARGS__
#define TEMPLATE_TEXT_WITH_MACROS(...) TEMPLATE_TEXT(__VA_ARGS__)

typedef enum { VALUE_NONE, VALUE_GOOD, VALUE_OLD, VALUE_ERROR } VALUE_STATE_t;
typedef struct {
    double VALUE;
    uint32_t AT_S; // seconds since the start of the device
    uint8_t STATE; // VALUE_STATE_t
} VALUE_t;

typedef enum { DEVICE_OFF, DEVICE_WAITING, DEVICE_GOOD, DEVICE_TROUBLE, DEVICE_LOST } DEVICE_STATE_t;

/* A copy for one reading. The list may change while the task waits for the slave. */
typedef struct {
    int NUMBER;
    uint32_t GENERATION;
    MODBUS_SLAVE_t SLAVE;
    uint8_t MAX_REGISTERS, READ_GAPS;
    uint8_t POINT_COUNT; // of POINTS and VALUES
    uint8_t COUNT;       // of ORDER
    uint8_t ORDER[TEMPLATE_POINTS_MAX]; // places in POINTS, sorted by function and address
    POINT_t POINTS[TEMPLATE_POINTS_MAX];
    VALUE_t VALUES[TEMPLATE_POINTS_MAX];
    bool LOST;       // did not answer the last times: one try only
    bool ANSWERED;   // the slave gave at least one answer
    const char *WHY; // the last error, NULL: none
} SCAN_JOB_t;

/* A copy of one device for the log. */
typedef struct {
    int NUMBER;
    char NAME[LABEL_LEN + 1];
    uint8_t STATE; // DEVICE_STATE_t
    const char *STATE_NAME;
    char ALARM_TEXT[80]; // see SLAVE_ALARMS_TEXT
    uint8_t COUNT;
    POINT_t POINTS[TEMPLATE_POINTS_MAX];
    VALUE_t VALUES[TEMPLATE_POINTS_MAX];
} DEVICE_COPY_t;

esp_err_t DEVICES_START(void);
void DEVICES_HTTP_REGISTER(void);
/* All devices with their values, {"EVENT":"DEVICES","ITEMS":[...]}. NULL: busy or no memory. The caller frees it. */
char *DEVICES_LIVE_TEXT(void);
/* ["ENERGY_METER","SENSOR"]: the kinds of devices that are set up. */
cJSON *DEVICES_OPERATIONS_JSON(void);

/* The setting OPERATION has changed: only its devices are read. */
void DEVICES_OPERATION_USE(void);
void DEVICES_COMM_USE(void); // the settings SLAVE_COMM have changed

/* Its folder on the SD card, D01_<name>. The number keeps two slaves with one name apart. */
#define DEVICE_FOLDER_LEN 23
void DEVICE_FOLDER(int NUMBER, const char *NAME, char OUT[DEVICE_FOLDER_LEN + 1]);

/* For DEVICE_SCAN.c. The device that waits longest. false: nothing to do now, WAIT_MS has the time. */
bool DEVICES_NEXT(SCAN_JOB_t *J, uint32_t *WAIT_MS);
void DEVICES_RESULT(const SCAN_JOB_t *J);
void DEVICES_ALARMS_WORK(void); // the alarm outputs, often

/* Writes one value like the web page does. Waits for the slave. */
bool DEVICE_VALUE_WRITE(int NUMBER, const char *POINT, double VALUE, JSON_WHY_t *WHY);

/* For DATA_LOG.c. false: this number is free. */
bool DEVICES_COPY(int NUMBER, DEVICE_COPY_t *OUT);

/* For the logic programs. A device with the port LOGIC is a program that runs, its template has the part LOGIC. */
typedef struct {
    int NUMBER;
    int SLOT;
    uint32_t GENERATION; // another one after each change of the device or its template
    bool RUNS;
    char TEMPLATE[TEMPLATE_ID_LEN + 1];
    char NAME[LABEL_LEN + 1];
} DEVICE_LOGIC_t;
bool DEVICE_LOGIC_GET(int NUMBER, DEVICE_LOGIC_t *OUT); // false: no such device, or of a type that does not work now
bool DEVICE_LOGIC_THERE(int NUMBER);                    // also when its type does not work now
bool DEVICE_VALUE_GET(int NUMBER, const char *POINT, double *OUT); // false: it has no value now
void DEVICE_READ_SOON(int NUMBER);                                 // as if it was new

/* For PID_CONTROLLER.c. false: the list is busy. THERE false: this number is free. */
typedef struct {
    bool THERE;
    bool GOOD; // it answers now
    uint8_t CATEGORY;
    char TEMPLATE[TEMPLATE_ID_LEN + 1];
    MODBUS_SLAVE_t SLAVE;
} DEVICE_PID_t;
bool DEVICE_PID_GET(int NUMBER, DEVICE_PID_t *OUT);
bool DEVICE_PID_THERE(int NUMBER); // the number has a PID controller
uint16_t DEVICES_ALARM_PINS(void);                                 // bit 0: C1 is the output of an alarm

bool DEVICE_NAME_GET(int NUMBER, char OUT[LABEL_LEN + 1]); // false: free, or of a type that does not work now

/* For SETUP_MENU.c */
int DEVICES_OF_TYPE(const char *TYPE);
void DEVICES_TYPE_CHANGED(const char *TYPE); // it may work with other types now, or not any more

/* For DEVICE_TEMPLATE.c */
int DEVICES_WITH(const char *TEMPLATE_ID);
bool DEVICES_TEMPLATE_FITS(const TEMPLATE_t *T, JSON_WHY_t *WHY);
void DEVICES_TEMPLATE_CHANGED(const char *TEMPLATE_ID);

/* For ALARMS.c. true: at least one device does not answer, or one value is outside its limits. */
bool DEVICES_LOST(char *TEXT, size_t SIZE);
bool DEVICES_OUTSIDE(char *TEXT, size_t SIZE);

/* DEVICE_SCAN.c */
esp_err_t DEVICE_SCAN_START(void);
bool POINT_WRITE(const MODBUS_SLAVE_t *S, const POINT_t *P, bool MULTIPLE, double VALUE, JSON_WHY_t *WHY);
bool COMMAND_SEND(const MODBUS_SLAVE_t *S, const COMMAND_t *C, JSON_WHY_t *WHY);

/* DEVICE_STORE.c: texts in the flash partitions "devices" and "templates". A key has at most 15 characters. */
esp_err_t DEVICE_STORE_START(void);
char *DEVICE_TEXT_LOAD(const char *SPACE, const char *KEY); // the caller frees it. NULL: not there
esp_err_t DEVICE_TEXT_SAVE(const char *SPACE, const char *KEY, const char *TEXT);
esp_err_t DEVICE_DATA_SAVE(const char *SPACE, const char *KEY, const void *DATA, size_t SIZE);
bool DEVICE_DATA_LOAD(const char *SPACE, const char *KEY, void *DATA, size_t SIZE);
esp_err_t DEVICE_TEXT_DELETE(const char *SPACE, const char *KEY);
void DEVICE_TEXT_EACH(const char *SPACE, void (*FN)(const char *KEY, void *ARG), void *ARG);
const char *DEVICE_TEXT_WHY(esp_err_t e);
bool DEVICE_STORE_ROOM(size_t *USED, size_t *ALL); // of the templates, in bytes
esp_err_t DEVICE_STORE_ERASE(void); // for the factory reset, before DEVICE_STORE_START

#endif /* MAIN_APP_DEVICE_H_ */
