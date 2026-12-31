/*
 * PUMP_CONTROL.c - Smart Tea Garden Dewatering
 *
 * AUTO / OFF / MANUAL pump controller with activity and run reports. Integrated module with public PUMP_CONTROL.h, board adapter and NVS source selection.
 * Existing TCA9555, SD, JWT and HTTPS modules are used.
 *
 * TCA9555: C1- C4 = floats (2/3/4/5 ft), C5 = MANUAL contact, C16 = AUTO contact,
 * C6 - C8 = manual switches, C9 - C11 = motor relays, C15 = alarm.
 * C12, C13, C14 belong to other system modules; never written here.
 * C5/C16: 00=OFF, 01=AUTO (C16 high), 10=MANUAL (C5 high), 11=FAULT.
 * Use break-before-make selector and independent hardwired OFF/safety circuit.
 * Configure direction and INVERT_LOGIC in TCA9555_GPIO_EXT.c.
 * Pump output DEFAULT_LEVEL must be logical 0.
 * All TCA users MUST serialize access to the shared port shadow registers.
 * Use PUMP_SYSTEM_TCALock()/PUMP_SYSTEM_TCAUnlock() around other tasks'
 * TCA read/write calls after successful PUMP_SYSTEM_Start(), including
 * the legacy TCA interrupt task. Do not call these from an ISR.
 *
 * Add this file to CMakeLists.txt SRCS in place of the previous pump file.
 * PUMP_BOARD_Start() calls PUMP_SYSTEM_Start() once after I2C/TCA/SD initialization.
 * Public declarations (copy to main.c if needed):
 * extern esp_err_t PUMP_SYSTEM_Start(bool (*)(void), void (*)(void),
 *                                    bool (*)(void), void (*)(const char [4][21]));
 * extern void PUMP_SYSTEM_LevelUpdate(float feet, bool valid);
 * extern esp_err_t JSN_SR04T_Start(int trig_gpio, int echo_gpio, float sensor_height_feet);
 * extern bool PUMP_ACTIVITY_LOG(const char *type,const char *user,const char *message);
 * extern void PUMP_SYSTEM_EnergyUpdate(const char *id,bool configured,bool valid,
 *                 float voltage_v,float current_a,float power_kw,double energy_kwh,float pf);
 * extern bool PUMP_SYSTEM_TCALock(void);
 * extern void PUMP_SYSTEM_TCAUnlock(void);
 * extern cJSON *PUMP_SYSTEM_StatusJSON(void);
 * extern esp_err_t PUMP_HTTP_Register(httpd_handle_t server);
 * PUMP_SYSTEM_Start() initializes default configuration.
 * Then JSN_SR04T_Start(actual_trig, actual_echo, calibrated_height_ft).
 * Call from the initialization task only; configure pins before use.
 * If using another external level driver instead, use LevelUpdate().
 * JSN must be in triggered TRIG/ECHO mode: do NOT connect a 5 V ECHO
 * directly to ESP32; use a suitable 5 V-to-3.3 V level shifter/divider.
 * Only the probe is waterproof: protect electronics and connectors.
 * Verify free GPIO assignments and mounting geometry before enabling pumps.
 * FLOAT_ONLY: motor 1/2/3 follow S2/S3/S4; ultrasonic is monitor-only.
 * ULTRASONIC_ONLY: continuous depth controls motors and low-level safety.
 * COMBINED: float starts + ultrasonic thresholds and cross-check.
 * 3.5/4.5 ft OFF thresholds require continuous measurement; with four
 * floats, OFF occurs when the corresponding 3/4/5 ft float becomes dry.
 * The existing network/system module independently controls its LEDs.
 * Register PUMP_HTTP_Register(server) after HTTP server creation.
 * Increase httpd_config_t.max_uri_handlers to accommodate the new routes.
 * Audit call sites in existing modules (integrated in this project):
 * PUMP_ACTIVITY_LOG("LOGIN", user_id, "Login successful");
 * PUMP_ACTIVITY_LOG("LOGIN_FAILED", user_id, "Login rejected");
 * PUMP_ACTIVITY_LOG("CONFIG_CHANGE", user_id, "Energy meter configuration saved");
 * PUMP_ACTIVITY_LOG("REMOTE_ACCESS", user_id, "Authenticated application route");
 * PUMP_ACTIVITY_LOG("RESET_REQUEST", user_id, "Restart requested");
 * Add only AFTER validation/commit or authorization as appropriate.
 * Never pass credentials, tokens or raw query strings. The queue is
 * asynchronous, so an immediate restart can lose pending records.
 * Call PUMP_SYSTEM_EnergyUpdate() from the existing validated RS485 poll
 * with its actual numeric readings; missing quantities must be NAN.
 * The logger stores command runtimes, not actual mechanical run feedback.
 * Configure the RTC/timezone before startup for correct calendar reports.
 * Daily checkpoints every 60 seconds and on transitions; an abrupt reset
 * can lose unflushed intervals. SD/queue failures increment LOG_ERRORS.
 * Activity/run logs rotate at 2 MiB with one previous file each.
 * Remote commands require physical MANUAL and explicit compile-time enable.
 * Local maintained ON switches must re-arm by moving OFF then ON after
 * mode change/boot/fault. Motor starts obey restart and stagger timers.
 * A remote ON command has a 5-minute lease; refresh before expiry.
 * Remote OFF or expiry holds OFF until the local switch moves or another
 * authenticated command arrives. Physical OFF always has priority.
 *
 * SAFETY: Keep the independent motor-enable gate OFF before TCA init.
 * Integrated TCA driver preloads OFF output latches before output direction.
 * MANUAL bypasses S1 and other SOFTWARE level checks only.
 * The safety_ok callback MUST include INDEPENDENT dry-run protection
 * (not S1 software) in every mode; never bypass motor protective circuits.
 * Real motors require correctly wired independent overload, phase-loss,
 * dry-run, E-stop and hardware watchdog protection. Never use an ordinary
 * latched GPIO as the watchdog gate. Callbacks must be nonblocking and
 * independent of I2C. NULL callbacks are for disconnected bench testing.
 * The relay commands reported here are not contactor/motor feedback.
 */

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include <sys/stat.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "freertos/queue.h"
#include "esp_timer.h"
#include "esp_system.h"
#include "esp_attr.h"
#include "esp_rom_sys.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_http_server.h"
#include "cJSON.h"
#include "TCA9555_GPIO_EXT.h"
#include "SD_CARD.h"
#include "USERS_AUTH_API.h"
#include "PUMP_CONTROL.h"
#include "nvs.h"



#define PUMP_POLL_MS             100
#define PUMP_DEBOUNCE_SAMPLES    3
#define PUMP_MIN_OFF_MS          60000
#define PUMP_START_GAP_MS        10000


/* Change these constants after safe field commissioning. */
#include "PUMP_BOARD.h"
#define PUMP_REMOTE_LEASE_MS     300000u

/* Factory default AUTO source. PUMP_CFG/SOURCE overrides on boot. */
typedef enum {
    PUMP_FLOAT_ONLY,
    PUMP_ULTRASONIC_ONLY,
    PUMP_COMBINED
} PUMP_SOURCE_t;

static PUMP_SOURCE_t PUMP_SOURCE = PUMP_FLOAT_ONLY;

/* Default settings and measurement data in one simple structure.
 * Configuration is fixed after startup; runtime fields use PUMP_LOCK.
 * All height values are water depth from the SAME zero datum.
 */
#define JSN_MAX_SAMPLES 15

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

static ULTRASONIC_CONFIG_t ULTRASONIC;

static void PUMP_DefaultConfiguration(void) {

    ULTRASONIC = (ULTRASONIC_CONFIG_t) {
        .LEVEL_FEET = {2.0f, 3.0f, 4.0f, 5.0f},
        .MOTOR_OFF_FEET = {3.0f, 3.5f, 4.5f},
        .HIGH_FEET = 6.0f,
        .CRITICAL_FEET = 7.0f,
        .MAX_FEET = 8.0f,
        .MISMATCH_FEET = 0.35f,

        .ULTRASONIC_VALID = false,
        .ULTRASONIC_FEET = 0,
        .ULTRASONIC_MS = 0,
        .ULTRASONIC_TIMEOUT_MS = 3000,
        .SAMPLE_COUNT = 5,
        .MIN_VALID_SAMPLES = 3,

        .ULTRASONIC_DISTANCE_CM = NAN,
        .SENSOR_HEIGHT_FEET = 0,      // Must calibrate at site
        .MIN_DISTANCE_CM = 25.0f,     // Conservative blind-zone allowance
        .MAX_DISTANCE_CM = 600.0f,
        .OUTLIER_CM = 5.0f,
        .SOUND_SPEED_MPS = 343.0f,    // Approx. 20 C
        .SAMPLE_INTERVAL_MS = 80,
        .ECHO_TIMEOUT_MS = 65,
        .TRIG_GPIO = -1,              // Must assign unused ESP32 GPIO
        .ECHO_GPIO = -1
    };
}


// New CSV schema; retain existing event files from previous firmware.
#define PUMP_LOG_FILE MOUNT_POINT "/PUMP_ACTIVITY_V3.csv"
#define PUMP_LOG_OLD  MOUNT_POINT "/PUMP_ACTIVITY_V3_OLD.csv"
#define PUMP_LOG_LIMIT (2 * 1024 * 1024)

static const char *PUMP_TAG = "PUMP_CONTROL";
static PUMP_STATUS_t PUMP_STATUS;
static SemaphoreHandle_t PUMP_LOCK;
static QueueHandle_t PUMP_LOG_QUEUE;
static bool PUMP_STARTED;
static uint32_t PUMP_LOG_ERRORS;
static bool PUMP_LED[3],PUMP_LED_KNOWN[3];
static uint32_t PUMP_FLUSH_SEQ,PUMP_FLUSH_ACK;


static bool REMOTE_OVERRIDE[3], REMOTE_DEMAND[3];
static uint64_t REMOTE_UNTIL[3];
static char REMOTE_USER[3][16];

/* Independent hardware gate; not a general TCA output. */
static bool (*PUMP_SafetyOK)(void);
static void (*PUMP_GateOff)(void);
static bool (*PUMP_GateKick)(void);
static void (*PUMP_LCD_Write)(const char lines[4][21]);

static uint64_t PUMP_Now(void) {
    return esp_timer_get_time() / 1000;
}

static void PUMP_Disable(void){
    if (PUMP_GateOff) {
        PUMP_GateOff();
    }
}

static bool PUMP_HardwareSafe(void) {
    return PUMP_SafetyOK && PUMP_GateOff && PUMP_GateKick && PUMP_SafetyOK();
}
/* Check editable defaults before any motor task is started. */
static bool PUMP_ValidateConfig(void) {

    if (!isfinite(ULTRASONIC.MAX_FEET) || ULTRASONIC.MAX_FEET <= 0 ||
        !isfinite(ULTRASONIC.HIGH_FEET) || !isfinite(ULTRASONIC.CRITICAL_FEET) ||
        ULTRASONIC.HIGH_FEET >= ULTRASONIC.CRITICAL_FEET ||
        ULTRASONIC.CRITICAL_FEET > ULTRASONIC.MAX_FEET ||
        ULTRASONIC.HIGH_FEET < ULTRASONIC.LEVEL_FEET[3] ||
        !isfinite(ULTRASONIC.MISMATCH_FEET) || ULTRASONIC.MISMATCH_FEET < 0){ 
            ESP_LOGE("PUMP_ValidateConfig", "Invalid configuration 1"); 
            return false;   }

    for (int i = 0; i < 4; i++) {
        float h = ULTRASONIC.LEVEL_FEET[i];
        if (!isfinite(h) || h <= 0 || h > ULTRASONIC.MAX_FEET ||
            (i && h <= ULTRASONIC.LEVEL_FEET[i - 1])) {
            ESP_LOGE("PUMP_ValidateConfig", "Invalid configuration 2");return false; } 
    }
    for (int i = 0; i < 3; i++) {
        float off = ULTRASONIC.MOTOR_OFF_FEET[i];
        if (!isfinite(off) || off < ULTRASONIC.LEVEL_FEET[0] ||
            off > ULTRASONIC.LEVEL_FEET[i + 1] ||
            (i && (off >= ULTRASONIC.LEVEL_FEET[i + 1] ||
                   off <= ULTRASONIC.MOTOR_OFF_FEET[i - 1]))) {
            ESP_LOGE("PUMP_ValidateConfig", "Invalid configuration 3"); } return false;
    }
    return ULTRASONIC.SAMPLE_COUNT >= 3 && ULTRASONIC.SAMPLE_COUNT <= JSN_MAX_SAMPLES &&
           ULTRASONIC.MIN_VALID_SAMPLES > ULTRASONIC.SAMPLE_COUNT / 2 &&
           ULTRASONIC.MIN_VALID_SAMPLES <= ULTRASONIC.SAMPLE_COUNT &&
           ULTRASONIC.SAMPLE_INTERVAL_MS >= 80 && ULTRASONIC.SAMPLE_INTERVAL_MS <= 500 &&
           ULTRASONIC.ECHO_TIMEOUT_MS >= 60 && ULTRASONIC.ECHO_TIMEOUT_MS <= 100 &&
           ULTRASONIC.ULTRASONIC_TIMEOUT_MS >
               ULTRASONIC.SAMPLE_COUNT * (ULTRASONIC.SAMPLE_INTERVAL_MS + ULTRASONIC.ECHO_TIMEOUT_MS) &&
           isfinite(ULTRASONIC.MIN_DISTANCE_CM) && ULTRASONIC.MIN_DISTANCE_CM >= 25 &&
           isfinite(ULTRASONIC.MAX_DISTANCE_CM) && ULTRASONIC.MAX_DISTANCE_CM <= 600 &&
           ULTRASONIC.MAX_DISTANCE_CM > ULTRASONIC.MIN_DISTANCE_CM &&
           isfinite(ULTRASONIC.OUTLIER_CM) && ULTRASONIC.OUTLIER_CM > 0 &&
           isfinite(ULTRASONIC.SOUND_SPEED_MPS) && ULTRASONIC.SOUND_SPEED_MPS >= 300 &&
           ULTRASONIC.SOUND_SPEED_MPS <= 380;
}

