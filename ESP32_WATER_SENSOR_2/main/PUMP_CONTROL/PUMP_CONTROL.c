#include "PUMP_PRIVATE.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdio.h>
#include <time.h>
#include <sys/stat.h>
#include "freertos/task.h"
#include "esp_timer.h"
#include "esp_log.h"
#include "SD_CARD.h"
#include "esp_system.h"
#include "USERS_AUTH_API.h"
#include "nvs.h"

static PUMP_SOURCE_t PUMP_SOURCE=PUMP_FLOAT_ONLY;
PUMP_STATUS_t PUMP_STATUS;
SemaphoreHandle_t PUMP_LOCK;
bool PUMP_STARTED;

void PUMP_WaitForStartup(void) {

    for (;;){
        xSemaphoreTake(PUMP_LOCK,portMAX_DELAY);
        bool ready=PUMP_STARTED;
        xSemaphoreGive(PUMP_LOCK);
        if(ready)return;
        vTaskDelay(1);
    }
}

/* Single editable commissioning map. Preserve original pin layout / levels.
 * HARDWIRED_MANUAL=true only when physical selector separates the control
 * branches; C6-C8 may then be disconnected from DCN or used as monitoring inputs. */
const PUMP_CONFIG_t PUMP_CONFIG = {

    .SENSOR_COUNT= 4, 
    .MOTOR_COUNT=  3,
    .HARDWIRED_MANUAL= false,
    .SELECTOR_MANUAL_PIN= C5, 
    .SELECTOR_AUTO_PIN=  C16,
    .SELECTOR_ACTIVE_LOW= PUMP_BOARD_INPUT_ACTIVE_LOW,
    .ALARM_PIN=C15, 
    .ALARM_ACTIVE_LOW=PUMP_BOARD_ALARM_ACTIVE_LOW,
    .SENSOR={
        {C1,PUMP_BOARD_INPUT_ACTIVE_LOW,2.0f},
        {C2,PUMP_BOARD_INPUT_ACTIVE_LOW,3.0f},
        {C3,PUMP_BOARD_INPUT_ACTIVE_LOW,4.0f},
        {C4,PUMP_BOARD_INPUT_ACTIVE_LOW,5.0f}
    },

    .MOTOR={
        {C9,PUMP_BOARD_RELAY_ACTIVE_LOW,C6,PUMP_BOARD_INPUT_ACTIVE_LOW,2,3.0f},
        {C10,PUMP_BOARD_RELAY_ACTIVE_LOW,C7,PUMP_BOARD_INPUT_ACTIVE_LOW,3,3.5f},
        {C11,PUMP_BOARD_RELAY_ACTIVE_LOW,C8,PUMP_BOARD_INPUT_ACTIVE_LOW,4,4.5f}
    }
};

static bool REMOTE_OVERRIDE[3], REMOTE_DEMAND[3];
static uint64_t REMOTE_UNTIL[3];
static char REMOTE_USER[3][16];

/* Independent hardware gate; not a general TCA output. */
static bool (*PUMP_SafetyOK)(void);
static void (*PUMP_GateOff)(void);
static bool (*PUMP_GateKick)(void);
static void (*PUMP_LCD_Write)(const char lines[4][21]);

