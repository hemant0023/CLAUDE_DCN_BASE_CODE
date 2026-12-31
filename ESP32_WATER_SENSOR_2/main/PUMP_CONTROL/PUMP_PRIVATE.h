#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <time.h>
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/queue.h"
#include "PUMP_BOARD.h"
#include "PUMP_CONTROL.h"
#include "TCA9555_GPIO_EXT.h"
#include "SD_CARD.h"
#include "PUMP_CONFIG.h"
#define PUMP_POLL_MS 100
#define PUMP_DEBOUNCE_SAMPLES 3
#define PUMP_MIN_OFF_MS 60000
#define PUMP_START_GAP_MS 10000
#define PUMP_REMOTE_LEASE_MS 300000u
#define PUMP_ENERGY_MAX_AGE_MS 10000u
#define JSN_MAX_SAMPLES 15
typedef enum {
    PUMP_FLOAT_ONLY,
    PUMP_ULTRASONIC_ONLY,
    PUMP_COMBINED
} PUMP_SOURCE_t;
typedef struct {
    float LEVEL_FEET[4];            // S1, S2, S3, S4 positions
    float MOTOR_OFF_FEET[3];        // M1, M2, M3 continuous OFF thresholds
    float HIGH_FEET, CRITICAL_FEET, MAX_FEET, MISMATCH_FEET;
    bool ULTRASONIC_VALID;          // Last filtered batch passed validation
    float ULTRASONIC_FEET;          // Last valid water depth in feet
    uint64_t ULTRASONIC_MS;         // Monotonic time of last valid batch
    uint32_t ULTRASONIC_TIMEOUT_MS; // Stale level cutoff
    unsigned SAMPLE_COUNT;         // Number of attempts per batch
    unsigned MIN_VALID_SAMPLES;    // Required number of retained samples
    float ULTRASONIC_DISTANCE_CM;   // Last filtered distance from probe
    float SENSOR_HEIGHT_FEET;       // Probe face above zero-water datum
    float MIN_DISTANCE_CM, MAX_DISTANCE_CM; // Usable echo distance range
    float OUTLIER_CM;               // Max deviation from sample median
    float SOUND_SPEED_MPS;          // Approximate speed of sound in air
    uint32_t SAMPLE_INTERVAL_MS, ECHO_TIMEOUT_MS;
    int TRIG_GPIO, ECHO_GPIO;        // Assigned by JSN_SR04T_Start()
} ULTRASONIC_CONFIG_t;
typedef struct {
    bool SENSOR[4];  // S1-S4
    bool SWITCH[3];  // Manual motor switches
    bool MOTOR[3];   // Relay commands (not motor feedback)
    bool MANUAL, OFF, PHYSICAL_MANUAL, PHYSICAL_AUTO, SELECTOR_ERROR, REMOTE;
    bool FLOAT_READY;
    bool INPUT_READY, OUTPUT_KNOWN;
    bool IO_ERROR, SENSOR_ERROR, LEVEL_MISMATCH, INTERLOCK_ERROR;
    bool LEVEL_VALID, LEVEL_TOO_LOW, LEVEL_TOO_HIGH, CRITICAL_LEVEL;
    PUMP_SOURCE_t SOURCE;
    float LEVEL_FEET, DISTANCE_CM;
    uint64_t LAST_VALID_MS;
} PUMP_STATUS_t;

typedef struct {
    bool configured, valid;
    char id[24];
    float voltage_v, current_a, power_kw, pf;
    double energy_kwh;
    uint64_t sample_ms;
} PUMP_ENERGY_t;

typedef struct {
    PUMP_STATUS_t status;
    PUMP_ENERGY_t meter;
    time_t timestamp, start_time;
    uint64_t monotonic_ms, duration_ms;
    char user[16], reason[32], message[112];
    unsigned motor;                  // 0=system, 1..3=individual pump
    char day[9];                     // YYYYMMDD or UNDATED
    uint64_t day_delta[3];
    bool daily_checkpoint;
    uint32_t flush_id;
} PUMP_EVENT_t;
typedef struct {
    bool active[3];
    uint64_t start_ms[3], last_ms, pending[3], last_checkpoint;
    time_t start_time[3], last_wall;
    char day[9];
} PUMP_RUNTIME_t;

#define PUMP_LOG_FILE MOUNT_POINT "/PUMP_ACTIVITY_V3.csv"
#define PUMP_LOG_OLD MOUNT_POINT "/PUMP_ACTIVITY_V3_OLD.csv"
#define PUMP_RUN_FILE MOUNT_POINT "/PUMP_RUN_V3.csv"
#define PUMP_RUN_OLD MOUNT_POINT "/PUMP_RUN_V3_OLD.csv"
#define PUMP_ERROR_FILE MOUNT_POINT "/PUMP_ERROR.csv"
#define PUMP_ERROR_OLD MOUNT_POINT "/PUMP_ERROR_OLD.csv"
#define PUMP_LOG_LIMIT (2 * 1024 * 1024)
#define PUMP_DAILY_CHECKPOINT_MS 60000u
extern const PUMP_CONFIG_t PUMP_CONFIG;
extern ULTRASONIC_CONFIG_t ULTRASONIC;
extern PUMP_STATUS_t PUMP_STATUS;
extern PUMP_ENERGY_t PUMP_ENERGY;
extern SemaphoreHandle_t PUMP_LOCK;
extern bool PUMP_STARTED;
extern bool JSN_STARTED;
extern uint32_t PUMP_LOG_ERRORS;
extern bool PUMP_LED[3], PUMP_LED_KNOWN[3];
uint64_t PUMP_Now(void);
const char *PUMP_SourceText(PUMP_SOURCE_t source);
const char *PUMP_ModeText(const PUMP_STATUS_t *p);
bool PUMP_Alarm(const PUMP_STATUS_t *p);
const char *PUMP_ErrorText(const PUMP_STATUS_t *p);
bool PUMP_BOARD_Error(const char *function, const char *message);
uint32_t PUMP_BOARD_ErrorDrops(void);
void PUMP_BOARD_DrainErrors(void);
void PUMP_LogTask(void *arg);
void PUMP_WaitForStartup(void);
bool PUMP_BOARD_ErrorSDOffline(void);
bool PUMP_LogInit(void);
void PUMP_LogDeinit(void);
void PUMP_CsvText(char *dst, size_t cap, const char *src);
bool PUMP_Event(const PUMP_STATUS_t *p, const char *type, const char *user, const char *message, unsigned motor, time_t start, uint64_t duration);
void PUMP_RuntimeTick(PUMP_RUNTIME_t *r, const PUMP_STATUS_t *p, const char actor[3][16], bool first);
void PUMP_LogChanges(const PUMP_STATUS_t *p, const PUMP_STATUS_t *old);
void PUMP_Day(time_t t, char out[9]);
bool PUMP_DailyPath(const char *day, char *path, size_t cap);
bool PUMP_ULTRASONIC_Validate(void);
void PUMP_ULTRASONIC_Defaults(void);
#define PUMP_FAIL(message) PUMP_BOARD_Error(__func__, (message))
#define PUMP_RETURN_ERROR(code, message) do { PUMP_FAIL(message); return (code); } while (0)
#define PUMP_HTTP_ERROR(req, code, message) (PUMP_FAIL(message), httpd_resp_send_err((req), (code), (message)))

esp_err_t PUMP_LOG_HANDLER(httpd_req_t *req);