/* Median rejection + arithmetic mean of at least MIN_VALID_SAMPLES.
 * All input values must already represent valid echo distance measurements.
 */
static bool JSN_FilterSamples(float samples[], unsigned count, float *average_cm) {
    if (count < ULTRASONIC.MIN_VALID_SAMPLES || count > JSN_MAX_SAMPLES) return false;

    // Insertion sort (maximum 15 samples, no dynamic allocation).
    for (unsigned i = 1; i < count; i++) {
        float v = samples[i];
        unsigned j = i;
        while (j > 0 && samples[j - 1] > v) {
            samples[j] = samples[j - 1];
            j--;
        }
        samples[j] = v;
    }

    float median = (count % 2) ? samples[count / 2] :
                   (samples[count / 2 - 1] + samples[count / 2]) / 2.0f;
    float sum = 0;
    unsigned retained = 0;

    for (unsigned i = 0; i < count; i++) {
        if (isfinite(samples[i]) && samples[i] >= ULTRASONIC.MIN_DISTANCE_CM &&
            samples[i] <= ULTRASONIC.MAX_DISTANCE_CM &&
            fabsf(samples[i] - median) <= ULTRASONIC.OUTLIER_CM) {
            sum += samples[i];
            retained++;
        }
    }

    if (retained < ULTRASONIC.MIN_VALID_SAMPLES) return false;
    *average_cm = sum / retained;
    return true;
}

/* Convert one measured ECHO high time (microseconds) into distance. */
static bool JSN_PulseToDistance(int64_t pulse_us, float *distance_cm) {
    if (pulse_us <= 0) return false;
    // m/s to cm/us; divide by 2 for the acoustic round trip.
    float cm = (float)pulse_us * ULTRASONIC.SOUND_SPEED_MPS / 20000.0f;
    if (cm < ULTRASONIC.MIN_DISTANCE_CM || cm > ULTRASONIC.MAX_DISTANCE_CM) {
        return false;
    }
    *distance_cm = cm;
    return true;
}

static bool JSN_DistanceToLevel(float distance_cm, float sensor_height_ft, float *feet) {
    // Height from zero-water datum minus the air gap measured by the sensor.
    float level = sensor_height_ft - distance_cm / 30.48f;
    if (!isfinite(level) || !isfinite(distance_cm) ||
        distance_cm < ULTRASONIC.MIN_DISTANCE_CM || distance_cm > ULTRASONIC.MAX_DISTANCE_CM ||
        level < 0 || level > ULTRASONIC.MAX_FEET) return false;

    *feet = level;
    return true;
}

static const char *PUMP_SourceText(PUMP_SOURCE_t source) {
    switch (source) {
        case PUMP_FLOAT_ONLY:      return "FLOAT_ONLY";
        case PUMP_ULTRASONIC_ONLY: return "ULTRASONIC_ONLY";
        case PUMP_COMBINED:        return "COMBINED";
        default:                   return "INVALID";
    }
}

/* One simple status record for monitoring, logging and LCD. */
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

/* A physical three-position selector is authoritative. */
static const char *PUMP_ModeText(const PUMP_STATUS_t *p){
    if (p->SELECTOR_ERROR) return "SELECTOR_FAULT";
    if (p->OFF || !p->INPUT_READY) return "OFF";
    return p->MANUAL ? "MANUAL" : "AUTO";
}

static void PUMP_SelectMode(PUMP_STATUS_t *p, bool manual, bool automatic, bool settled){

    p->PHYSICAL_MANUAL=manual;
    p->PHYSICAL_AUTO=automatic;
    p->SELECTOR_ERROR = manual && automatic;
    p->OFF= !settled || p->SELECTOR_ERROR || (!manual && !automatic);
    p->MANUAL= !p->OFF && manual;
     
}

/* --------------------- 1. SIMPLE CONTROL LOGIC --------------------- */

static bool PUMP_SensorError(const PUMP_STATUS_t *p) {
    // A wet upper float is valid ONLY when every float below it is wet.
    bool S1 = p->SENSOR[0];
    bool S2 = p->SENSOR[1];
    bool S3 = p->SENSOR[2];
    bool S4 = p->SENSOR[3];

    if (S4 && (!S1 || !S2 || !S3)){ ESP_LOGE("PUMP_SensorError", "Sensor S4 error detected."); return true;}
    if (S3 && (!S1 || !S2)) { ESP_LOGE("PUMP_SensorError", "Sensor S3 error detected."); return true; }
    if (S2 && !S1) { ESP_LOGE("PUMP_SensorError", "Sensor S2 error detected."); return true; }
    return false;
}

static bool PUMP_LevelMismatch(const PUMP_STATUS_t *p){

    if (!p->LEVEL_VALID || !p->FLOAT_READY) {
         ESP_LOGE("PUMP_LevelMismatch", "Level or float readiness error detected."); return false; }

    for (int i = 0; i < 4; i++) {
        if (p->SENSOR[i] && p->LEVEL_FEET < ULTRASONIC.LEVEL_FEET[i] - ULTRASONIC.MISMATCH_FEET) {
             ESP_LOGE("PUMP_LevelMismatch", "Level mismatch detected for sensor %d.", i); return true; }
        if (!p->SENSOR[i] && p->LEVEL_FEET > ULTRASONIC.LEVEL_FEET[i] + ULTRASONIC.MISMATCH_FEET) {
             ESP_LOGE("PUMP_LevelMismatch", "Level mismatch detected for sensor %d.", i); return true; }
    }
    return false;
}

static void PUMP_AutoControl(const PUMP_STATUS_t *p, bool demand[3]){

    // FLOAT ONLY: ultrasonic is for display/logging, never for control.
    if (p->SOURCE == PUMP_FLOAT_ONLY){
        demand[0] = p->SENSOR[0] && p->SENSOR[1];  // S1 + S2
        demand[1] = p->SENSOR[0] && p->SENSOR[1] && p->SENSOR[2];     // S1 + S2 + S3
        demand[2] = p->SENSOR[0] && p->SENSOR[1] && p->SENSOR[2] && p->SENSOR[3];     // All four floats
        return;
    }

    // ULTRASONIC ONLY: use measured level.
    // COMBINED: valid float sequence + corresponding wet float for start,
    // ultrasonic level for stop. The dry float alone does not stop M2/M3.
    bool combined = p->SOURCE == PUMP_COMBINED;
    float level =   p->LEVEL_FEET; // CURRENT LEVEL FEET  // ULTRASONIC.LEVEL_FEET[1] // DEFAULT ULTRASONIC.LEVEL_FEET[1]
   
   
    // Motor 1: ON at 3 ft, OFF below 3 ft.
    if ((!combined || p->SENSOR[1]) && level >= ULTRASONIC.LEVEL_FEET[1]){
        demand[0] = true;
        ESP_LOGI("PUMP_AutoControl", "Motor 1 ON: Level %.2f ft >= %.2f ft", level, ULTRASONIC.LEVEL_FEET[1]);
    }else if(level < ULTRASONIC.MOTOR_OFF_FEET[0]){
        ESP_LOGW("PUMP_AutoControl", "Motor 1 OFF: Level %.2f ft <= %.2f ft", level, ULTRASONIC.MOTOR_OFF_FEET[0]);
        demand[0] = false;
    }

    // Motor 2: ON at 4 ft, OFF at or below 3.5 ft.
    if ((!combined || p->SENSOR[2]) && level >= ULTRASONIC.LEVEL_FEET[2]) {
        demand[1] = true;
        ESP_LOGI("PUMP_AutoControl", "Motor 2 ON: Level %.2f ft >= %.2f ft", level, ULTRASONIC.LEVEL_FEET[2]);
    } else if (level <= ULTRASONIC.MOTOR_OFF_FEET[1]) {
        ESP_LOGW("PUMP_AutoControl", "Motor 2 OFF: Level %.2f ft <= %.2f ft", level, ULTRASONIC.MOTOR_OFF_FEET[1]);
        demand[1] = false;
    }

    // Motor 3: ON at 5 ft, OFF at or below 4.5 ft.
    if ((!combined || p->SENSOR[3]) && level >= ULTRASONIC.LEVEL_FEET[3]) {
        demand[2] = true;
        ESP_LOGI("PUMP_AutoControl", "Motor 3 ON: Level %.2f ft >= %.2f ft", level, ULTRASONIC.LEVEL_FEET[3]);
    } else if (level <= ULTRASONIC.MOTOR_OFF_FEET[2]) {
        ESP_LOGW("PUMP_AutoControl", "Motor 3 OFF: Level %.2f ft <= %.2f ft", level, ULTRASONIC.MOTOR_OFF_FEET[2]);
        demand[2] = false;
    }

    // AUTO only: upper stages depend on lower stages.
    if (!demand[0]) {
         demand[1] = false;
    }
    if (!demand[1]) {
         demand[2] = false;
    }
}

static void PUMP_ManualControl(const PUMP_STATUS_t *p, bool demand[3], bool armed[3]){

    for (int i = 0; i < 3; i++){
        
        if (!p->SWITCH[i]){   // After mode change, boot or a fault, switch OFF then ON.
            armed[i] = true;
        }

        demand[i] = p->SWITCH[i] && armed[i];
    }// LOOP
}

/* Sources decide protection as well as the AUTO demand.
 * Independent hardware interlocks always apply in both AUTO and MANUAL.
 */
static void PUMP_CheckLevel(PUMP_STATUS_t *p) {
   
    p->SENSOR_ERROR = p->FLOAT_READY && PUMP_SensorError(p);
    p->LEVEL_MISMATCH = p->SOURCE == PUMP_COMBINED && PUMP_LevelMismatch(p);
    p->LEVEL_TOO_LOW = false;

    // S1 is dry-run protection when using floats.
    if (p->SOURCE != PUMP_ULTRASONIC_ONLY) {
        p->LEVEL_TOO_LOW = !p->SENSOR[0];
    }

    // In FLOAT_ONLY, even a wrong ultrasonic reading cannot affect motors.
    if (p->SOURCE != PUMP_FLOAT_ONLY) {
        if (p->LEVEL_VALID && p->LEVEL_FEET < ULTRASONIC.LEVEL_FEET[0]) {
            p->LEVEL_TOO_LOW = true;
        }
    }

    p->LEVEL_TOO_HIGH = p->LEVEL_VALID && p->LEVEL_FEET >= ULTRASONIC.HIGH_FEET;
    p->CRITICAL_LEVEL = p->LEVEL_VALID && p->LEVEL_FEET >= ULTRASONIC.CRITICAL_FEET;
}

static bool PUMP_Allowed(const PUMP_STATUS_t *p) {
   
    if (!p->INPUT_READY || p->OFF || p->SELECTOR_ERROR || p->IO_ERROR || p->INTERLOCK_ERROR){
        ESP_LOGE("PUMP_Allowed", "Pump not allowed due to hardware error");
        return false;
    }
    // LOCAL MANUAL: NO software water-level inhibition. Hardwired
    // independent dry-run/overload/phase-loss/E-stop remain mandatory.
    if (p->MANUAL) return true;

    if (p->LEVEL_TOO_LOW || (p->SOURCE != PUMP_ULTRASONIC_ONLY && !p->FLOAT_READY)){
        ESP_LOGE("PUMP_Allowed", "Pump not allowed due to low level or float readiness");
        return false;
    } 

    if (p->SOURCE == PUMP_FLOAT_ONLY) {
        return !p->SENSOR_ERROR;
    } else if (p->SOURCE == PUMP_ULTRASONIC_ONLY) {
        return p->LEVEL_VALID;
    } else if (p->SOURCE == PUMP_COMBINED) {
        return !p->SENSOR_ERROR && p->LEVEL_VALID && !p->LEVEL_MISMATCH;
    }
    return false;
}