uint64_t PUMP_Now(void) {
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
const char * PUMP_SourceText(PUMP_SOURCE_t source) {
    switch (source) {
        case PUMP_FLOAT_ONLY:      return "FLOAT_ONLY";
        case PUMP_ULTRASONIC_ONLY: return "ULTRASONIC_ONLY";
        case PUMP_COMBINED:        return "COMBINED";
        default:                   return "INVALID";
    }
}

const char * PUMP_ModeText(const PUMP_STATUS_t *p){
    if (p->IO_ERROR) return "UNKNOWN";
    if (p->SELECTOR_ERROR) return "SELECTOR_FAULT";
    if (p->OFF || !p->INPUT_READY) return "OFF";
    return p->MANUAL ? (PUMP_CONFIG.HARDWIRED_MANUAL?"MANUAL_HW":"MANUAL") : "AUTO";
}

/* Boot-only mapping. C12-C14 remain reserved by network/system modules. */
static bool PUMP_ClaimPin(uint16_t *used,uint8_t pin) {
    if(pin<1||pin>16)return PUMP_FAIL("Configured TCA channel outside C1-C16");
    uint16_t bit=(uint16_t)(1u<<(pin-1));
    if(*used&bit)return PUMP_FAIL("Duplicate or reserved TCA channel");
    *used|=bit;return true;
}
static bool PUMP_ValidateConfig(void) {

    if(PUMP_CONFIG.SENSOR_COUNT<2||PUMP_CONFIG.SENSOR_COUNT>PUMP_MAX_SENSORS || !PUMP_CONFIG.MOTOR_COUNT||PUMP_CONFIG.MOTOR_COUNT>PUMP_MAX_MOTORS)
        return PUMP_FAIL("Invalid sensor/motor count");
    uint16_t used=(1u<<(C12-1))|(1u<<(C13-1))|(1u<<(C14-1));
    if(!PUMP_ClaimPin(&used,PUMP_CONFIG.SELECTOR_MANUAL_PIN)||
       !PUMP_ClaimPin(&used,PUMP_CONFIG.SELECTOR_AUTO_PIN)||
       !PUMP_ClaimPin(&used,PUMP_CONFIG.ALARM_PIN))return false;
    float prev=0;
    for(int i=0;i<PUMP_CONFIG.SENSOR_COUNT;i++){
        const PUMP_SENSOR_CONFIG_t *s=&PUMP_CONFIG.SENSOR[i];
        if(!PUMP_ClaimPin(&used,s->PIN))return false;
        if(!isfinite(s->LEVEL_FEET)||s->LEVEL_FEET<=prev||s->LEVEL_FEET>ULTRASONIC.MAX_FEET)
            return PUMP_FAIL("Sensor levels must be increasing and in range");
        prev=s->LEVEL_FEET;
    }
    if(!isfinite(ULTRASONIC.MAX_FEET)||!isfinite(ULTRASONIC.HIGH_FEET)||
       !isfinite(ULTRASONIC.CRITICAL_FEET)||ULTRASONIC.HIGH_FEET<prev||
       ULTRASONIC.HIGH_FEET>=ULTRASONIC.CRITICAL_FEET||
       ULTRASONIC.CRITICAL_FEET>ULTRASONIC.MAX_FEET||
       !isfinite(ULTRASONIC.MISMATCH_FEET)||ULTRASONIC.MISMATCH_FEET<0)
        return PUMP_FAIL("Invalid high/critical/max/mismatch thresholds");
    int last_sensor=1;float last_off=0;
    for(int i=0;i<PUMP_CONFIG.MOTOR_COUNT;i++){
        const PUMP_MOTOR_CONFIG_t *m=&PUMP_CONFIG.MOTOR[i];
        if(!PUMP_ClaimPin(&used,m->RELAY_PIN))return false;
        if(m->MANUAL_PIN){if(!PUMP_ClaimPin(&used,m->MANUAL_PIN))return false;}
        else if(!PUMP_CONFIG.HARDWIRED_MANUAL)return PUMP_FAIL("Missing DCN manual switch channel");
        if(m->ON_SENSOR<=last_sensor||m->ON_SENSOR>PUMP_CONFIG.SENSOR_COUNT)
            return PUMP_FAIL("Invalid motor-to-sensor stage mapping");
        float on=PUMP_CONFIG.SENSOR[m->ON_SENSOR-1].LEVEL_FEET;
        if(!isfinite(m->OFF_FEET)||m->OFF_FEET<PUMP_CONFIG.SENSOR[0].LEVEL_FEET||
           m->OFF_FEET>on||(i&&(m->OFF_FEET>=on||m->OFF_FEET<=last_off)))
            return PUMP_FAIL("Invalid motor OFF threshold");
        last_sensor=m->ON_SENSOR;last_off=m->OFF_FEET;
    }
    return PUMP_ULTRASONIC_Validate();
}

static void PUMP_SelectMode(PUMP_STATUS_t *p, bool manual, bool automatic, bool settled){

    p->PHYSICAL_MANUAL=manual;
    p->PHYSICAL_AUTO=automatic;
    p->SELECTOR_ERROR = manual && automatic;
    p->OFF= !settled || p->SELECTOR_ERROR || (!manual && !automatic);
    p->MANUAL= !p->OFF && manual;
     
}

/* --------------------- 1. SIMPLE CONTROL LOGIC --------------------- */
static bool PUMP_SensorError(const PUMP_STATUS_t *p){
    // Every higher wet sensor requires ALL lower sensors wet.
    bool lower_wet=true;
    for(int i=0;i<PUMP_CONFIG.SENSOR_COUNT;i++){
        if(p->SENSOR[i] && !lower_wet)return true;
        lower_wet=lower_wet && p->SENSOR[i];
    }
    return false;
}


static bool PUMP_LevelMismatch(const PUMP_STATUS_t *p){

    if (!p->LEVEL_VALID || !p->FLOAT_READY) {
         return false; }

    for (int i = 0; i < PUMP_CONFIG.SENSOR_COUNT; i++) {
        if (p->SENSOR[i] && p->LEVEL_FEET < ULTRASONIC.LEVEL_FEET[i] - ULTRASONIC.MISMATCH_FEET) {
             return true; }
        if (!p->SENSOR[i] && p->LEVEL_FEET > ULTRASONIC.LEVEL_FEET[i] + ULTRASONIC.MISMATCH_FEET) {
             return true; }
    }
    return false;
}

static void PUMP_AutoControl(const PUMP_STATUS_t *p, bool demand[3]) {

    for(int i=0;i<PUMP_CONFIG.MOTOR_COUNT;i++){
        int s=PUMP_CONFIG.MOTOR[i].ON_SENSOR-1;
        if(p->SOURCE==PUMP_FLOAT_ONLY){
            // Identical to original S1 && S2 (and S3/S4) expressions.
            bool wet=true;
            for(int j=0;j<=s;j++)wet=wet&&p->SENSOR[j];
            demand[i]=wet;
        }else{
            // Original hysteresis: first stage stops strictly below OFF;
            // second and later stages stop at or below OFF.
            float level=p->LEVEL_FEET;
            float on=ULTRASONIC.LEVEL_FEET[s];
            float off=ULTRASONIC.MOTOR_OFF_FEET[i];
            bool combined=p->SOURCE==PUMP_COMBINED;
            if((!combined||p->SENSOR[s])&&level>=on)demand[i]=true;
            else if(i==0?level<off:level<=off)demand[i]=false;
        }
        if(i>0&&!demand[i-1])demand[i]=false;
    }
}

static void PUMP_ManualControl(const PUMP_STATUS_t *p, bool demand[3], bool armed[3]){

    for (int i = 0; i < PUMP_CONFIG.MOTOR_COUNT; i++){
        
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
        return false;
    }
    // LOCAL MANUAL: NO software water-level inhibition. Hardwired
    // independent dry-run/overload/phase-loss/E-stop remain mandatory.
    if (p->MANUAL) return !PUMP_CONFIG.HARDWIRED_MANUAL;

    if (p->LEVEL_TOO_LOW || (p->SOURCE != PUMP_ULTRASONIC_ONLY && !p->FLOAT_READY)){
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

bool PUMP_Alarm(const PUMP_STATUS_t *p) {
    bool float_error = p->SOURCE != PUMP_ULTRASONIC_ONLY && p->SENSOR_ERROR;
    bool ultrasonic_error = p->SOURCE != PUMP_FLOAT_ONLY && !p->LEVEL_VALID;
    return p->SELECTOR_ERROR || p->IO_ERROR || float_error || ultrasonic_error ||
           p->LEVEL_MISMATCH || p->INTERLOCK_ERROR || p->LEVEL_TOO_HIGH ||
           (p->MANUAL && p->LEVEL_TOO_LOW); // warning only in MANUAL
}

const char * PUMP_ErrorText(const PUMP_STATUS_t *p) {
   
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

bool PUMP_SYSTEM_TCALock(void){
    return TCA9555_Lock();
}

void PUMP_SYSTEM_TCAUnlock(void){
    TCA9555_Unlock();
} 

static bool PUMP_PinValid(uint8_t pin,bool output,bool active_low) {
    if(pin<1||pin>16)return PUMP_FAIL("TCA pin out of range");
    const TCA9555_PIN_CONFIG *c=&TCA.PIN[pin-1];
    unsigned mask=1u<<((pin-1)%8);
    unsigned dir=pin<=8?TCA.CONFIG0:TCA.CONFIG1;
    unsigned polarity=pin<=8?TCA.POLARITY0:TCA.POLARITY1;
    if(!c->ENABLED||c->MODE!=(output?PIN_OUTPUT:PIN_INPUT)||
       ((dir&mask)!=0)==output||(polarity&mask)||
       c->INVERT_LOGIC!=active_low||(output&&c->DEFAULT_LEVEL)){
        char msg[96];
        snprintf(msg,sizeof(msg),"C%u direction, polarity, enable or default mismatch",pin);
        return PUMP_FAIL(msg);
    }
    return true;
}
static bool PUMP_CheckPins(void) {
    if(!TCA.INITIALIZED)return PUMP_FAIL("TCA9555 not initialized");
    for(int i=0;i<PUMP_CONFIG.SENSOR_COUNT;i++){
        const PUMP_SENSOR_CONFIG_t *s=&PUMP_CONFIG.SENSOR[i];
        if(!PUMP_PinValid(s->PIN,false,s->ACTIVE_LOW))return false;
    }
    for(int i=0;i<PUMP_CONFIG.MOTOR_COUNT;i++){
        const PUMP_MOTOR_CONFIG_t *m=&PUMP_CONFIG.MOTOR[i];
        if(!PUMP_PinValid(m->RELAY_PIN,true,m->RELAY_ACTIVE_LOW))return false;
        if(m->MANUAL_PIN&&!PUMP_PinValid(m->MANUAL_PIN,false,m->MANUAL_ACTIVE_LOW))return false;
    }
    return PUMP_PinValid(PUMP_CONFIG.SELECTOR_MANUAL_PIN,false,PUMP_CONFIG.SELECTOR_ACTIVE_LOW)&&
           PUMP_PinValid(PUMP_CONFIG.SELECTOR_AUTO_PIN,false,PUMP_CONFIG.SELECTOR_ACTIVE_LOW)&&
           PUMP_PinValid(PUMP_CONFIG.ALARM_PIN,true,PUMP_CONFIG.ALARM_ACTIVE_LOW);
}

/* Nine inputs: C1-C8 plus C16. Selector changes inhibit immediately
 * while contacts settle. Floats are not required to permit MANUAL.
 */
static bool PUMP_ReadInputs(PUMP_STATUS_t *p) {
    // Fixed logical slots, configurable TCA channels. Keep original debounce.
    static bool candidate[9],stable[9],initialized[9];
    static unsigned count[9];
    uint8_t pins[9]={0};
    for(int i=0;i<PUMP_CONFIG.SENSOR_COUNT;i++)pins[i]=PUMP_CONFIG.SENSOR[i].PIN;
    pins[4]=PUMP_CONFIG.SELECTOR_MANUAL_PIN;
    for(int i=0;i<PUMP_CONFIG.MOTOR_COUNT;i++)pins[5+i]=PUMP_CONFIG.MOTOR[i].MANUAL_PIN;
    pins[8]=PUMP_CONFIG.SELECTOR_AUTO_PIN;
    bool raw[9]={0};
    if(!PUMP_CheckPins())return false;
    if(TCA9555_ReadInputs()!=ESP_OK)return PUMP_FAIL("TCA input read failed");
    p->INPUT_READY=true;p->FLOAT_READY=true;
    for(int i=0;i<9;i++){
        if(!pins[i])continue;
        raw[i]=TCA9555_READ_INPUT_PIN(pins[i]);
        if(raw[i]!=candidate[i]){candidate[i]=raw[i];count[i]=1;}
        else if(count[i]<PUMP_DEBOUNCE_SAMPLES)count[i]++;
        if(count[i]>=PUMP_DEBOUNCE_SAMPLES){stable[i]=candidate[i];initialized[i]=true;}
        if(i<4&&!initialized[i])p->FLOAT_READY=false;
        if(i>=4&&!initialized[i])p->INPUT_READY=false;
    }
    memcpy(p->SENSOR,stable,sizeof(p->SENSOR));
    for(int i=0;i<PUMP_CONFIG.MOTOR_COUNT;i++)p->SWITCH[i]=stable[5+i];
    bool settled=p->INPUT_READY&&count[4]>=PUMP_DEBOUNCE_SAMPLES&&
        count[8]>=PUMP_DEBOUNCE_SAMPLES&&raw[4]==stable[4]&&raw[8]==stable[8];
    PUMP_SelectMode(p,raw[4],raw[8],settled);
    return true;
}

/* Readback is the expander pin, not the contactor auxiliary contact. */
static bool PUMP_VerifyMotors(const bool motor[3]){

    for (int i = 0; i < PUMP_CONFIG.MOTOR_COUNT; i++) {
        if (TCA9555_READ_INPUT_PIN(PUMP_CONFIG.MOTOR[i].RELAY_PIN) != motor[i]) return PUMP_FAIL("Motor relay readback mismatch");
    }
    return true;
}

static bool PUMP_WriteOutputs(PUMP_STATUS_t *p, const bool next[3], bool first) {
    // Stop in reverse order, start in forward order.
    for (int i = PUMP_CONFIG.MOTOR_COUNT-1; i >= 0; i--) {
        if (!next[i] && (first || p->MOTOR[i])) {
            if (TCA9555_WITE_OUTPUT(PUMP_CONFIG.MOTOR[i].RELAY_PIN, false) != ESP_OK) return PUMP_FAIL("TCA relay or alarm write failed");
        }
    }
    for (int i = 0; i < PUMP_CONFIG.MOTOR_COUNT; i++) {
        if (next[i] && !p->MOTOR[i]) {
            if (TCA9555_WITE_OUTPUT(PUMP_CONFIG.MOTOR[i].RELAY_PIN, true) != ESP_OK) return PUMP_FAIL("TCA relay or alarm write failed");
        }
    }

    // The pump module controls ONLY the alarm LED/relay (C15).
    bool alarm = PUMP_Alarm(p);
    static bool previous_alarm;
    if (first || alarm != previous_alarm) {
        if (TCA9555_WITE_OUTPUT(PUMP_CONFIG.ALARM_PIN, alarm) != ESP_OK) return PUMP_FAIL("TCA relay or alarm write failed");
        previous_alarm = alarm;
    }

    if (TCA9555_ReadInputs() != ESP_OK) return PUMP_FAIL("TCA output readback failed");
    if (!PUMP_VerifyMotors(next)) return false;

    memcpy(p->MOTOR, next, sizeof(p->MOTOR));
    p->OUTPUT_KNOWN = true;
    return true;
}

static void PUMP_IOError(PUMP_STATUS_t *p, bool tca_locked) {
    PUMP_Disable();             // Independent of the failed I2C bus.
    PUMP_FAIL("TCA I/O error; DCN relay control latched OFF");
    p->IO_ERROR = true;         // Latched until reboot.
    p->OUTPUT_KNOWN = false;     // Never claim successful stop on bus error.
    p->INPUT_READY = false;
    p->OFF = true;
    p->MANUAL = false;
    memset(p->MOTOR, 0, sizeof(p->MOTOR));

    // Best effort: all relays OFF and alarm ON.
    if (tca_locked && PUMP_CheckPins()) {
        for (int i = PUMP_CONFIG.MOTOR_COUNT-1; i >= 0; i--) {
            if(TCA9555_WITE_OUTPUT(PUMP_CONFIG.MOTOR[i].RELAY_PIN, false)!=ESP_OK)PUMP_FAIL("Best-effort relay OFF failed");
        }
        if(TCA9555_WITE_OUTPUT(PUMP_CONFIG.ALARM_PIN, true)!=ESP_OK)PUMP_FAIL("Best-effort alarm ON failed");
    }
}

/* -------------------- 3. ACTIVITY / RUN / DAILY REPORTS ------------------- */
static void PUMP_Display(const PUMP_STATUS_t *p, bool log_error, const PUMP_ENERGY_t *meter) {
    if (!PUMP_LCD_Write) return;

    char lines[4][21];
    if (p->LEVEL_VALID) {
        snprintf(lines[0], 21, "%s  %5.2f ft", PUMP_ModeText(p),p->LEVEL_FEET);
    } else {
        snprintf(lines[0], 21, "%s  LEVEL:---", PUMP_ModeText(p));
    }
    lines[1][0]=0;
    for(int i=0;i<PUMP_CONFIG.SENSOR_COUNT;i++){
        size_t n=strlen(lines[1]);
        snprintf(lines[1]+n,21-n,"%sS%d:%d",i?" ":"",i+1,p->SENSOR[i]);
    }
    if (PUMP_CONFIG.HARDWIRED_MANUAL && p->MANUAL) {
        snprintf(lines[2],21,"EXT MOTOR: UNKNOWN");
    } else if (p->OUTPUT_KNOWN) {
        lines[2][0]=0;
        for(int i=0;i<PUMP_CONFIG.MOTOR_COUNT;i++){
            size_t n=strlen(lines[2]);
            snprintf(lines[2]+n,21-n,"%sR%d:%d",i?" ":"",i+1,p->MOTOR[i]);
        }
    } else {
        snprintf(lines[2], 21, "OUTPUT UNKNOWN");
    }
    const char *message = log_error && !PUMP_Alarm(p) ?"SD LOG ERROR":PUMP_ErrorText(p);
    if(PUMP_CONFIG.HARDWIRED_MANUAL && p->MANUAL) message="EXTERNAL CONTROL";
    else if(!PUMP_ENABLE_MOTORS && !p->IO_ERROR&& !p->SELECTOR_ERROR) message="COMMISSIONING LOCK";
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
static void PUMP_LCDTask(void *arg) {
    (void)arg;
    while(1) {
        xSemaphoreTake(PUMP_LOCK,portMAX_DELAY);
        PUMP_STATUS_t snapshot= PUMP_STATUS;
        bool log_error= PUMP_LOG_ERRORS !=0 || PUMP_BOARD_ErrorDrops()!=0 || PUMP_BOARD_ErrorSDOffline();
        PUMP_ENERGY_t meter = PUMP_ENERGY;
        xSemaphoreGive(PUMP_LOCK);
        PUMP_Display(&snapshot,log_error,&meter);
        vTaskDelay(pdMS_TO_TICKS(500));
    }
}

/* --------------------- 4. MAIN PUMP LOOP --------------------------- */

static void PUMP_ControlTask(void *arg) {

    (void)arg;
    PUMP_WaitForStartup();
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
                PUMP_FAIL("TCA mutex unavailable");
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
        // HARDWIRED_MANUAL: PUMP_Allowed is false; DCN never energizes relays.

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

        for (int i = PUMP_CONFIG.MOTOR_COUNT-1; i >= 0; i--) {
            if (!demand[i] && next[i]) {
                next[i] = false;
                last_stop[i] = now;
            }
        }

        // 6. Start one motor at a time, respecting restart intervals.
         for (int i = 0; i < PUMP_CONFIG.MOTOR_COUNT; i++) {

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
                PUMP_FAIL("TCA mutex unavailable");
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
            snprintf(msg,sizeof(msg),"Sensors=%u Motors=%u Source=%s Manual=%s",
                     PUMP_CONFIG.SENSOR_COUNT,PUMP_CONFIG.MOTOR_COUNT,PUMP_SourceText(p.SOURCE),
                     PUMP_CONFIG.HARDWIRED_MANUAL?"HARDWIRED":"DCN");
            PUMP_Event(&p,"CONFIG_ACTIVE","SYSTEM",msg,0,0,0);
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

    if (PUMP_STARTED) PUMP_RETURN_ERROR(ESP_ERR_INVALID_STATE,"Pump already running");

    PUMP_SafetyOK = safety_ok;
    PUMP_GateOff =  gate_off;
    PUMP_GateKick = gate_kick;
    PUMP_LCD_Write = lcd;
    PUMP_Disable();

    PUMP_ULTRASONIC_Defaults();
    PUMP_SOURCE=PUMP_FLOAT_ONLY;
    nvs_handle_t settings;
    if(PUMP_RESTORE_SOURCE_ON_BOOT && nvs_open("PUMP_CFG",NVS_READONLY,&settings)==ESP_OK){
        uint8_t source;
        if(nvs_get_u8(settings,"SOURCE",&source)==ESP_OK&&source<=PUMP_COMBINED)
            PUMP_SOURCE=(PUMP_SOURCE_t)source;
        nvs_close(settings);
    }
    if (!PUMP_ValidateConfig()) PUMP_RETURN_ERROR(ESP_ERR_INVALID_ARG,"Invalid pump configuration");

    PUMP_LOCK = xSemaphoreCreateMutex();

    if (!PUMP_LOCK || !PUMP_LogInit()) {
        ESP_LOGE("PUMP_SYSTEM_Start", "Failed to create mutex or queue");
        if (PUMP_LOCK) vSemaphoreDelete(PUMP_LOCK);
        PUMP_LogDeinit();
        PUMP_RETURN_ERROR(ESP_ERR_NO_MEM,"Pump startup allocation failed");
    }

    PUMP_STATUS.SOURCE = PUMP_SOURCE;
    PUMP_STATUS.OFF = true;
    TaskHandle_t logger = NULL;
    if (xTaskCreate(PUMP_LogTask, "PUMP_LOG", 6144, NULL, 2, &logger) != pdPASS) {
        ESP_LOGE("PUMP_SYSTEM_Start", "Failed to create log task");
        PUMP_LogDeinit();
        vSemaphoreDelete(PUMP_LOCK);
        PUMP_RETURN_ERROR(ESP_ERR_NO_MEM,"Pump startup allocation failed");
    }

    if (xTaskCreate(PUMP_ControlTask, "PUMP_CONTROL", 6144, NULL, 5, NULL) != pdPASS) {
        PUMP_STARTED=false;
        vTaskDelete(logger);
        ESP_LOGE("PUMP_SYSTEM_Start", "Failed to create control task");
        PUMP_LogDeinit();
        vSemaphoreDelete(PUMP_LOCK);
        PUMP_RETURN_ERROR(ESP_ERR_NO_MEM,"Pump startup allocation failed");
    }

    xSemaphoreTake(PUMP_LOCK,portMAX_DELAY);
    PUMP_STARTED=true;
    xSemaphoreGive(PUMP_LOCK);
    if(PUMP_LCD_Write && xTaskCreate(PUMP_LCDTask,"PUMP_LCD",4096,NULL,2,NULL)!=pdPASS){
        PUMP_FAIL("LCD task creation failed");
        PUMP_ACTIVITY_LOG("LCD_INIT_FAILED","SYSTEM","LCD display task creation failed");
        }
    return ESP_OK;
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
    cJSON_AddStringToObject(root, "PHYSICAL_MODE", p.IO_ERROR?"UNKNOWN":PUMP_ModeText(&p));
    cJSON_AddBoolToObject(root,"HARDWIRED_MANUAL_CONFIGURED",PUMP_CONFIG.HARDWIRED_MANUAL);
    cJSON_AddStringToObject(root,"MOTOR_STATUS_BASIS","DCN_RELAY_COMMAND_ONLY");
    cJSON_AddNumberToObject(root,"SENSOR_COUNT",PUMP_CONFIG.SENSOR_COUNT);
    cJSON_AddNumberToObject(root,"MOTOR_COUNT",PUMP_CONFIG.MOTOR_COUNT);
    cJSON_AddNumberToObject(root,"ERROR_LOG_DROPS",PUMP_BOARD_ErrorDrops());
    cJSON_AddBoolToObject(root,"ERROR_LOG_SD_OFFLINE",PUMP_BOARD_ErrorSDOffline());
    cJSON_AddBoolToObject(root,"SELECTOR_MANUAL_CONTACT",p.PHYSICAL_MANUAL);
    cJSON_AddBoolToObject(root,"SELECTOR_AUTO_CONTACT",p.PHYSICAL_AUTO);
    cJSON_AddBoolToObject(root,"SELECTOR_ERROR",p.SELECTOR_ERROR);
    cJSON_AddBoolToObject(root,"REMOTE_ACTIVE",p.REMOTE);
    cJSON_AddBoolToObject(root, "SYSTEM_ENABLED", PUMP_ENABLE_MOTORS);
    cJSON_AddBoolToObject(root,"DCN_MANUAL_CONTROL_ENABLED",!PUMP_CONFIG.HARDWIRED_MANUAL);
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

    const char *sensor_keys[]={"S1","S2","S3","S4"};
    const char *switch_keys[]={"M1_SWITCH","M2_SWITCH","M3_SWITCH"};
    for(int i=0;i<PUMP_MAX_SENSORS;i++){
        if(i<PUMP_CONFIG.SENSOR_COUNT&&p.FLOAT_READY&&!p.IO_ERROR)cJSON_AddBoolToObject(root,sensor_keys[i],p.SENSOR[i]);
        else cJSON_AddNullToObject(root,sensor_keys[i]);
    }
    for(int i=0;i<PUMP_MAX_MOTORS;i++){
        if(i<PUMP_CONFIG.MOTOR_COUNT&&PUMP_CONFIG.MOTOR[i].MANUAL_PIN&&p.INPUT_READY&&!p.IO_ERROR)
            cJSON_AddBoolToObject(root,switch_keys[i],p.SWITCH[i]);
        else cJSON_AddNullToObject(root,switch_keys[i]);
    }

    const char *motor_keys[] = {"M1_RELAY", "M2_RELAY", "M3_RELAY"};
    for (int i = 0; i < PUMP_MAX_MOTORS; i++) {
        if (i<PUMP_CONFIG.MOTOR_COUNT && p.OUTPUT_KNOWN) {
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
    bool fresh = meter.configured && meter.valid && PUMP_Now() >= meter.sample_ms && PUMP_Now() - meter.sample_ms <= PUMP_ENERGY_MAX_AGE_MS;
    cJSON_AddBoolToObject(root, "METER_FRESH", fresh);
    cJSON_AddStringToObject(root, "METER_ID", meter.id);
    const char *meter_keys[] = {"V_AVG_V","I_REPORTED_A","TOTAL_KW","TOTAL_KWH","PF"};
    double meter_values[] = {meter.voltage_v,meter.current_a,meter.power_kw,meter.energy_kwh,meter.pf};
    for (int i=0;i<5;i++){
        if (fresh && isfinite(meter_values[i])) cJSON_AddNumberToObject(root,meter_keys[i],meter_values[i]);
        else cJSON_AddNullToObject(root,meter_keys[i]);
    }
    return root;
}

/* --------------------- 6. HTTP HANDLERS ---------------------------- */

static esp_err_t PUMP_STATUS_HANDLER(httpd_req_t *req) {
    AUTH_CONTEXT_t ctx;

    if (JWT_AUTHORIZE_PERMISSION(req, PERM_VIEW_DEVICE, &ctx) != ESP_OK){
        PUMP_FAIL("Status authorization rejected");
        PUMP_ACTIVITY_LOG("REMOTE_DENIED","UNKNOWN","GET /PUMP_STATUS rejected");
        return ESP_OK;
    }
    AUTH_SET_RESPONSE_HEADERS(req);
    cJSON *root = PUMP_SYSTEM_StatusJSON();
    char *json = root ? cJSON_PrintUnformatted(root) : NULL;
    cJSON_Delete(root);
    if (!json) return PUMP_HTTP_ERROR(req, HTTPD_500_INTERNAL_SERVER_ERROR, "JSON error");

    httpd_resp_set_type(req, "application/json");
    esp_err_t ret = httpd_resp_sendstr(req, json);
    if (json){ cJSON_free(json); json = NULL;}
    return ret;
}

/* POST /PUMP_MOTOR {"MOTOR":1,"ON":true}
 * Manual selector only, authenticated and explicit command. ON lease 5 min;
 * remote OFF stays OFF until local toggle movement or explicit new command.
 */
static esp_err_t PUMP_MOTOR_HANDLER(httpd_req_t *req) {
  
    AUTH_CONTEXT_t ctx;
    if (JWT_AUTHORIZE_PERMISSION(req,PERM_CONTROL_DEVICE,&ctx)!=ESP_OK){
        PUMP_FAIL("Motor command authorization rejected");
        PUMP_ACTIVITY_LOG("REMOTE_DENIED","UNKNOWN","Motor request authorization failed");
        return ESP_OK;
    }

    AUTH_SET_RESPONSE_HEADERS(req);

    if (PUMP_CONFIG.HARDWIRED_MANUAL || !PUMP_ENABLE_REMOTE_MOTOR || !PUMP_STARTED){
        PUMP_ACTIVITY_LOG("REMOTE_DENIED",ctx.USER_ID,"Remote motor control disabled");
        return PUMP_HTTP_ERROR(req,HTTPD_400_BAD_REQUEST,"Remote control disabled");
    }
    char buffer[96];
    if (!req->content_len || req->content_len>=sizeof(buffer)) {
        PUMP_ACTIVITY_LOG("REMOTE_DENIED",ctx.USER_ID,"Invalid motor request body size");
        return PUMP_HTTP_ERROR(req,HTTPD_400_BAD_REQUEST,"Invalid body");
    }
    size_t nread=0;
    while (nread<req->content_len) {
        int n=httpd_req_recv(req,buffer+nread,req->content_len-nread);
        if (n<=0) {
            PUMP_ACTIVITY_LOG("REMOTE_DENIED",ctx.USER_ID,"Motor request receive failed");
            return PUMP_HTTP_ERROR(req,HTTPD_400_BAD_REQUEST,"Receive failed");
        }
        nread+=n;
    }
    if (memchr(buffer,0,nread)) {
        PUMP_ACTIVITY_LOG("REMOTE_DENIED",ctx.USER_ID,"Invalid motor request body");
        return PUMP_HTTP_ERROR(req,HTTPD_400_BAD_REQUEST,"Invalid body");
    }
    buffer[nread]=0;
    cJSON *j=cJSON_ParseWithOpts(buffer,NULL,true);
    cJSON *m=j?cJSON_GetObjectItemCaseSensitive(j,"MOTOR"):NULL;
    cJSON *on=j?cJSON_GetObjectItemCaseSensitive(j,"ON"):NULL;
    bool valid=cJSON_IsObject(j)&&cJSON_IsNumber(m)&&cJSON_IsBool(on)&&
               m->valuedouble>=1&&m->valuedouble<=PUMP_CONFIG.MOTOR_COUNT&&floor(m->valuedouble)==m->valuedouble&&
               j->child&&j->child->next&&!j->child->next->next&&m!=on;
    if (!valid) {
        cJSON_Delete(j);
        PUMP_ACTIVITY_LOG("REMOTE_DENIED",ctx.USER_ID,"Invalid motor command");
        return PUMP_HTTP_ERROR(req,HTTPD_400_BAD_REQUEST,"Use configured MOTOR number and ON boolean");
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
    if (!accepted) return PUMP_HTTP_ERROR(req,HTTPD_400_BAD_REQUEST,"Physical MANUAL and safe inputs required");
    httpd_resp_set_type(req,"application/json");
    return httpd_resp_sendstr(req,"{\"ACCEPTED\":true,\"STATE\":\"PENDING\"}");
}

/* GET /PUMP_CONFIG; POST {"SOURCE":"FLOAT_ONLY"}: persisted for next boot.
 * Source changes require physical OFF. No live source switching/restart. */
static esp_err_t PUMP_CONFIG_HANDLER(httpd_req_t *req){

    AUTH_CONTEXT_t ctx;
    if(JWT_AUTHORIZE_PERMISSION(req,req->method==HTTP_GET?PERM_VIEW_DEVICE:PERM_SYSTEM_CONFIGURATION,&ctx)!=ESP_OK)
    {PUMP_FAIL("Pump config authorization rejected");return ESP_OK;}
    AUTH_SET_RESPONSE_HEADERS(req);
    if(!PUMP_STARTED)return PUMP_HTTP_ERROR(req,HTTPD_500_INTERNAL_SERVER_ERROR,"Pump not started");
    uint8_t source=PUMP_SOURCE;
    if(req->method==HTTP_POST){

        char data[96];size_t got=0;
        if(!req->content_len||req->content_len>=sizeof(data))return PUMP_HTTP_ERROR(req,HTTPD_400_BAD_REQUEST,"Invalid body");
        while(got<req->content_len){int r=httpd_req_recv(req,data+got,req->content_len-got);if(r<=0) PUMP_RETURN_ERROR(ESP_FAIL,"HTTP request receive failed");got+=r;}
        if(memchr(data,0,got))return PUMP_HTTP_ERROR(req,HTTPD_400_BAD_REQUEST,"Invalid body");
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
        if(!valid)return PUMP_HTTP_ERROR(req,HTTPD_400_BAD_REQUEST,"Invalid source");
        xSemaphoreTake(PUMP_LOCK,portMAX_DELAY);
        bool off=PUMP_STATUS.INPUT_READY&&PUMP_STATUS.OFF&&!PUMP_STATUS.SELECTOR_ERROR&&
                 !PUMP_STATUS.PHYSICAL_MANUAL&&!PUMP_STATUS.PHYSICAL_AUTO&&
                 PUMP_STATUS.OUTPUT_KNOWN&&!PUMP_STATUS.MOTOR[0]&&!PUMP_STATUS.MOTOR[1]&&!PUMP_STATUS.MOTOR[2];
        xSemaphoreGive(PUMP_LOCK);
        if(!off)return PUMP_HTTP_ERROR(req,HTTPD_400_BAD_REQUEST,"Physical OFF required");
        nvs_handle_t h;
        esp_err_t r = nvs_open("PUMP_CFG",NVS_READWRITE,&h);
        if(r==ESP_OK){
        r=nvs_set_u8(h,"SOURCE",source);
        if(r==ESP_OK){r=nvs_commit(h);nvs_close(h);}
        }
        if(r!=ESP_OK)return PUMP_HTTP_ERROR(req,HTTPD_500_INTERNAL_SERVER_ERROR,"NVS commit failed");
        PUMP_ACTIVITY_LOG("CONFIG_CHANGE",ctx.USER_ID,"Pump control source preference stored in NVS");
    }else{
        nvs_handle_t h;if(nvs_open("PUMP_CFG",NVS_READONLY,&h)==ESP_OK){
        uint8_t v;if(nvs_get_u8(h,"SOURCE",&v)==ESP_OK&&v<=PUMP_COMBINED)source=v;nvs_close(h);}
    }

    cJSON *root=cJSON_CreateObject();
    if(!root)return PUMP_HTTP_ERROR(req,HTTPD_500_INTERNAL_SERVER_ERROR,"Config JSON allocation failed");

    cJSON_AddStringToObject(root,"ACTIVE_SOURCE",PUMP_SourceText(PUMP_SOURCE));
    cJSON_AddStringToObject(root,"NEXT_BOOT_SOURCE",PUMP_SourceText(PUMP_RESTORE_SOURCE_ON_BOOT?(PUMP_SOURCE_t)source:PUMP_FLOAT_ONLY));
    cJSON_AddStringToObject(root,"SAVED_SOURCE",PUMP_SourceText((PUMP_SOURCE_t)source));
    cJSON_AddBoolToObject(root,"RESTORE_SOURCE_ON_BOOT",PUMP_RESTORE_SOURCE_ON_BOOT);
    cJSON_AddNumberToObject(root,"SENSOR_COUNT",PUMP_CONFIG.SENSOR_COUNT);
    cJSON_AddNumberToObject(root,"MOTOR_COUNT",PUMP_CONFIG.MOTOR_COUNT);
    cJSON_AddBoolToObject(root,"HARDWIRED_MANUAL",PUMP_CONFIG.HARDWIRED_MANUAL);
    cJSON_AddNumberToObject(root,"SELECTOR_MANUAL_PIN",PUMP_CONFIG.SELECTOR_MANUAL_PIN);
    cJSON_AddNumberToObject(root,"SELECTOR_AUTO_PIN",PUMP_CONFIG.SELECTOR_AUTO_PIN);
    cJSON_AddNumberToObject(root,"ALARM_PIN",PUMP_CONFIG.ALARM_PIN);
    cJSON *sensors=cJSON_AddArrayToObject(root,"SENSORS");
    cJSON *motors=cJSON_AddArrayToObject(root,"MOTORS");
    cJSON *levels=cJSON_AddArrayToObject(root,"FLOAT_FEET");
    cJSON *on=cJSON_AddArrayToObject(root,"ON_FEET");
    cJSON *off=cJSON_AddArrayToObject(root,"ULTRASONIC_OFF_FEET");

    for(int i=0;i<PUMP_CONFIG.SENSOR_COUNT;i++){
        const PUMP_SENSOR_CONFIG_t *s=&PUMP_CONFIG.SENSOR[i];
        cJSON *o=cJSON_CreateObject();
        cJSON_AddNumberToObject(o,"PIN",s->PIN);
        cJSON_AddBoolToObject(o,"ACTIVE_LOW",s->ACTIVE_LOW);
        cJSON_AddNumberToObject(o,"LEVEL_FEET",s->LEVEL_FEET);
        cJSON_AddItemToArray(sensors,o);
        cJSON_AddItemToArray(levels,cJSON_CreateNumber(s->LEVEL_FEET));
    }
    for(int i=0;i<PUMP_CONFIG.MOTOR_COUNT;i++){
        const PUMP_MOTOR_CONFIG_t *m=&PUMP_CONFIG.MOTOR[i];
        cJSON *o=cJSON_CreateObject();
        cJSON_AddNumberToObject(o,"RELAY_PIN",m->RELAY_PIN);
        cJSON_AddBoolToObject(o,"RELAY_ACTIVE_LOW",m->RELAY_ACTIVE_LOW);
        cJSON_AddNumberToObject(o,"MANUAL_PIN",m->MANUAL_PIN);
        cJSON_AddBoolToObject(o,"MANUAL_ACTIVE_LOW",m->MANUAL_ACTIVE_LOW);
        cJSON_AddNumberToObject(o,"ON_SENSOR",m->ON_SENSOR);
        cJSON_AddNumberToObject(o,"OFF_FEET",m->OFF_FEET);
        cJSON_AddItemToArray(motors,o);
        cJSON_AddItemToArray(on,cJSON_CreateNumber(PUMP_CONFIG.SENSOR[m->ON_SENSOR-1].LEVEL_FEET));
        cJSON_AddItemToArray(off,cJSON_CreateNumber(m->OFF_FEET));
    }
    char *json=cJSON_PrintUnformatted(root);
    cJSON_Delete(root);
    if(!json)return PUMP_HTTP_ERROR(req,HTTPD_500_INTERNAL_SERVER_ERROR,"Config JSON serialization failed");
    httpd_resp_set_type(req,"application/json");
    esp_err_t result=httpd_resp_sendstr(req,json);
    cJSON_free(json);return result;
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
        {.uri = "/PUMP_DAILY", .method = HTTP_OPTIONS, .handler = AUTH_CORS_PREFLIGHT_HANDLER},
        {.uri = "/PUMP_ERROR_LOG", .method = HTTP_GET, .handler = PUMP_LOG_HANDLER},
        {.uri = "/PUMP_ERROR_LOG", .method = HTTP_OPTIONS, .handler = AUTH_CORS_PREFLIGHT_HANDLER}
    };

    for (size_t i = 0; i < sizeof(uri) / sizeof(uri[0]); i++) {
        esp_err_t ret = httpd_register_uri_handler(server, &uri[i]);
        if (ret != ESP_OK) {
            while (i > 0) {
                i--;
                httpd_unregister_uri_handler(server, uri[i].uri, uri[i].method);
            }
            PUMP_RETURN_ERROR(ret,"Pump HTTP route registration failed");
        }
    }
    return ESP_OK;
}