static bool PUMP_Alarm(const PUMP_STATUS_t *p) {
    bool float_error = p->SOURCE != PUMP_ULTRASONIC_ONLY && p->SENSOR_ERROR;
    bool ultrasonic_error = p->SOURCE != PUMP_FLOAT_ONLY && !p->LEVEL_VALID;
    return p->SELECTOR_ERROR || p->IO_ERROR || float_error || ultrasonic_error ||
           p->LEVEL_MISMATCH || p->INTERLOCK_ERROR || p->LEVEL_TOO_HIGH ||
           (p->MANUAL && p->LEVEL_TOO_LOW); // warning only in MANUAL
}

static const char *PUMP_ErrorText(const PUMP_STATUS_t *p) {
   
    if (p->IO_ERROR)         return "TCA I2C ERROR";
    if (p->SELECTOR_ERROR) return "SELECTOR FAULT";
    if (p->INTERLOCK_ERROR)  return "SAFETY INTERLOCK";
    if (!p->INPUT_READY)    return "WAITING FOR INPUT";
    if (p->SOURCE != PUMP_ULTRASONIC_ONLY && p->SENSOR_ERROR) return "FLOAT SEQUENCE";
    if (p->LEVEL_MISMATCH)  return "LEVEL MISMATCH";
    if (p->CRITICAL_LEVEL)  return "CRITICAL LEVEL";
    if (p->LEVEL_TOO_HIGH)      return "HIGH LEVEL";
    if (p->SOURCE != PUMP_FLOAT_ONLY && !p->LEVEL_VALID) return "ULTRASONIC INVALID";
    if (p->LEVEL_TOO_LOW)       return p->MANUAL ? "MANUAL LOW WARNING" : "LOW LEVEL";
    return "NORMAL";
}


/* --------------------- JSN-SR04T (TRIG/ECHO mode) ------------------- */

static portMUX_TYPE JSN_ECHO_LOCK = portMUX_INITIALIZER_UNLOCKED;
static bool JSN_STARTED;
static bool JSN_CAPTURE;
static int64_t JSN_RISE_US, JSN_PULSE_US;

/* Capture one pulse in the GPIO ISR; never perform I2C, logging or delay here.
 * Shared timestamps are protected against concurrent ISR/task access.
 */
static void IRAM_ATTR JSN_EchoISR(void *arg) {
    int64_t now = esp_timer_get_time();
    bool high = gpio_get_level((gpio_num_t)(intptr_t)arg);
    portENTER_CRITICAL_ISR(&JSN_ECHO_LOCK);
    if (JSN_CAPTURE) {
        if (high && JSN_RISE_US == 0) {
            JSN_RISE_US = now;
        } else if (!high && JSN_RISE_US > 0) {
            JSN_PULSE_US = now - JSN_RISE_US;
            JSN_CAPTURE = false;
        }
    }
    portEXIT_CRITICAL_ISR(&JSN_ECHO_LOCK);
}

static bool JSN_SR04T_ReadDistance(float *distance_cm) {
    // A high ECHO before triggering indicates a busy/stuck sensor.
    if (gpio_get_level(ULTRASONIC.ECHO_GPIO)) return false;

    portENTER_CRITICAL(&JSN_ECHO_LOCK);
    JSN_RISE_US = 0;
    JSN_PULSE_US = 0;
    JSN_CAPTURE = true;
    portEXIT_CRITICAL(&JSN_ECHO_LOCK);

    // TRIG pulse >= 10 microseconds (12 us here).
    esp_err_t ret = gpio_set_level(ULTRASONIC.TRIG_GPIO, 1);
    if (ret == ESP_OK) {
        esp_rom_delay_us(12);
        ret = gpio_set_level(ULTRASONIC.TRIG_GPIO, 0);
    }

    // The ISR records the exact pulse width. The task only waits for it,
    // yielding to the scheduler instead of busy-waiting on the GPIO.
    int64_t deadline = esp_timer_get_time() + (int64_t)ULTRASONIC.ECHO_TIMEOUT_MS * 1000;
    int64_t pulse_us = 0;

    while (ret == ESP_OK && esp_timer_get_time() < deadline) {
        portENTER_CRITICAL(&JSN_ECHO_LOCK);
        pulse_us = JSN_PULSE_US;
        portEXIT_CRITICAL(&JSN_ECHO_LOCK);
        if (pulse_us > 0) break;
        vTaskDelay(1);
    }

    portENTER_CRITICAL(&JSN_ECHO_LOCK);
    JSN_CAPTURE = false;
    portEXIT_CRITICAL(&JSN_ECHO_LOCK);
    if (ret != ESP_OK || pulse_us <= 0) return false;

    return JSN_PulseToDistance(pulse_us, distance_cm);
}

/* Store a fresh valid batch, or explicitly invalidate after a failed batch.
 * Only last VALID sample timestamp is updated on success.
 */
static void PUMP_PublishUltrasonic(float feet, float distance_cm, bool valid) {
    xSemaphoreTake(PUMP_LOCK, portMAX_DELAY);
    ULTRASONIC.ULTRASONIC_VALID = valid && isfinite(feet) && feet >= 0 &&
                                 feet <= ULTRASONIC.MAX_FEET;
    if (ULTRASONIC.ULTRASONIC_VALID) {
        ULTRASONIC.ULTRASONIC_FEET = feet;
        ULTRASONIC.ULTRASONIC_DISTANCE_CM = distance_cm;
        ULTRASONIC.ULTRASONIC_MS = PUMP_Now();
    }
    xSemaphoreGive(PUMP_LOCK);
}

static void JSN_SR04T_Task(void *arg) {
    (void)arg;
    float samples[JSN_MAX_SAMPLES];

    while (1) {
        unsigned valid_count = 0;
        for (unsigned i = 0; i < ULTRASONIC.SAMPLE_COUNT; i++) {
            float cm;
            if (JSN_SR04T_ReadDistance(&cm)) {
                samples[valid_count++] = cm;
            }
            // At least 80 ms between measurements, including failed echoes.
            vTaskDelay(pdMS_TO_TICKS(ULTRASONIC.SAMPLE_INTERVAL_MS) + 1);
        }

        float distance = 0, feet = 0;
        bool valid = JSN_FilterSamples(samples, valid_count, &distance) &&
                     JSN_DistanceToLevel(distance, ULTRASONIC.SENSOR_HEIGHT_FEET, &feet);

        PUMP_PublishUltrasonic(feet, distance, valid);
    }
}

/* Call once AFTER PUMP_SYSTEM_Start; use actual available GPIO numbers.
 * Example only: sensor_height_feet = 9.0 if physically measured as 9 ft
 * above the same zero datum used by LEVEL_FEET[]. No pins are assumed.
 */
esp_err_t JSN_SR04T_Start(int trig_gpio, int echo_gpio, float sensor_height_feet) {

    if (!PUMP_STARTED || JSN_STARTED) return ESP_ERR_INVALID_STATE;
    if (trig_gpio < 0 || echo_gpio < 0 || trig_gpio >= GPIO_NUM_MAX ||
        echo_gpio >= GPIO_NUM_MAX || trig_gpio == echo_gpio ||
        !GPIO_IS_VALID_OUTPUT_GPIO(trig_gpio) || !GPIO_IS_VALID_GPIO(echo_gpio) || !isfinite(sensor_height_feet) ||
        // At maximum water level remain outside the sensor's blind zone.
        (sensor_height_feet - ULTRASONIC.MAX_FEET) * 30.48f < ULTRASONIC.MIN_DISTANCE_CM ||
        sensor_height_feet * 30.48f > ULTRASONIC.MAX_DISTANCE_CM) {
        return ESP_ERR_INVALID_ARG;
    }

    ULTRASONIC.TRIG_GPIO = trig_gpio;
    ULTRASONIC.ECHO_GPIO = echo_gpio;
    ULTRASONIC.SENSOR_HEIGHT_FEET = sensor_height_feet;

    gpio_config_t trig = {
        .pin_bit_mask = 1ULL << trig_gpio,
        .mode = GPIO_MODE_OUTPUT,
        .intr_type = GPIO_INTR_DISABLE
    };
    gpio_config_t echo = {
        .pin_bit_mask = 1ULL << echo_gpio,
        .mode = GPIO_MODE_INPUT,
        .intr_type = GPIO_INTR_ANYEDGE
    };
    esp_err_t ret = gpio_config(&trig);
    if (ret != ESP_OK) return ret;
    ret = gpio_set_level(trig_gpio, 0);
    if (ret != ESP_OK) return ret;
    ret = gpio_config(&echo);
    if (ret != ESP_OK) return ret;

    // Existing DCN/TCA driver may have already installed the GPIO ISR service.
    ret = gpio_install_isr_service(0);
    if (ret != ESP_OK && ret != ESP_ERR_INVALID_STATE) return ret;
    ret = gpio_isr_handler_add(echo_gpio, JSN_EchoISR, (void *)(intptr_t)echo_gpio);
    if (ret != ESP_OK) return ret;

    // Invalidate a previous external measurement before starting the JSN task.
    xSemaphoreTake(PUMP_LOCK, portMAX_DELAY);
    JSN_STARTED = true;
    ULTRASONIC.ULTRASONIC_VALID = false;
    xSemaphoreGive(PUMP_LOCK);

    if (xTaskCreate(JSN_SR04T_Task, "JSN_SR04T", 3072, NULL, 4, NULL) != pdPASS) {
        xSemaphoreTake(PUMP_LOCK, portMAX_DELAY);
        JSN_STARTED = false;
        xSemaphoreGive(PUMP_LOCK);
        gpio_isr_handler_remove(echo_gpio);
        return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}

/* --------------------- 2. EXISTING TCA9555 DRIVER ------------------- */

/* Other system tasks must use this same mutex when accessing TCA.
 * Only call after successful PUMP_SYSTEM_Start(); release only if acquired.
 */
bool PUMP_SYSTEM_TCALock(void){
    return TCA9555_Lock();
}

void PUMP_SYSTEM_TCAUnlock(void){
    TCA9555_Unlock();
} 

static bool PUMP_CheckPins(void){

    if (!TCA.INITIALIZED || TCA.CONFIG0 != 0xff || (TCA.CONFIG1 & 0xc7) != 0x80 || TCA.POLARITY0 || (TCA.POLARITY1 & 0xc7)) {
        ESP_LOGE("PUMP_CheckPins", "TCA9555 configuration error: CONFIG0=0x%02x, CONFIG1=0x%02x, POLARITY0=0x%02x, POLARITY1=0x%02x",TCA.CONFIG0, TCA.CONFIG1, TCA.POLARITY0, TCA.POLARITY1);
        return false;   
    }
     for (int i = 0; i < 8; i++){
        if(!TCA.PIN[i].ENABLED || TCA.PIN[i].MODE != PIN_INPUT){
            ESP_LOGE("PUMP_CheckPins", "TCA9555 input pin %d configuration error: ENABLED=%d, MODE=%d", i, TCA.PIN[i].ENABLED, TCA.PIN[i].MODE);
            return false;
        } 
    }

    if (!TCA.PIN[15].ENABLED || TCA.PIN[15].MODE != PIN_INPUT) return false;

    const int output_index[] = {8, 9, 10, 14}; // C9-C11 and C15
    for (int j = 0; j < 4; j++) {
        int i = output_index[j];
        if (!TCA.PIN[i].ENABLED || TCA.PIN[i].MODE != PIN_OUTPUT || TCA.PIN[i].DEFAULT_LEVEL) {
            ESP_LOGE("PUMP_CheckPins", "TCA9555 output pin %d configuration error: ENABLED=%d, MODE=%d, DEFAULT_LEVEL=%d", i, TCA.PIN[i].ENABLED, TCA.PIN[i].MODE, TCA.PIN[i].DEFAULT_LEVEL);
            return false;
        }
    }

    return true;
}

/* Nine inputs: C1-C8 plus C16. Selector changes inhibit immediately
 * while contacts settle. Floats are not required to permit MANUAL.
 */
static bool PUMP_ReadInputs(PUMP_STATUS_t *p) {

    static bool     candidate[9], stable[9], initialized[9];
    static unsigned count[9];
    const uint8_t pins[9]={C1,C2,C3,C4,C5,C6,C7,C8,C16};
    bool raw[9];

    if (!PUMP_CheckPins() || TCA9555_ReadInputs()!=ESP_OK) return false;

    p->INPUT_READY=true;
    p->FLOAT_READY=true;
    for (int i=0;i<9;i++) {
        raw[i]=TCA9555_READ_INPUT_PIN(pins[i]);
        if (raw[i]!=candidate[i]) { candidate[i]=raw[i]; count[i]=1; }
        else if (count[i]<PUMP_DEBOUNCE_SAMPLES) count[i]++;
        if (count[i]>=PUMP_DEBOUNCE_SAMPLES) {
            stable[i]=candidate[i]; initialized[i]=true;
        }
        if (i<4 && !initialized[i]) p->FLOAT_READY=false;
        if (i>=4 && !initialized[i]) p->INPUT_READY=false;
    }
    memcpy(p->SENSOR,stable,sizeof(p->SENSOR));
    for (int i=0;i<3;i++) p->SWITCH[i]=stable[5+i];

    bool settled=p->INPUT_READY && count[4]>=PUMP_DEBOUNCE_SAMPLES &&
                 count[8]>=PUMP_DEBOUNCE_SAMPLES && raw[4]==stable[4] && raw[8]==stable[8];
    PUMP_SelectMode(p,raw[4],raw[8],settled);
    return true;
}

/* Readback is the expander pin, not the contactor auxiliary contact. */
static bool PUMP_VerifyMotors(const bool motor[3]){

    for (int i = 0; i < 3; i++) {
        if (TCA9555_READ_INPUT_PIN(C9 + i) != motor[i]) return false;
    }
    return true;
}

static bool PUMP_WriteOutputs(PUMP_STATUS_t *p, const bool next[3], bool first) {
    // Stop in reverse order, start in forward order.
    for (int i = 2; i >= 0; i--) {
        if (!next[i] && (first || p->MOTOR[i])) {
            if (TCA9555_WITE_OUTPUT(C9 + i, false) != ESP_OK) return false;
        }
    }
    for (int i = 0; i < 3; i++) {
        if (next[i] && !p->MOTOR[i]) {
            if (TCA9555_WITE_OUTPUT(C9 + i, true) != ESP_OK) return false;
        }
    }

    // The pump module controls ONLY the alarm LED/relay (C15).
    bool alarm = PUMP_Alarm(p);
    static bool previous_alarm;
    if (first || alarm != previous_alarm) {
        if (TCA9555_WITE_OUTPUT(C15, alarm) != ESP_OK) return false;
        previous_alarm = alarm;
    }

    if (TCA9555_ReadInputs() != ESP_OK || !PUMP_VerifyMotors(next)) return false;

    memcpy(p->MOTOR, next, sizeof(p->MOTOR));
    p->OUTPUT_KNOWN = true;
    return true;
}

static void PUMP_IOError(PUMP_STATUS_t *p, bool tca_locked) {
    PUMP_Disable();             // Independent of the failed I2C bus.
    p->IO_ERROR = true;         // Latched until reboot.
    p->OUTPUT_KNOWN = false;     // Never claim successful stop on bus error.
    p->INPUT_READY = false;
    p->OFF = true;
    p->MANUAL = false;
    memset(p->MOTOR, 0, sizeof(p->MOTOR));

    // Best effort: all relays OFF and alarm ON.
    if (tca_locked && PUMP_CheckPins()) {
        for (int i = 2; i >= 0; i--) {
            TCA9555_WITE_OUTPUT(C9 + i, false);
        }
        TCA9555_WITE_OUTPUT(C15, true);
    }
}

/* -------------------- 3. ACTIVITY / RUN / DAILY REPORTS ------------------- */

/* One optional common energy meter for the pump feeder. Supply NAN for
 * quantities not provided by the selected meter. No extra RS485 polling here.
 */
typedef struct {
    bool configured, valid;
    char id[24];
    float voltage_v, current_a, power_kw, pf;
    double energy_kwh;
    uint64_t sample_ms;
} PUMP_ENERGY_t;

static PUMP_ENERGY_t PUMP_ENERGY;
#define PUMP_ENERGY_MAX_AGE_MS 10000u
#define PUMP_RUN_FILE MOUNT_POINT "/PUMP_RUN_V3.csv"
#define PUMP_RUN_OLD MOUNT_POINT "/PUMP_RUN_V3_OLD.csv"
#define PUMP_DAILY_CHECKPOINT_MS 60000u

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

static void PUMP_LogError(void) {
    xSemaphoreTake(PUMP_LOCK, portMAX_DELAY);
    PUMP_LOG_ERRORS++;
    xSemaphoreGive(PUMP_LOCK);
}

static void PUMP_CsvText(char *dst, size_t cap, const char *src) {
    snprintf(dst, cap, "%s", src ? src : "");
    char *lead=dst;
    while (*lead==' ' || *lead=='\t') lead++;
    if (*lead == '=' || *lead == '+' || *lead == '-' || *lead == '@') *lead = '_';
    for (char *s = dst; *s; s++) {
        if (*s == ',' || *s == '"' || (unsigned char)*s < 32) *s = '_';
    }
}

static bool PUMP_QueueEvent(PUMP_EVENT_t *e){
    /* Snapshot meter values at event creation, never at delayed SD write. */
    xSemaphoreTake(PUMP_LOCK, portMAX_DELAY);
    e->meter = PUMP_ENERGY;
    xSemaphoreGive(PUMP_LOCK);
    if (xQueueSend(PUMP_LOG_QUEUE, e, 0) == pdTRUE) return true;
    PUMP_LogError();
    return false;
}

static bool PUMP_Event(const PUMP_STATUS_t *p, const char *type,const char *user, const char *message, unsigned motor,time_t start, uint64_t duration) {
    
    PUMP_EVENT_t e = {
        .status = *p, 
        .timestamp = time(NULL), 
        .monotonic_ms = PUMP_Now(),
        .start_time = start, 
        .duration_ms = duration, 
        .motor = motor
    };
    PUMP_CsvText(e.reason, sizeof(e.reason), type);
    PUMP_CsvText(e.user, sizeof(e.user), user);
    PUMP_CsvText(e.message, sizeof(e.message), message);
    ESP_LOGI(PUMP_TAG, "%s | %s | %s", e.reason, e.user, e.message);
    return PUMP_QueueEvent(&e);
}

/* External hook: call after successful login/config commit, on rejection,
 * authenticated remote access, logout, and before an intentional reset.
 * NEVER pass passwords, JWTs, API keys or full request bodies/query strings.
 * Return true means queued, NOT durable on SD. Use from task context only.
 */
bool PUMP_ACTIVITY_LOG(const char *type, const char *user, const char *message){

    if (!PUMP_STARTED || !type || !message) return false;
    xSemaphoreTake(PUMP_LOCK, portMAX_DELAY);
    PUMP_STATUS_t p = PUMP_STATUS;
    xSemaphoreGive(PUMP_LOCK);
    return PUMP_Event(&p, type, user, message, 0, 0, 0);
}

/* Call from the existing network/system LED functions on completed writes. */
void PUMP_SYSTEM_LEDUpdate(uint8_t pin,bool on){

    if(!PUMP_STARTED||pin<C12||pin>C14)return;
    xSemaphoreTake(PUMP_LOCK,portMAX_DELAY);
    PUMP_LED[pin-C12]=on;PUMP_LED_KNOWN[pin-C12]=true;
    xSemaphoreGive(PUMP_LOCK);
}

/* Bounded FIFO checkpoint before a deliberate restart. The gate is
 * already inhibited by the caller. No blocking SD operation in pump task.
 * False on timeout, queue full, or observed write failure. */
bool PUMP_SYSTEM_FlushLogs(uint32_t timeout_ms) {
    if(!PUMP_STARTED)return false;
    xSemaphoreTake(PUMP_LOCK,portMAX_DELAY);
    uint32_t id=++PUMP_FLUSH_SEQ,errors=PUMP_LOG_ERRORS;
    xSemaphoreGive(PUMP_LOCK);
    PUMP_EVENT_t event={.flush_id=id};
    if(xQueueSend(PUMP_LOG_QUEUE,&event,0)!=pdTRUE){PUMP_LogError();return false;}
    uint64_t until=PUMP_Now()+timeout_ms;
    do {
        xSemaphoreTake(PUMP_LOCK,portMAX_DELAY);
        bool ack=PUMP_FLUSH_ACK>=id,ok=PUMP_LOG_ERRORS==errors;
        xSemaphoreGive(PUMP_LOCK);
        if(ack)return ok;
        vTaskDelay(pdMS_TO_TICKS(20)+1);
    }while(PUMP_Now()<until);
    return false;
}

/* Call after each complete, validated poll of the configured group meter.
 * V = documented average voltage; A = documented meter average current;
 * pass NAN if unavailable. kW total
 * active power, kWh cumulative active energy, PF total. Never guess missing
 * fields; use NAN. valid=false marks failed polling immediately.
 */
void PUMP_SYSTEM_EnergyUpdate(const char *meter_id, bool configured, bool valid,float voltage_v, float current_a, float power_kw,double energy_kwh, float pf) {
    
    if (!PUMP_STARTED) return;
    PUMP_ENERGY_t m = { .configured = configured, 
                        .valid = configured && valid,
                        .voltage_v = voltage_v, 
                        .current_a = current_a, 
                        .power_kw = power_kw,
                         .energy_kwh = energy_kwh, 
                         .pf = pf, 
                         .sample_ms = PUMP_Now()
                };

    PUMP_CsvText(m.id, sizeof(m.id), meter_id);
    if (!isfinite(m.voltage_v) || m.voltage_v < 0) m.voltage_v = NAN;
    if (!isfinite(m.current_a) || m.current_a < 0) m.current_a = NAN;
    if (!isfinite(m.power_kw)) m.power_kw = NAN;
    if (!isfinite(m.energy_kwh) || m.energy_kwh < 0) m.energy_kwh = NAN;
    if (!isfinite(m.pf) || fabsf(m.pf) > 1.0f) m.pf = NAN;

    xSemaphoreTake(PUMP_LOCK, portMAX_DELAY);
    bool changed = PUMP_ENERGY.configured != m.configured || PUMP_ENERGY.valid != m.valid ||strcmp(PUMP_ENERGY.id, m.id) != 0;
   
    PUMP_ENERGY = m;
    xSemaphoreGive(PUMP_LOCK);
    if (changed) PUMP_ACTIVITY_LOG("METER_STATUS", "SYSTEM",!configured ? "Meter not configured" :valid ? "Meter data available" : "Meter read failed");
}

/* Explicitly mark stale/missing meter fields; never log zero in their place. */
static bool PUMP_MeterFresh(const PUMP_EVENT_t *e){
    return e->meter.configured && e->meter.valid && e->monotonic_ms >= e->meter.sample_ms && e->monotonic_ms - e->meter.sample_ms <= PUMP_ENERGY_MAX_AGE_MS;
}

static void PUMP_NumberText(char *out, size_t len, bool valid, double value) {
    if (valid && isfinite(value)) snprintf(out, len, "%.4f", value);
    else out[0] = 0;
}

static void PUMP_DateTime(time_t t, char out[32]) {
    struct tm tm_now;
    strcpy(out, "RTC_NOT_SET");
    if (t > 1700000000 && localtime_r(&t, &tm_now))
        strftime(out, 32, "%Y-%m-%d %H:%M:%S", &tm_now);
}

static void PUMP_Day(time_t t, char out[9]) {
    struct tm tm_now;
    strcpy(out, "UNDATED");
    if (t > 1700000000 && localtime_r(&t, &tm_now)) strftime(out, 9, "%Y%m%d", &tm_now);
}

static bool PUMP_Rotate(const char *path, const char *old) {
    struct stat st;
    if (stat(path, &st) != 0 || st.st_size < PUMP_LOG_LIMIT) return true;
    remove(old);
    return rename(path, old) == 0;
}

static bool PUMP_WriteEventCSV(const PUMP_EVENT_t *e, const char *path, const char *old) {
    if (!PUMP_Rotate(path, old)) return false;
    FILE *f = fopen(path, "a");
    if (!f) return false;
    bool ok = true;
    if (ftell(f) == 0)
        ok = fprintf(f, "TIME,UPTIME_MS,EVENT,USER,MESSAGE,SOURCE,MODE,REMOTE,"
            "S1,S2,S3,S4,SW1,SW2,SW3,M1,M2,M3,OUTPUT_KNOWN,LEVEL_FEET,"
            "LEVEL_VALID,IO_ERROR,SENSOR_ERROR,MISMATCH,LOW,HIGH,CRITICAL,INTERLOCK,"
            "SELECTOR_ERROR,ALARM,ERROR_TEXT,MOTOR,START_TIME,DURATION_MS,METER_ID,"
            "METER_FRESH,METER_AGE_MS,V_AVG_V,I_REPORTED_A,TOTAL_KW,TOTAL_KWH,PF\n") >= 0;
    
     char date[32], start[32] = "", ft[24], v[24], a[24], kw[24], kwh[32], pf[24], age[24] = "";
    PUMP_DateTime(e->timestamp, date);
    if (e->motor && e->start_time) PUMP_DateTime(e->start_time, start);
    bool meter_ok = PUMP_MeterFresh(e);
    if (e->meter.configured && e->monotonic_ms >= e->meter.sample_ms)
        snprintf(age, sizeof(age), "%llu", (unsigned long long)(e->monotonic_ms - e->meter.sample_ms));
    PUMP_NumberText(ft, sizeof(ft), e->status.LEVEL_VALID, e->status.LEVEL_FEET);
    PUMP_NumberText(v, sizeof(v), meter_ok, e->meter.voltage_v);
    PUMP_NumberText(a, sizeof(a), meter_ok, e->meter.current_a);
    PUMP_NumberText(kw, sizeof(kw), meter_ok, e->meter.power_kw);
    PUMP_NumberText(kwh, sizeof(kwh), meter_ok, e->meter.energy_kwh);
    PUMP_NumberText(pf, sizeof(pf), meter_ok, e->meter.pf);

    const PUMP_STATUS_t *p = &e->status;
    
    if(fprintf(f, "%s,%llu,%s,%s,%s,%s,%s,%d,"
        "%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%s,"
        "%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%s,%u,%s,%llu,%s,%d,%s,%s,%s,%s,%s,%s\n",
        date, (unsigned long long)e->monotonic_ms, e->reason, e->user, e->message,
        PUMP_SourceText(p->SOURCE), PUMP_ModeText(p), p->REMOTE,
        p->SENSOR[0],p->SENSOR[1],p->SENSOR[2],p->SENSOR[3],
        p->SWITCH[0],p->SWITCH[1],p->SWITCH[2],p->MOTOR[0],p->MOTOR[1],p->MOTOR[2],
        p->OUTPUT_KNOWN,ft,p->LEVEL_VALID,p->IO_ERROR,p->SENSOR_ERROR,p->LEVEL_MISMATCH,
        p->LEVEL_TOO_LOW,p->LEVEL_TOO_HIGH,p->CRITICAL_LEVEL,p->INTERLOCK_ERROR,
        p->SELECTOR_ERROR,PUMP_Alarm(p),PUMP_ErrorText(p),e->motor,start,(unsigned long long)e->duration_ms,
        e->meter.configured ? e->meter.id : "",meter_ok,age,v,a,kw,kwh,pf) < 0) ok=false;
        if (fclose(f) != 0) ok=false;
    return ok;
}

/* Daily totals are append-only snapshots. Reload last complete snapshot
 * when rejoining a date after reboot; an incomplete final line is ignored.
 * No fabricated run time across reset/power loss. Keep each calendar file.
 */
static bool PUMP_DailyPath(const char *day, char *path, size_t cap) {
    if (strcmp(day, "UNDATED") != 0) {
        if (strlen(day) != 8) return false;
        for (int i=0;i<8;i++) if (day[i]<'0'||day[i]>'9') return false;
    }
    return snprintf(path,cap,MOUNT_POINT "/PUMP_DAY_%s.csv",day) < (int)cap;
}

static bool PUMP_WriteDaily(const PUMP_EVENT_t *e) {
    char path[96], line[160], date[32];
    if (!PUMP_DailyPath(e->day,path,sizeof(path))) return false;
    FILE *f = fopen(path,"a+");
    if (!f) return false;
    // Re-read the last valid persisted totals, not a boot-relative total.
    // Read only bounded tail; a checkpoint row is <160 bytes.
    if (fseek(f,0,SEEK_END)!=0) { fclose(f); return false; }
    long size=ftell(f);
    if (size<0) { fclose(f); return false; }
    long offset=size>512?size-512:0;
    if (fseek(f,offset,SEEK_SET)!=0) { fclose(f); return false; }
    if (offset) (void)fgets(line,sizeof(line),f);
    unsigned long long total[3]={0}, a,b,c;
    char previous_time[32];
    bool trailing_partial=false;
    while (fgets(line,sizeof(line),f)) {
        trailing_partial=strchr(line,'\n')==NULL;
        if (!trailing_partial &&
            sscanf(line,"%31[^,],%llu,%llu,%llu",previous_time,&a,&b,&c)==4) {
            total[0]=a; total[1]=b; total[2]=c;
        }
    }
    if (ferror(f) || fseek(f,0,SEEK_END)!=0) { fclose(f); return false; }
    bool ok=true;
    if (size==0) ok=fprintf(f,"TIME,M1_TOTAL_MS,M2_TOTAL_MS,M3_TOTAL_MS\n")>=0;
    if (trailing_partial && fputc('\n',f)==EOF) ok=false;
    for (int i=0;i<3;i++) total[i]+=e->day_delta[i];
    PUMP_DateTime(e->timestamp,date);
    if (fprintf(f,"%s,%llu,%llu,%llu\n",date,total[0],total[1],total[2])<0) ok=false;
    if (fclose(f)!=0) ok=false;
    return ok;
}

static bool PUMP_WriteLog(const PUMP_EVENT_t *e) {
    if (!SD_CARD_INITALIZE_SUCCESS_FLAG) return false;
    if (e->daily_checkpoint) return PUMP_WriteDaily(e);
    bool ok=PUMP_WriteEventCSV(e,PUMP_LOG_FILE,PUMP_LOG_OLD);
    if (e->motor && (strcmp(e->reason,"MOTOR_START")==0 ||
                     strcmp(e->reason,"MOTOR_STOP")==0 ||
                     strcmp(e->reason,"MOTOR_RUN_UNCERTAIN")==0))
        ok=PUMP_WriteEventCSV(e,PUMP_RUN_FILE,PUMP_RUN_OLD)&&ok;
    return ok;
}

typedef struct {
    bool active[3];
    uint64_t start_ms[3], last_ms, pending[3], last_checkpoint;
    time_t start_time[3], last_wall;
    char day[9];
} PUMP_RUNTIME_t;

static bool PUMP_DailyFlush(PUMP_RUNTIME_t *r, const PUMP_STATUS_t *p, bool force) {
    if (!force && !(r->pending[0] || r->pending[1] || r->pending[2])) return true;
    PUMP_EVENT_t e={.status=*p,.timestamp=time(NULL),.monotonic_ms=PUMP_Now(),
                    .daily_checkpoint=true};
    snprintf(e.day,sizeof(e.day),"%s",r->day);
    memcpy(e.day_delta,r->pending,sizeof(e.day_delta));
    if (!PUMP_QueueEvent(&e)) return false;
    memset(r->pending,0,sizeof(r->pending));
    r->last_checkpoint=e.monotonic_ms;
    return true;
}

/* Account for elapsed monotonic time while the previous relay command
 * was confirmed. Wall-clock is used ONLY to select day, not duration.
 * Daily checkpoints are separate from the event-only activity file.
 */
static void PUMP_RuntimeTick(PUMP_RUNTIME_t *r, const PUMP_STATUS_t *p,
                             const char actor[3][16], bool first) {
    uint64_t now=PUMP_Now();
    time_t wall=time(NULL);
    char day[9]; PUMP_Day(wall,day);
    if (first) {
        r->last_ms=now; r->last_wall=wall; r->last_checkpoint=now;
        snprintf(r->day,sizeof(r->day),"%s",day);
        (void)PUMP_DailyFlush(r,p,true); // Keep a daily record even with zero run time.
    } else {
        uint64_t elapsed=now-r->last_ms;
        // Clock jumps must not make hours of fictional motor operation.
        bool clock_jump=llabs((long long)(wall-r->last_wall)*1000-(long long)elapsed)>3000;
        if (clock_jump) {
            if (!PUMP_DailyFlush(r,p,false)) {
                memset(r->pending,0,sizeof(r->pending));
                PUMP_Event(p,"REPORT_GAP","SYSTEM","Checkpoint lost during clock adjustment",0,0,0);
            }
            snprintf(r->day,sizeof(r->day),"UNDATED");
            PUMP_Event(p,"CLOCK_CHANGE","SYSTEM","Clock adjustment; interval attributed to UNDATED",0,0,0);
        }
        for (int i=0;i<3;i++) if (r->active[i]) r->pending[i]+=elapsed;
        if (strcmp(r->day,day)!=0) {
            if (!PUMP_DailyFlush(r,p,false)) {
                // Do not misattribute prior-day pending time to a new day.
                memset(r->pending,0,sizeof(r->pending));
                PUMP_Event(p,"REPORT_GAP","SYSTEM","Daily checkpoint lost; totals incomplete",0,0,0);
            }
            snprintf(r->day,sizeof(r->day),"%s",day);
            (void)PUMP_DailyFlush(r,p,true);
        }
        r->last_ms=now; r->last_wall=wall;
    }

    bool transition=false;
    for (int i=0;i<3;i++) {
        bool on=p->OUTPUT_KNOWN && p->MOTOR[i] && !p->INTERLOCK_ERROR && !p->IO_ERROR;
        if (on==r->active[i]) continue;
        transition=true;
        char msg[96];
        if (on) {
            r->start_ms[i]=now; r->start_time[i]=wall;
            snprintf(msg,sizeof(msg),"Motor %d relay ON (command verified)",i+1);
            PUMP_Event(p,"MOTOR_START",actor[i],msg,i+1,wall,0);
        } else {
            bool uncertain=!p->OUTPUT_KNOWN;
            snprintf(msg,sizeof(msg),"Motor %d %s; command interval %llu ms",i+1,
                     uncertain?"output unknown":"relay OFF",
                     (unsigned long long)(now-r->start_ms[i]));
            PUMP_Event(p,uncertain?"MOTOR_RUN_UNCERTAIN":"MOTOR_STOP",
                       actor[i],msg,i+1,r->start_time[i],now-r->start_ms[i]);
        }
        r->active[i]=on;
    }
    if (transition || now-r->last_checkpoint>=PUMP_DAILY_CHECKPOINT_MS)
        (void)PUMP_DailyFlush(r,p,false);
}

/* Log EACH changed switch/input, not just the first change in a loop. */
static void PUMP_LogChanges(const PUMP_STATUS_t *p, const PUMP_STATUS_t *old) {
    char msg[96];
    if (p->OFF!=old->OFF || p->MANUAL!=old->MANUAL || p->SELECTOR_ERROR!=old->SELECTOR_ERROR ||
        p->PHYSICAL_MANUAL!=old->PHYSICAL_MANUAL || p->PHYSICAL_AUTO!=old->PHYSICAL_AUTO) {
        snprintf(msg,sizeof(msg),"Selector %s -> %s",PUMP_ModeText(old),PUMP_ModeText(p));
        PUMP_Event(p,"MODE_CHANGE","LOCAL",msg,0,0,0);
    }
    for (int i=0;i<4;i++) if (p->SENSOR[i]!=old->SENSOR[i]) {
        snprintf(msg,sizeof(msg),"Float S%d %s",i+1,p->SENSOR[i]?"WET/HIGH":"DRY/LOW");
        PUMP_Event(p,"SENSOR_CHANGE","LOCAL",msg,0,0,0);
    }
    for (int i=0;i<3;i++) if (p->SWITCH[i]!=old->SWITCH[i]) {
        snprintf(msg,sizeof(msg),"Motor %d toggle %s",i+1,p->SWITCH[i]?"ON":"OFF");
        PUMP_Event(p,"SWITCH_CHANGE","LOCAL",msg,i+1,0,0);
    }
    #define LOG_FLAG(field,label) do { if (p->field!=old->field) { \
    snprintf(msg,sizeof(msg),"%s %s",label,p->field?"TRUE":"FALSE"); \
    PUMP_Event(p,"STATUS_CHANGE","SYSTEM",msg,0,0,0); }} while(0)
    LOG_FLAG(INPUT_READY,"Inputs ready");
    LOG_FLAG(FLOAT_READY,"Floats ready");
    LOG_FLAG(OUTPUT_KNOWN,"Relay output known");
    LOG_FLAG(IO_ERROR,"TCA I/O fault");
    LOG_FLAG(SELECTOR_ERROR,"Selector fault");
    LOG_FLAG(SENSOR_ERROR,"Float sequence fault");
    LOG_FLAG(LEVEL_VALID,"Ultrasonic valid");
    LOG_FLAG(LEVEL_MISMATCH,"Level mismatch");
    LOG_FLAG(LEVEL_TOO_LOW,"Low level");
    LOG_FLAG(LEVEL_TOO_HIGH,"High level");
    LOG_FLAG(CRITICAL_LEVEL,"Critical level");
    LOG_FLAG(INTERLOCK_ERROR,"Hardware interlock fault");
    LOG_FLAG(REMOTE,"Remote override active");
    #undef LOG_FLAG
    if (PUMP_Alarm(p)!=PUMP_Alarm(old))
        PUMP_Event(p,"ALARM_CHANGE","SYSTEM",PUMP_Alarm(p)?"Alarm command ON":"Alarm command OFF",0,0,0);
}

static void PUMP_Display(const PUMP_STATUS_t *p, bool log_error, const PUMP_ENERGY_t *meter) {
    if (!PUMP_LCD_Write) return;

    char lines[4][21];
    if (p->LEVEL_VALID) {
        snprintf(lines[0], 21, "%s  %5.2f ft", PUMP_ModeText(p),p->LEVEL_FEET);
    } else {
        snprintf(lines[0], 21, "%s  LEVEL:---", PUMP_ModeText(p));
    }
    snprintf(lines[1], 21, "S1:%d S2:%d S3:%d S4:%d",p->SENSOR[0], p->SENSOR[1], p->SENSOR[2], p->SENSOR[3]);
    if (p->OUTPUT_KNOWN) {
        snprintf(lines[2], 21, "R1:%d R2:%d R3:%d", p->MOTOR[0], p->MOTOR[1], p->MOTOR[2]);
    } else {
        snprintf(lines[2], 21, "OUTPUT UNKNOWN");
    }
    const char *message = log_error && !PUMP_Alarm(p) ?"SD LOG ERROR":PUMP_ErrorText(p);
    if(!PUMP_ENABLE_MOTORS && !p->IO_ERROR&& !p->SELECTOR_ERROR) message="COMMISSIONING LOCK";
    snprintf(lines[3],21,"%s",message);

    if (!PUMP_Alarm(p) && !log_error && p->INPUT_READY && !p->LEVEL_TOO_LOW && meter->configured && ((PUMP_Now()/4000)%2)) {
        bool fresh=meter->valid&&PUMP_Now()>=meter->sample_ms&&PUMP_Now()-meter->sample_ms<=PUMP_ENERGY_MAX_AGE_MS;
        if(fresh) {
            snprintf(lines[1],21,"V:%5.1f I:%5.1f",meter->voltage_v,meter->current_a);
            snprintf(lines[2],21,"kW:%5.1f PF:%4.2f",meter->power_kw,meter->pf);
            snprintf(lines[3],21,"kWh:%11.2f",meter->energy_kwh);
        }else snprintf(lines[3],21,"METER OFFLINE");
    }
    // Space-pad every LCD row to erase previously displayed characters.
    for (int i = 0; i < 4; i++) {
        size_t n = strlen(lines[i]);
        memset(lines[i] + n, ' ', 20 - n);
        lines[i][20] = 0;
    }
    PUMP_LCD_Write(lines);
}

static void PUMP_LogTask(void *arg) {
    (void)arg;
    PUMP_EVENT_t event;

    while (1) {
        if (xQueueReceive(PUMP_LOG_QUEUE, &event, pdMS_TO_TICKS(500)) == pdTRUE) {
            if(event.flush_id){
                xSemaphoreTake(PUMP_LOCK,portMAX_DELAY);
                PUMP_FLUSH_ACK=event.flush_id;
                xSemaphoreGive(PUMP_LOCK);
                continue;
            }
            bool written=false;
            if (SD_CARD_Lock()) { 
                written= PUMP_WriteLog(&event);
                 SD_CARD_Unlock(); }
            if (!written) {
                PUMP_LogError();
                ESP_LOGE(PUMP_TAG, "SD event record failed");
            }
        }

    }
}

static void PUMP_LCDTask(void *arg) {
    (void)arg;
    while(1) {
        xSemaphoreTake(PUMP_LOCK,portMAX_DELAY);
        PUMP_STATUS_t snapshot= PUMP_STATUS;
        bool log_error= PUMP_LOG_ERRORS !=0;
        PUMP_ENERGY_t meter = PUMP_ENERGY;
        xSemaphoreGive(PUMP_LOCK);
        PUMP_Display(&snapshot,log_error,&meter);
        vTaskDelay(pdMS_TO_TICKS(500));
    }
}

/* --------------------- 4. MAIN PUMP LOOP --------------------------- */

static void PUMP_ControlTask(void *arg) {

    (void)arg;
    PUMP_STATUS_t p = {.SOURCE = PUMP_SOURCE, .OFF = true}, previous = {.OFF = true};
    PUMP_RUNTIME_t runtime = {0};
    bool demand[3] = {0};
    bool manual_armed[3] = {0};
    bool first = true;
    bool gate_fault = false;
    bool old_meter_fresh = false;
    uint64_t last_stop[3] = {PUMP_Now(), PUMP_Now(), PUMP_Now()};
    uint64_t last_start = 0;

    PUMP_Disable();

    while (1) {
        uint64_t now = PUMP_Now();
        bool old_manual = p.MANUAL;
        bool old_off = p.OFF;
        bool old_switch[3]; 
        memcpy(old_switch,p.SWITCH,sizeof(old_switch));

        // 1. Read switches and floats. Never resume automatically on I2C error.
        if (!p.IO_ERROR) {
            if (!PUMP_SYSTEM_TCALock()) {
                PUMP_IOError(&p, false);
            } else {
                if (!PUMP_ReadInputs(&p) || (!first && !PUMP_VerifyMotors(p.MOTOR))) {
                    PUMP_IOError(&p, true);
                }
                PUMP_SYSTEM_TCAUnlock();
            }
        }

        // 2. Snapshot ultrasonic data. Physical selector alone sets mode.
        char actors[3][16]={"LOCAL","LOCAL","LOCAL"};
        bool remote[3]={0}, remote_on[3]={0}, expired[3]={0};
        bool mode_changed=old_manual!=p.MANUAL || old_off!=p.OFF;
        xSemaphoreTake(PUMP_LOCK, portMAX_DELAY);
        now=PUMP_Now();
        for (int i=0;i<3;i++) {
            // Physical toggle movement wins over remote for that motor.
            if (first || mode_changed || !p.MANUAL || old_switch[i]!=p.SWITCH[i]) {
                REMOTE_OVERRIDE[i]=false;
                REMOTE_DEMAND[i]=false;
            }
            if (REMOTE_OVERRIDE[i] && REMOTE_DEMAND[i] && now>=REMOTE_UNTIL[i]) {
                REMOTE_DEMAND[i]=false; // Hold OFF, never fall back to a left-ON toggle.
                expired[i]=true;
            }
            remote[i]=REMOTE_OVERRIDE[i];
            remote_on[i]=REMOTE_DEMAND[i];
            if (remote[i]) snprintf(actors[i],sizeof(actors[i]),"%s",REMOTE_USER[i]);
            else if (!p.MANUAL) snprintf(actors[i],sizeof(actors[i]),"AUTO");
        }
        p.REMOTE=remote[0]||remote[1]||remote[2];
       
        p.LEVEL_VALID = ULTRASONIC.ULTRASONIC_VALID &&  now >= ULTRASONIC.ULTRASONIC_MS && now - ULTRASONIC.ULTRASONIC_MS <= ULTRASONIC.ULTRASONIC_TIMEOUT_MS;
        p.LEVEL_FEET = p.LEVEL_VALID ? ULTRASONIC.ULTRASONIC_FEET : 0;
        p.DISTANCE_CM = p.LEVEL_VALID ? ULTRASONIC.ULTRASONIC_DISTANCE_CM : NAN;
        p.LAST_VALID_MS = ULTRASONIC.ULTRASONIC_MS;
        
        bool meter_fresh = PUMP_ENERGY.configured && PUMP_ENERGY.valid && now >= PUMP_ENERGY.sample_ms && now - PUMP_ENERGY.sample_ms <= PUMP_ENERGY_MAX_AGE_MS;
        
        xSemaphoreGive(PUMP_LOCK);

        // 3. Basic protection (no state machine).
        PUMP_CheckLevel(&p);
        p.INTERLOCK_ERROR = gate_fault || !PUMP_HardwareSafe();
        bool safe = PUMP_ENABLE_MOTORS && PUMP_Allowed(&p);

        // 4. AUTO / OFF / MANUAL. MANUAL ignores software water-level checks.
        if (!safe || first || mode_changed) {
            memset(demand,0,sizeof(demand));
            memset(manual_armed,0,sizeof(manual_armed));
            xSemaphoreTake(PUMP_LOCK,portMAX_DELAY);
            memset(REMOTE_OVERRIDE,0,sizeof(REMOTE_OVERRIDE));
            memset(REMOTE_DEMAND,0,sizeof(REMOTE_DEMAND));
            xSemaphoreGive(PUMP_LOCK);
            p.REMOTE=false;
        } else if (p.MANUAL) {
            PUMP_ManualControl(&p,demand,manual_armed);
            for (int i=0;i<3;i++) if (remote[i]) demand[i]=remote_on[i];
        } else {
            PUMP_AutoControl(&p,demand);
        }

        // 5. Stop immediately when no longer requested.
        bool next[3];
        memcpy(next, p.MOTOR, sizeof(next));

        for (int i = 2; i >= 0; i--) {
            if (!demand[i] && next[i]) {
                next[i] = false;
                last_stop[i] = now;
            }
        }

        // 6. Start one motor at a time, respecting restart intervals.
         for (int i = 0; i < 3; i++) {

            if (!demand[i] || next[i] || now - last_stop[i] < PUMP_MIN_OFF_MS ||
                (last_start && now - last_start < PUMP_START_GAP_MS)) {
                continue;
            }

            if (!p.MANUAL && ((i >= 1 && !next[0]) || (i == 2 && !next[1]))) {
                continue;
            }
            next[i] = true;
            last_start = now;
            break;
        }

        // 7. Apply relay commands via existing TCA9555 functions.
        bool any_on = next[0] || next[1] || next[2];
        if (!any_on || !safe) {
            PUMP_Disable();
        }

        if (!p.IO_ERROR) {
            if (!PUMP_SYSTEM_TCALock()) {
                PUMP_IOError(&p, false);
            } else {
                if (!PUMP_WriteOutputs(&p, next, first)) {
                    PUMP_IOError(&p, true);
                } else if (any_on && (!PUMP_HardwareSafe() || !PUMP_GateKick())) {
                    // Lost independent gate permissive: latch fault and stop.
                    PUMP_Disable();
                    gate_fault = true;
                    p.INTERLOCK_ERROR = true;
                    bool off[3] = {false, false, false};
                    if (!PUMP_WriteOutputs(&p, off, false)) {
                        PUMP_IOError(&p, true);
                    }
                }
                PUMP_SYSTEM_TCAUnlock();
            }
        }

        // 8. Publish status and record each change, plus runtime accounting.
        xSemaphoreTake(PUMP_LOCK,portMAX_DELAY);
        if (p.IO_ERROR || p.INTERLOCK_ERROR || p.OFF) {
            memset(REMOTE_OVERRIDE,0,sizeof(REMOTE_OVERRIDE));
            memset(REMOTE_DEMAND,0,sizeof(REMOTE_DEMAND));
            p.REMOTE=false;
        }
        PUMP_STATUS=p;
        xSemaphoreGive(PUMP_LOCK);

        if (first) {
            char msg[112];
            snprintf(msg,sizeof(msg),"Boot/reset reason=%d; previous interrupted runs may have unknown end",
                     (int)esp_reset_reason());
            PUMP_Event(&p,"DEVICE_RESET","SYSTEM",msg,0,0,0);
        }
        PUMP_LogChanges(&p,&previous);
        if (meter_fresh != old_meter_fresh) {
            PUMP_Event(&p,"METER_FRESHNESS","SYSTEM",
                       meter_fresh?"Energy data fresh":"Energy data unavailable or stale",0,0,0);
            old_meter_fresh=meter_fresh;
        }
        for (int i=0;i<3;i++) if (expired[i])
            PUMP_Event(&p,"REMOTE_TIMEOUT",actors[i],"Remote ON lease ended; motor held OFF",i+1,0,0);
        PUMP_RuntimeTick(&runtime,&p,actors,first);
        previous=p;

        first = false;
        vTaskDelay(pdMS_TO_TICKS(PUMP_POLL_MS));
    }
}

/* --------------------- 5. PUBLIC INTEGRATION FUNCTIONS ------------ */

esp_err_t PUMP_SYSTEM_Start(bool (*safety_ok)(void), void (*gate_off)(void),bool (*gate_kick)(void), void (*lcd)(const char [4][21])){

    if (PUMP_STARTED) return ESP_ERR_INVALID_STATE;

    PUMP_SafetyOK = safety_ok;
    PUMP_GateOff =  gate_off;
    PUMP_GateKick = gate_kick;
    PUMP_LCD_Write = lcd;
    PUMP_Disable();

    PUMP_DefaultConfiguration();
    // nvs_handle_t settings;
    // if(nvs_open("PUMP_CFG",NVS_READONLY,&settings)==ESP_OK){
    //     uint8_t source;
    //     if(nvs_get_u8(settings,"SOURCE",&source)== ESP_OK && source <= PUMP_COMBINED) {
    //         PUMP_SOURCE=(PUMP_SOURCE_t)source;}
    //     nvs_close(settings);
    // } 
    PUMP_SOURCE= PUMP_FLOAT_ONLY;

    if (!PUMP_ValidateConfig()) { ESP_LOGE("PUMP_SYSTEM_Start", "Invalid configuration"); return ESP_ERR_INVALID_ARG;}

    PUMP_LOCK = xSemaphoreCreateMutex();
    PUMP_LOG_QUEUE = xQueueCreate(24, sizeof(PUMP_EVENT_t));

    if (!PUMP_LOCK || !PUMP_LOG_QUEUE) {
        ESP_LOGE("PUMP_SYSTEM_Start", "Failed to create mutex or queue");
        if (PUMP_LOCK) vSemaphoreDelete(PUMP_LOCK);
        if (PUMP_LOG_QUEUE) vQueueDelete(PUMP_LOG_QUEUE);
        return ESP_ERR_NO_MEM;
    }

    PUMP_STATUS.SOURCE = PUMP_SOURCE;
    PUMP_STATUS.OFF = true;
    TaskHandle_t logger = NULL;
    if (xTaskCreate(PUMP_LogTask, "PUMP_LOG", 6144, NULL, 2, &logger) != pdPASS) {
        ESP_LOGE("PUMP_SYSTEM_Start", "Failed to create log task");
        vQueueDelete(PUMP_LOG_QUEUE);
        vSemaphoreDelete(PUMP_LOCK);
        return ESP_ERR_NO_MEM;
    }

    if (xTaskCreate(PUMP_ControlTask, "PUMP_CONTROL", 6144, NULL, 5, NULL) != pdPASS) {
        vTaskDelete(logger);
        ESP_LOGE("PUMP_SYSTEM_Start", "Failed to create control task");
        vQueueDelete(PUMP_LOG_QUEUE);
        vSemaphoreDelete(PUMP_LOCK);
        return ESP_ERR_NO_MEM;
    }
    PUMP_STARTED = true;

    if(PUMP_LCD_Write && xTaskCreate(PUMP_LCDTask,"PUMP_LCD",4096,NULL,2,NULL)!=pdPASS){
        PUMP_ACTIVITY_LOG("LCD_INIT_FAILED","SYSTEM","LCD display task creation failed");
        }
    return ESP_OK;
}

/* Optional external measurement provider. No mixing with active JSN task. */
void PUMP_SYSTEM_LevelUpdate(float feet, bool valid){
    
    if (!PUMP_STARTED) return;
    xSemaphoreTake(PUMP_LOCK, portMAX_DELAY);
    if (!JSN_STARTED) {
        ULTRASONIC.ULTRASONIC_VALID = valid && isfinite(feet) &&
                                     feet >= 0 && feet <= ULTRASONIC.MAX_FEET;
        if (ULTRASONIC.ULTRASONIC_VALID) {
            ULTRASONIC.ULTRASONIC_FEET = feet;
            ULTRASONIC.ULTRASONIC_DISTANCE_CM = NAN; // External depth, no raw distance
            ULTRASONIC.ULTRASONIC_MS = PUMP_Now();
        }
    }
    xSemaphoreGive(PUMP_LOCK);
}

/* May be used inside existing LIVE_DATA_CONVERT_JSON(). */
cJSON *PUMP_SYSTEM_StatusJSON(void){

    cJSON *root = cJSON_CreateObject();
    if (!root) return NULL;

    cJSON_AddStringToObject(root, "DEVICE_TYPE", "WATER_LEVEL");
    if(!PUMP_STARTED){
        cJSON_AddStringToObject(root, "STATUS", "NOT_STARTED");
        return root;
    }

    xSemaphoreTake(PUMP_LOCK, portMAX_DELAY);
    PUMP_STATUS_t p = PUMP_STATUS;
    uint32_t log_errors = PUMP_LOG_ERRORS;
    PUMP_ENERGY_t meter = PUMP_ENERGY;
    bool led[3],known[3];memcpy(led,PUMP_LED,sizeof(led));memcpy(known,PUMP_LED_KNOWN,sizeof(known));
    xSemaphoreGive(PUMP_LOCK);

    cJSON_AddStringToObject(root, "CONTROL_SOURCE", PUMP_SourceText(p.SOURCE));
    cJSON_AddStringToObject(root, "MODE", PUMP_ModeText(&p));
    cJSON_AddStringToObject(root, "PHYSICAL_MODE", PUMP_ModeText(&p));
    cJSON_AddBoolToObject(root,"SELECTOR_MANUAL_CONTACT",p.PHYSICAL_MANUAL);
    cJSON_AddBoolToObject(root,"SELECTOR_AUTO_CONTACT",p.PHYSICAL_AUTO);
    cJSON_AddBoolToObject(root,"SELECTOR_ERROR",p.SELECTOR_ERROR);
    cJSON_AddBoolToObject(root,"REMOTE_ACTIVE",p.REMOTE);
    cJSON_AddBoolToObject(root, "SYSTEM_ENABLED", PUMP_ENABLE_MOTORS);
    cJSON_AddBoolToObject(root, "INPUT_VALID", p.INPUT_READY && !p.IO_ERROR);
    cJSON_AddBoolToObject(root, "OUTPUT_KNOWN", p.OUTPUT_KNOWN);
    cJSON_AddBoolToObject(root, "LEVEL_VALID", p.LEVEL_VALID);
    if (p.LEVEL_VALID) {
        cJSON_AddNumberToObject(root, "LEVEL_FEET", p.LEVEL_FEET);
    } else {
        cJSON_AddNullToObject(root, "LEVEL_FEET");
    }

    if (p.LEVEL_VALID && isfinite(p.DISTANCE_CM)) {
        cJSON_AddNumberToObject(root, "DISTANCE_CM", p.DISTANCE_CM);
    } else {
        cJSON_AddNullToObject(root, "DISTANCE_CM");
    }
    cJSON_AddNumberToObject(root, "ULTRASONIC_LAST_VALID_MS", (double)p.LAST_VALID_MS);

    cJSON_AddBoolToObject(root, "S1", p.SENSOR[0]);
    cJSON_AddBoolToObject(root, "S2", p.SENSOR[1]);
    cJSON_AddBoolToObject(root, "S3", p.SENSOR[2]);
    cJSON_AddBoolToObject(root, "S4", p.SENSOR[3]);
    cJSON_AddBoolToObject(root, "M1_SWITCH", p.SWITCH[0]);
    cJSON_AddBoolToObject(root, "M2_SWITCH", p.SWITCH[1]);
    cJSON_AddBoolToObject(root, "M3_SWITCH", p.SWITCH[2]);

    const char *motor_keys[] = {"M1_RELAY", "M2_RELAY", "M3_RELAY"};
    for (int i = 0; i < 3; i++) {
        if (p.OUTPUT_KNOWN) {
            cJSON_AddBoolToObject(root, motor_keys[i], p.MOTOR[i]);
        } else {
            cJSON_AddNullToObject(root, motor_keys[i]);
        }
    }

    cJSON_AddBoolToObject(root, "ALARM", PUMP_Alarm(&p));
    cJSON_AddStringToObject(root, "ERROR", PUMP_ErrorText(&p));
    cJSON_AddBoolToObject(root, "IO_ERROR", p.IO_ERROR);
    cJSON_AddBoolToObject(root, "SENSOR_ERROR", p.SENSOR_ERROR);
    cJSON_AddBoolToObject(root, "LEVEL_MISMATCH", p.LEVEL_MISMATCH);
    cJSON_AddBoolToObject(root, "LOW_LEVEL", p.LEVEL_TOO_LOW);
    cJSON_AddBoolToObject(root, "HIGH_LEVEL", p.LEVEL_TOO_HIGH);
    cJSON_AddBoolToObject(root, "CRITICAL_LEVEL", p.CRITICAL_LEVEL);
    cJSON_AddBoolToObject(root, "INTERLOCK_ERROR", p.INTERLOCK_ERROR);
    cJSON_AddNumberToObject(root, "LOG_ERRORS", log_errors);
    const char *led_keys[]={"WIFI_AP_LED","UPLINK_LED","BOOT_LED"};
    for(int i=0;i<3;i++){
        if(known[i]&&!p.IO_ERROR)cJSON_AddBoolToObject(root,led_keys[i],led[i]);
        else cJSON_AddNullToObject(root,led_keys[i]);
    }
    cJSON_AddBoolToObject(root, "METER_CONFIGURED", meter.configured);
    bool fresh = meter.configured && meter.valid && PUMP_Now() >= meter.sample_ms &&
                 PUMP_Now() - meter.sample_ms <= PUMP_ENERGY_MAX_AGE_MS;
    cJSON_AddBoolToObject(root, "METER_FRESH", fresh);
    cJSON_AddStringToObject(root, "METER_ID", meter.id);
    const char *meter_keys[] = {"V_AVG_V","I_REPORTED_A","TOTAL_KW","TOTAL_KWH","PF"};
    double meter_values[] = {meter.voltage_v,meter.current_a,meter.power_kw,meter.energy_kwh,meter.pf};
    for (int i=0;i<5;i++) {
        if (fresh && isfinite(meter_values[i])) cJSON_AddNumberToObject(root,meter_keys[i],meter_values[i]);
        else cJSON_AddNullToObject(root,meter_keys[i]);
    }
    return root;
}

/* --------------------- 6. HTTP HANDLERS ---------------------------- */

static esp_err_t PUMP_STATUS_HANDLER(httpd_req_t *req) {
    AUTH_CONTEXT_t ctx;
    if (JWT_AUTHORIZE_PERMISSION(req, PERM_VIEW_DEVICE, &ctx) != ESP_OK) {
        PUMP_ACTIVITY_LOG("REMOTE_DENIED","UNKNOWN","GET /PUMP_STATUS rejected");
        return ESP_OK;
    }
    AUTH_SET_RESPONSE_HEADERS(req);


    cJSON *root = PUMP_SYSTEM_StatusJSON();
    char *json = root ? cJSON_PrintUnformatted(root) : NULL;
    cJSON_Delete(root);
    if (!json) return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "JSON error");

    httpd_resp_set_type(req, "application/json");
    esp_err_t ret = httpd_resp_sendstr(req, json);
    cJSON_free(json);
    return ret;
}

/* POST /PUMP_MOTOR {"MOTOR":1,"ON":true}
 * Manual selector only, authenticated and explicit command. ON lease 5 min;
 * remote OFF stays OFF until local toggle movement or explicit new command.
 */
static esp_err_t PUMP_MOTOR_HANDLER(httpd_req_t *req) {
    AUTH_CONTEXT_t ctx;
    if (JWT_AUTHORIZE_PERMISSION(req,PERM_CONTROL_DEVICE,&ctx)!=ESP_OK) {
        PUMP_ACTIVITY_LOG("REMOTE_DENIED","UNKNOWN","Motor request authorization failed");
        return ESP_OK;
    }
    AUTH_SET_RESPONSE_HEADERS(req);
    if (!PUMP_ENABLE_REMOTE_MOTOR || !PUMP_STARTED) {
        PUMP_ACTIVITY_LOG("REMOTE_DENIED",ctx.USER_ID,"Remote motor control disabled");
        return httpd_resp_send_err(req,HTTPD_400_BAD_REQUEST,"Remote control disabled");
    }
    char buffer[96];
    if (!req->content_len || req->content_len>=sizeof(buffer)) {
        PUMP_ACTIVITY_LOG("REMOTE_DENIED",ctx.USER_ID,"Invalid motor request body size");
        return httpd_resp_send_err(req,HTTPD_400_BAD_REQUEST,"Invalid body");
    }
    size_t nread=0;
    while (nread<req->content_len) {
        int n=httpd_req_recv(req,buffer+nread,req->content_len-nread);
        if (n<=0) {
            PUMP_ACTIVITY_LOG("REMOTE_DENIED",ctx.USER_ID,"Motor request receive failed");
            return httpd_resp_send_err(req,HTTPD_400_BAD_REQUEST,"Receive failed");
        }
        nread+=n;
    }
    if (memchr(buffer,0,nread)) {
        PUMP_ACTIVITY_LOG("REMOTE_DENIED",ctx.USER_ID,"Invalid motor request body");
        return httpd_resp_send_err(req,HTTPD_400_BAD_REQUEST,"Invalid body");
    }
    buffer[nread]=0;
    cJSON *j=cJSON_ParseWithOpts(buffer,NULL,true);
    cJSON *m=j?cJSON_GetObjectItemCaseSensitive(j,"MOTOR"):NULL;
    cJSON *on=j?cJSON_GetObjectItemCaseSensitive(j,"ON"):NULL;
    bool valid=cJSON_IsObject(j)&&cJSON_IsNumber(m)&&cJSON_IsBool(on)&&
               m->valuedouble>=1&&m->valuedouble<=3&&floor(m->valuedouble)==m->valuedouble&&
               j->child&&j->child->next&&!j->child->next->next&&m!=on;
    if (!valid) {
        cJSON_Delete(j);
        PUMP_ACTIVITY_LOG("REMOTE_DENIED",ctx.USER_ID,"Invalid motor command");
        return httpd_resp_send_err(req,HTTPD_400_BAD_REQUEST,"Use MOTOR 1-3 and ON boolean");
    }
    int i=(int)m->valuedouble-1;
    bool requested=cJSON_IsTrue(on);
    cJSON_Delete(j);

    xSemaphoreTake(PUMP_LOCK,portMAX_DELAY);
    bool accepted=PUMP_STATUS.MANUAL&&!PUMP_STATUS.OFF&&PUMP_STATUS.INPUT_READY&&
                  (!requested||(PUMP_ENABLE_MOTORS&&PUMP_Allowed(&PUMP_STATUS)));
    if (accepted) {
        REMOTE_OVERRIDE[i]=true;
        REMOTE_DEMAND[i]=requested;
        REMOTE_UNTIL[i]=PUMP_Now()+PUMP_REMOTE_LEASE_MS;
        snprintf(REMOTE_USER[i],sizeof(REMOTE_USER[i]),"%s",ctx.USER_ID);
    }
    PUMP_STATUS_t p=PUMP_STATUS;
    xSemaphoreGive(PUMP_LOCK);
    char msg[96];
    snprintf(msg,sizeof(msg),"Remote motor %d %s %s",i+1,requested?"ON":"OFF",
             accepted?"accepted (pending)":"rejected");
    PUMP_Event(&p,accepted?"REMOTE_COMMAND":"REMOTE_DENIED",ctx.USER_ID,msg,i+1,0,0);
    if (!accepted) return httpd_resp_send_err(req,HTTPD_400_BAD_REQUEST,"Physical MANUAL and safe inputs required");
    httpd_resp_set_type(req,"application/json");
    return httpd_resp_sendstr(req,"{\"ACCEPTED\":true,\"STATE\":\"PENDING\"}");
}

/* GET /PUMP_CONFIG; POST {"SOURCE":"FLOAT_ONLY"}: persisted for next boot.
 * Source changes require physical OFF. No live source switching/restart. */
static esp_err_t PUMP_CONFIG_HANDLER(httpd_req_t *req) {
    AUTH_CONTEXT_t ctx;
    if(JWT_AUTHORIZE_PERMISSION(req,req->method==HTTP_GET?PERM_VIEW_DEVICE:PERM_SYSTEM_CONFIGURATION,&ctx)!=ESP_OK)return ESP_OK;
    AUTH_SET_RESPONSE_HEADERS(req);
    if(!PUMP_STARTED)return httpd_resp_send_err(req,HTTPD_500_INTERNAL_SERVER_ERROR,"Pump not started");
    uint8_t source=PUMP_SOURCE;
    if(req->method==HTTP_POST){
        char data[96];size_t got=0;
        if(!req->content_len||req->content_len>=sizeof(data))return httpd_resp_send_err(req,HTTPD_400_BAD_REQUEST,"Invalid body");
        while(got<req->content_len){int r=httpd_req_recv(req,data+got,req->content_len-got);if(r<=0)return ESP_FAIL;got+=r;}
        if(memchr(data,0,got))return httpd_resp_send_err(req,HTTPD_400_BAD_REQUEST,"Invalid body");
        data[got]=0;cJSON *j=cJSON_ParseWithOpts(data,NULL,true);
        cJSON *v=j?cJSON_GetObjectItemCaseSensitive(j,"SOURCE"):NULL;
        bool valid=cJSON_IsString(v)&&v->valuestring;
        if(valid){
            if(!strcmp(v->valuestring,"FLOAT_ONLY"))source=PUMP_FLOAT_ONLY;
            else if(!strcmp(v->valuestring,"ULTRASONIC_ONLY"))source=PUMP_ULTRASONIC_ONLY;
            else if(!strcmp(v->valuestring,"COMBINED"))source=PUMP_COMBINED;
            else valid=false;
        }
        cJSON_Delete(j);
        if(!valid)return httpd_resp_send_err(req,HTTPD_400_BAD_REQUEST,"Invalid source");
        xSemaphoreTake(PUMP_LOCK,portMAX_DELAY);
        bool off=PUMP_STATUS.INPUT_READY&&PUMP_STATUS.OFF&&!PUMP_STATUS.SELECTOR_ERROR&&
                 !PUMP_STATUS.PHYSICAL_MANUAL&&!PUMP_STATUS.PHYSICAL_AUTO&&
                 PUMP_STATUS.OUTPUT_KNOWN&&!PUMP_STATUS.MOTOR[0]&&!PUMP_STATUS.MOTOR[1]&&!PUMP_STATUS.MOTOR[2];
        xSemaphoreGive(PUMP_LOCK);
        if(!off)return httpd_resp_send_err(req,HTTPD_400_BAD_REQUEST,"Physical OFF required");
        nvs_handle_t h;esp_err_t r=nvs_open("PUMP_CFG",NVS_READWRITE,&h);
        if(r==ESP_OK){r=nvs_set_u8(h,"SOURCE",source);if(r==ESP_OK)r=nvs_commit(h);nvs_close(h);}
        if(r!=ESP_OK)return httpd_resp_send_err(req,HTTPD_500_INTERNAL_SERVER_ERROR,"NVS commit failed");
        PUMP_ACTIVITY_LOG("CONFIG_CHANGE",ctx.USER_ID,"Pump control source saved for next boot");
    }else{
        nvs_handle_t h;if(nvs_open("PUMP_CFG",NVS_READONLY,&h)==ESP_OK){
            uint8_t v;if(nvs_get_u8(h,"SOURCE",&v)==ESP_OK&&v<=PUMP_COMBINED)source=v;nvs_close(h);}
    }
    char json[256];snprintf(json,sizeof(json),
        "{\"ACTIVE_SOURCE\":\"%s\",\"NEXT_BOOT_SOURCE\":\"%s\",\"FLOAT_FEET\":[2,3,4,5],\"ON_FEET\":[3,4,5],\"ULTRASONIC_OFF_FEET\":[3,3.5,4.5]}",
        PUMP_SourceText(PUMP_SOURCE),PUMP_SourceText((PUMP_SOURCE_t)source));
    httpd_resp_set_type(req,"application/json");return httpd_resp_sendstr(req,json);
}

/* GET /PUMP_LOG, /PUMP_RUN_LOG, /PUMP_DAILY?DATE=YYYYMMDD.
 * Optional OLD=1 chooses the rotated event/run report.
 * OFFSET is a byte cursor returned as X-Next-Offset; default is recent tail.
 * Each response ends at complete CSV row, with bounded memory and SD lock.
 */
static esp_err_t PUMP_LOG_HANDLER(httpd_req_t *req) {
 
    AUTH_CONTEXT_t ctx;
    if(JWT_AUTHORIZE_PERMISSION(req,PERM_VIEW_DEVICE,&ctx)!=ESP_OK)return ESP_OK;
    AUTH_SET_RESPONSE_HEADERS(req);

    if(!PUMP_STARTED)return httpd_resp_send_err(req,HTTPD_404_NOT_FOUND,"Pump not ready");
    char query[100]="",day[9],path_buf[96],value[24];
    size_t uri_len=strcspn(req->uri,"?");
    bool run=uri_len==strlen("/PUMP_RUN_LOG")&&!strncmp(req->uri,"/PUMP_RUN_LOG",uri_len);
    bool daily=uri_len==strlen("/PUMP_DAILY")&&!strncmp(req->uri,"/PUMP_DAILY",uri_len);
    size_t qlen=httpd_req_get_url_query_len(req);
    if(qlen>=sizeof(query)||(qlen&&httpd_req_get_url_query_str(req,query,sizeof(query))!=ESP_OK))
        return httpd_resp_send_err(req,HTTPD_400_BAD_REQUEST,"Invalid query");
    bool old=httpd_query_key_value(query,"OLD",value,sizeof(value))==ESP_OK&&!strcmp(value,"1");
    const char *path=run?(old?PUMP_RUN_OLD:PUMP_RUN_FILE):(old?PUMP_LOG_OLD:PUMP_LOG_FILE);
    if(daily){
        PUMP_Day(time(NULL),day);
        if(httpd_query_key_value(query,"DATE",value,sizeof(value))==ESP_OK){
            if(strlen(value)>8)return httpd_resp_send_err(req,HTTPD_400_BAD_REQUEST,"Invalid date");
            memcpy(day,value,strlen(value)+1);
        }
        if(!PUMP_DailyPath(day,path_buf,sizeof(path_buf)))return httpd_resp_send_err(req,HTTPD_400_BAD_REQUEST,"Invalid date");
        path=path_buf;
    }
    long offset=-1;
    if(httpd_query_key_value(query,"OFFSET",value,sizeof(value))==ESP_OK){
        char *end;offset=strtol(value,&end,10);
        if(!value[0]||*end||offset<0)return httpd_resp_send_err(req,HTTPD_400_BAD_REQUEST,"Invalid offset");
    }
    char *data=malloc(8192);if(!data)return httpd_resp_send_err(req,HTTPD_500_INTERNAL_SERVER_ERROR,"No memory");
    if(!SD_CARD_Lock()){free(data);return httpd_resp_send_err(req,HTTPD_500_INTERNAL_SERVER_ERROR,"SD busy");}
    bool ok=false;size_t len=0,skip=0;long file_size=0,start=0,next=0;
    FILE *f=SD_CARD_INITALIZE_SUCCESS_FLAG?fopen(path,"r"):NULL;
    if(f){
        if(fseek(f,0,SEEK_END)==0&&(file_size=ftell(f))>=0){
            start=offset<0?(file_size>8192?file_size-8192:0):offset;
            if(start<=file_size&&fseek(f,start,SEEK_SET)==0){
                len=fread(data,1,8192,f);ok=!ferror(f);
                if(offset<0&&start>0)while(skip<len&&data[skip++]!='\n'){}
                /* Only send complete rows. Byte cursor for subsequent page. */
                while(len>skip&&data[len-1]!='\n')len--;
                next=start+(long)len;
            }
        }
        fclose(f);
    }
    SD_CARD_Unlock();
    if(!ok){free(data);return httpd_resp_send_err(req,HTTPD_404_NOT_FOUND,"Log unavailable or cursor invalid");}
    char head[32];snprintf(head,sizeof(head),"%ld",file_size);httpd_resp_set_hdr(req,"X-File-Size",head);
    snprintf(head,sizeof(head),"%ld",next);httpd_resp_set_hdr(req,"X-Next-Offset",head);
    httpd_resp_set_hdr(req,"Access-Control-Expose-Headers","X-File-Size, X-Next-Offset");
    httpd_resp_set_type(req,"text/csv");
    esp_err_t r=httpd_resp_send(req,data+skip,len-skip);free(data);return r;
}

esp_err_t PUMP_HTTP_Register(httpd_handle_t server) {
    const httpd_uri_t uri[] = {
        {.uri = "/PUMP_STATUS", .method = HTTP_GET, .handler = PUMP_STATUS_HANDLER},
        {.uri = "/PUMP_CONFIG", .method = HTTP_GET, .handler = PUMP_CONFIG_HANDLER},
        {.uri = "/PUMP_CONFIG", .method = HTTP_POST, .handler = PUMP_CONFIG_HANDLER},
        {.uri = "/PUMP_CONFIG", .method = HTTP_OPTIONS, .handler = AUTH_CORS_PREFLIGHT_HANDLER},
        {.uri = "/PUMP_MOTOR", .method = HTTP_POST, .handler = PUMP_MOTOR_HANDLER},
        {.uri = "/PUMP_LOG", .method = HTTP_GET, .handler = PUMP_LOG_HANDLER},
        {.uri = "/PUMP_LOG", .method = HTTP_OPTIONS, .handler = AUTH_CORS_PREFLIGHT_HANDLER},
        {.uri = "/PUMP_STATUS", .method = HTTP_OPTIONS, .handler = AUTH_CORS_PREFLIGHT_HANDLER},
        {.uri = "/PUMP_MOTOR", .method = HTTP_OPTIONS, .handler = AUTH_CORS_PREFLIGHT_HANDLER},
        {.uri = "/PUMP_RUN_LOG", .method = HTTP_GET, .handler = PUMP_LOG_HANDLER},
        {.uri = "/PUMP_DAILY", .method = HTTP_GET, .handler = PUMP_LOG_HANDLER},
        {.uri = "/PUMP_RUN_LOG", .method = HTTP_OPTIONS, .handler = AUTH_CORS_PREFLIGHT_HANDLER},
        {.uri = "/PUMP_DAILY", .method = HTTP_OPTIONS, .handler = AUTH_CORS_PREFLIGHT_HANDLER}
    };

    for (size_t i = 0; i < sizeof(uri) / sizeof(uri[0]); i++) {
        esp_err_t ret = httpd_register_uri_handler(server, &uri[i]);
        if (ret != ESP_OK) {
            while (i > 0) {
                i--;
                httpd_unregister_uri_handler(server, uri[i].uri, uri[i].method);
            }
            return ret;
        }
    }
    return ESP_OK;
}

