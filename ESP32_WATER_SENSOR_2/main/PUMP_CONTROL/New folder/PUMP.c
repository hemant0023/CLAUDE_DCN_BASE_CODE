/*
 * PUMP_CONTROL.c — Smart Tea Garden Dewatering / DCN SLAVE application
 * One translation unit: no new PUMP_CONTROL.h, PUMP_SYSTEM.c or PUMP_HTTP.c.
 * 
 * Reuses the existing TCA9555_GPIO_EXT, SD_CARD and USERS_AUTH_API modules.
 *
 * INTEGRATION (original source files are not changed):
 * 1. Add "PUMP_CONTROL.c" to main/CMakeLists.txt SRCS; remove other pump kit translation units if you installed the earlier kit.
 * 2. Your TCA9555_DefaultConfig() must configure C1-C8 as enabled PIN_INPUT,
 *    C9-C15 as enabled PIN_OUTPUT, DEFAULT_LEVEL=0 for outputs, INVERT_LOGIC
 *    to suit hardware. Disable hardware polarity inversion (POLARITY0/1=0).
 *    C16 remains yours/reserved. Logical 1 = wet/ON; C5 0=AUTO, 1=MANUAL.
 *    The pump task must exclusively own TCA reads/writes; do not start
 *    legacy TCA9555_Task or other output writers/readers concurrently.
 *    Use your normal TCA default+init sequence with the motor gate OFF.
 *    IMPORTANT: ensure your driver's initialization preloads OFF latches
 *    before setting output directions; use external bias and a hardwired
 *    fail-safe inhibit even during boot/reset/brownout.
 * 3. After NVS, I2C, TCA and SD startup, call PUMP_SYSTEM_Start once.
 *    Public declarations to copy to the calling C file (no new header):
 *       extern esp_err_t PUMP_SYSTEM_Start(bool (*)(void), void (*)(void), bool (*)(void), void (*)(const char [4][21]));
 *      extern void PUMP_SYSTEM_LevelUpdate(float feet, bool valid);
 *      extern void PUMP_SYSTEM_NetworkUpdate(bool ap, bool uplink);
 *          extern cJSON *PUMP_SYSTEM_StatusJSON(void);
 *      extern esp_err_t PUMP_HTTP_Register(httpd_handle_t server);
 *    PUMP_SYSTEM_Start(NULL,NULL,NULL,NULL) = safe monitor-only bench mode.
 *    For real pumps bind actual independent hardware safety inputs,
 *    synchronous gate-disable and external retriggerable watchdog-kick.
 *    These callbacks must be nonblocking, safe at reset, not use TCA/I2C,
 *    and must not simply hold an ordinary GPIO high. No callbacks = no motors.
 *    LCD callback is optional and runs in a separate task; if sharing I2C,
 *    the underlying bus driver must serialize transactions across devices.
 *    Feed actual calibrated water depth (feet, not distance from sensor)
 *    via LevelUpdate; update at least once per second. Invalid = false.
 *    NetworkUpdate receives actual AP active and GSM/WiFi uplink status.
 * 4. Register PUMP_HTTP_Register(server) after server creation. Increase
 *    max_uri_handlers by 9 if necessary. Existing auth protects all methods.
 *    GET /PUMP_CONFIG then POST the complete edited config. SYSTEM_ENABLED
 *    defaults to 0; REMOTE_MODE_ENABLE defaults to 0. Saved NVS config v2
 *    only takes effect after a controlled reboot under service inhibit.
 *    No remote direct relay start; manual uses C6-C8 exclusively.
 *    POST /PUMP_MODE {"MODE":"AUTO","LEASE_MS":60000} (when enabled).
 *    GET /PUMP_STATUS and GET /PUMP_LOG (latest complete CSV records).
 * 5. Existing slave/energy scanning stays separate; add status JSON:
 *    cJSON *pump=PUMP_SYSTEM_StatusJSON();
 *    if(pump)cJSON_AddItemToObject(root,"LOCAL_WATER_LEVEL",pump);
 *    Insert beside energy data in existing LIVE_DATA_CONVERT_JSON path,
 *    not inside the energy meter driver. Pump does not claim RS485/UART.
 *
 * Safety: software is not a safety-rated controller. Independent motor
 * overload, short-circuit, phase-loss, dry-run/low-level protection,
 * E-stop, watchdog gate and correctly rated contactors are REQUIRED.
 * No contactor auxiliary inputs in the allocated eight inputs; relay
 * command state/runtime does not prove pump rotation or energy usage.
 * SD stores boot-relative command runtime, epoch (RTC dependent), mode,
 * wet bits, commands, alarms, actor; 30-second samples + state changes.
 * Log overflow/error increments LOG_DROPPED; does not stall motor control.
 * No WiFi/GSM, ultrasonic model, or LCD hardware pins are invented.
 * Default COMBINED mode: S1/S2/S3/S4=2/3/4/5 ft; start at 3/4/5 ft,
 * stop below 3, at/below 3.5, at/below 4.5 ft. FLOAT_ONLY cannot implement
 * half-foot stops using these four physical switches. Comparators:
 * 0 >, 1 >=, 2 <, 3 <=. Source: 0 float, 1 ultrasound, 2 combined.
 * Auto recovery after healthy level restored is subject to min-off/stagger.
 * Manual rearm requires OFF then ON after mode/start/fault.
 * I2C failure latches until service reboot. Alarm on C15 is best-effort
 * when the bus fails; watchdog gate must independently remove permission.
 *
 * Host test build can define PUMP_CONTROL_HOST_TEST to include logic only.
 */

// These are three-element Boolean arrays.
// Index	demand	manual_armed
// 0	Motor 1 requested	Motor 1 manual switch permitted
// 1	Motor 2 requested	Motor 2 manual switch permitted
// 2	Motor 3 requested	Motor 3 manual switch permitted
// Important: demand does not mean that the motor has started. It means that the control logic wants that motor to start.

// The manual_armed variable prevents an unexpected restart when a manual switch has already been left ON during system boot or a fault.
/* ================= 1. CONFIGURATION & STATE ================= */
#include <stdbool.h>
#include <stdint.h>

#define MAX_LEVEL_SENSORS 4
#define MAX_PUMP_MOTORS 3
#define PUMP_CONFIG_VERSION 2u




typedef enum { PUMP_FLOAT_ONLY, PUMP_ULTRASONIC_ONLY, PUMP_COMBINED } PUMP_SOURCE_t;
typedef enum { PUMP_AUTO, PUMP_MANUAL } PUMP_MODE_t;
typedef enum { PUMP_GT, PUMP_GE, PUMP_LT, PUMP_LE } PUMP_COMPARE_t;

typedef enum { PUMP_OFF, PUMP_START_PENDING, PUMP_RUNNING, PUMP_COOLDOWN, PUMP_FAULT } PUMP_STATE_t;
enum { PUMP_ALARM_SEQUENCE=1u, PUMP_ALARM_ULTRASONIC=2u, PUMP_ALARM_MISMATCH=4u,
       PUMP_ALARM_LOW=8u, PUMP_ALARM_HIGH=16u, PUMP_ALARM_IO=32u,
       PUMP_ALARM_INTERLOCK=64u, PUMP_ALARM_CONFIG=128u, PUMP_ALARM_CRITICAL=256u };

typedef struct {
    uint8_t ENABLED, START_SENSOR, STOP_SENSOR; /* zero-based C1..C4 */
    uint8_t ON_OP, OFF_OP;
    float ON_FEET, OFF_FEET;
    uint32_t START_MS, STOP_MS, MIN_OFF_MS;
} PUMP_MOTOR_CONFIG_t;

typedef struct {
    uint32_t VERSION;
    uint8_t SYSTEM_ENABLED, SENSOR_MASK;
    uint8_t LOW_SENSOR, CONTROL_SOURCE, REMOTE_MODE_ENABLE;
    float LEVEL_FEET[4], HIGH_FEET, CRITICAL_FEET, MAX_FEET, MISMATCH_FEET;
    uint32_t DEBOUNCE_MS[8], FAULT_CONFIRM_MS, ULTRASONIC_TIMEOUT_MS, START_STAGGER_MS;
    PUMP_MOTOR_CONFIG_t MOTOR[3];
} PUMP_CONFIG_t;

typedef struct {
    uint64_t  NOW_MS;
    uint8_t   RAW_INPUT;
    bool      IO_OK, SAFETY_OK;
    bool      ULTRASONIC_VALID;
    float     ULTRASONIC_FEET;
    uint64_t  ULTRASONIC_MS;
} PUMP_INPUT_t;

typedef struct {
    uint8_t RAW_INPUT, NORMALIZED, DEBOUNCED, READY_MASK, VALIDATED, MANUAL_ARMED;
    uint8_t REQUEST_MASK, RELAY_MASK, MANUAL_MASK;
    bool IO_OK, SEQUENCE_VALID, LEVEL_VALID, REMOTE_ACTIVE;
    PUMP_MODE_t PHYSICAL_MODE, MODE;
    float LEVEL_FEET;
    uint32_t ALARMS;
    PUMP_STATE_t MOTOR_STATE[3];
    uint64_t RUN_MS[3];
} PUMP_STATUS_t;

typedef struct {
    PUMP_CONFIG_t CFG;
    PUMP_STATUS_t STATUS;
    uint8_t CANDIDATE, AUTO_DEMAND, AUTO_PENDING, LAST_TARGET;
    uint64_t CHANGED_MS[8], CONDITION_MS[3], LAST_STOP_MS[3];
    uint64_t LAST_START_MS, LAST_STEP_MS, BAD_SEQUENCE_MS, MISMATCH_MS;
    bool STARTED_ONCE, INITIALIZED, SEQ_BAD, MISMATCH_BAD, MODE_KNOWN, IO_LATCH;
    bool REMOTE_REQUESTED;
    PUMP_MODE_t REMOTE_MODE, LAST_PHYSICAL;
    uint64_t REMOTE_UNTIL_MS;
} PUMP_CONTROL_t;

void PUMP_DefaultConfig(PUMP_CONFIG_t *c);
bool PUMP_ValidateConfig(const PUMP_CONFIG_t *c);
bool PUMP_Init(PUMP_CONTROL_t *p, const PUMP_CONFIG_t *c, uint64_t now);
bool PUMP_RequestMode(PUMP_CONTROL_t *p, PUMP_MODE_t mode, uint64_t now, uint32_t ttl_ms);
void PUMP_CancelRemote(PUMP_CONTROL_t *p);
void PUMP_Step(PUMP_CONTROL_t *p, const PUMP_INPUT_t *in);
uint8_t PUMP_ValidateSequence(uint8_t wet, uint8_t enabled, bool *valid);
void PUMP_LCD_Format(const PUMP_STATUS_t *s, char lines[4][21]);

/* ================= 2. CONTROL LOGIC ================= */
#include <math.h>
#include <stdio.h>
#include <string.h>

#define PUMP_BIT(i) ((uint8_t)(1u << (i)))
#define PUMP_HAS(mask,i) (((mask) & PUMP_BIT(i)) != 0)
static bool elapsed(uint64_t now,uint64_t since,uint32_t ms) { return now>=since && now-since>=ms; }
static bool compare(float x, uint8_t op,float v) {
    switch(op){case PUMP_GT:return x>v;case PUMP_GE:return x>=v;case PUMP_LT:return x<v;case PUMP_LE:return x<=v;default:return false;}
}
void PUMP_DefaultConfig(PUMP_CONFIG_t *c) {
    
     memset(c,0,sizeof(*c)); c->VERSION=PUMP_CONFIG_VERSION;
    
    c->SYSTEM_ENABLED=0; /* commissioning opt-in */
    c->SENSOR_MASK=15; /* Driver TCA.PIN[].INVERT_LOGIC owns polarity. */
    c->LOW_SENSOR=0; 
    c->CONTROL_SOURCE=PUMP_COMBINED;
    c->HIGH_FEET=     6; 
    c->CRITICAL_FEET= 7; 
    c->MAX_FEET=      8; 
    c->MISMATCH_FEET=.3f;
    c->FAULT_CONFIRM_MS=3000; c->ULTRASONIC_TIMEOUT_MS=3000; c->START_STAGGER_MS=10000;
    for(unsigned i=0;i<8;i++)c->DEBOUNCE_MS[i]= i<4?500:100;
    for(unsigned i=0;i<4;i++)c->LEVEL_FEET[i]=2+i;
    for(unsigned i=0;i<3;i++){
        PUMP_MOTOR_CONFIG_t *m=&c->MOTOR[i]; m->ENABLED=1; m->START_SENSOR=i+1; m->STOP_SENSOR=i+1;
        m->ON_OP=PUMP_GE; m->OFF_OP=i?PUMP_LE:PUMP_LT; m->ON_FEET=3+i; m->OFF_FEET=i?2.5f+i:3;
        m->START_MS=1000; m->STOP_MS=1000; m->MIN_OFF_MS=60000;
    }
}
bool PUMP_ValidateConfig(const PUMP_CONFIG_t *c){

    if(!c||c->VERSION!=PUMP_CONFIG_VERSION||c->SYSTEM_ENABLED>1||c->REMOTE_MODE_ENABLE>1||
       !c->SENSOR_MASK||(c->SENSOR_MASK&240)||c->LOW_SENSOR>=4||!PUMP_HAS(c->SENSOR_MASK,c->LOW_SENSOR)||
       c->CONTROL_SOURCE>PUMP_COMBINED||!isfinite(c->MAX_FEET)||c->MAX_FEET<=0||c->MAX_FEET>100||
       !isfinite(c->HIGH_FEET)||!isfinite(c->CRITICAL_FEET)||c->HIGH_FEET<=0||
       c->HIGH_FEET>=c->CRITICAL_FEET||c->CRITICAL_FEET>c->MAX_FEET||
       !isfinite(c->MISMATCH_FEET)||c->MISMATCH_FEET<0||c->MISMATCH_FEET>2||
       c->ULTRASONIC_TIMEOUT_MS<100||c->ULTRASONIC_TIMEOUT_MS>60000||
       c->FAULT_CONFIRM_MS>60000||c->START_STAGGER_MS>600000)return false;
    float last=-1;
    for(unsigned i=0;i<4;i++)if(PUMP_HAS(c->SENSOR_MASK,i)){
        float h=c->LEVEL_FEET[i];
        if(!isfinite(h)||h<0||h<=last||h>c->MAX_FEET)return false;
        last=h;
    }
    /* protection sensor must be the lowest enabled sensor */
    if(c->SENSOR_MASK&(PUMP_BIT(c->LOW_SENSOR)-1u))return false;
    for(unsigned i=0;i<8;i++)if(c->DEBOUNCE_MS[i]>60000)return false;
    float last_on=-1,last_off=-1; int last_sensor=-1,last_stop_sensor=-1;
    for(unsigned i=0;i<3;i++){
        const PUMP_MOTOR_CONFIG_t *m=&c->MOTOR[i];
        if(m->ENABLED>1)return false;
        if(!m->ENABLED)continue;
        if(m->START_SENSOR>=4||m->STOP_SENSOR>=4||!PUMP_HAS(c->SENSOR_MASK,m->START_SENSOR)||
           !PUMP_HAS(c->SENSOR_MASK,m->STOP_SENSOR)||m->START_SENSOR<c->LOW_SENSOR||
           m->STOP_SENSOR<c->LOW_SENSOR||m->STOP_SENSOR>m->START_SENSOR||
           !(m->ON_OP==PUMP_GT||m->ON_OP==PUMP_GE)||!(m->OFF_OP==PUMP_LT||m->OFF_OP==PUMP_LE)||
           !isfinite(m->ON_FEET)||!isfinite(m->OFF_FEET)||m->OFF_FEET<c->LEVEL_FEET[c->LOW_SENSOR]||
           m->ON_FEET<m->OFF_FEET||m->ON_FEET>c->MAX_FEET||
           (m->ON_FEET==m->OFF_FEET&&m->ON_OP==PUMP_GE&&m->OFF_OP==PUMP_LE)||
           m->START_MS>600000||m->STOP_MS>600000||m->MIN_OFF_MS>3600000)return false;
        if(m->ON_FEET<=last_on||m->OFF_FEET<=last_off||
           (int)m->START_SENSOR<=last_sensor||(int)m->STOP_SENSOR<=last_stop_sensor)return false;
        if(c->CONTROL_SOURCE==PUMP_COMBINED && m->ON_FEET<c->LEVEL_FEET[m->START_SENSOR])return false;
        last_on=m->ON_FEET;last_off=m->OFF_FEET;last_sensor=m->START_SENSOR;last_stop_sensor=m->STOP_SENSOR;
    }
    return true;
}

uint8_t PUMP_ValidateSequence(uint8_t wet,uint8_t enabled,bool *valid){
    uint8_t validated=0; bool dry=false; *valid=true;
    for(unsigned i=0;i<4;i++)if(PUMP_HAS(enabled,i)){
        if(!PUMP_HAS(wet,i))dry=true;
        else if(dry)*valid=false;
        else validated|=PUMP_BIT(i);
    }
    return validated;
}
bool PUMP_Init(PUMP_CONTROL_t *p,const PUMP_CONFIG_t *c,uint64_t now){
    memset(p,0,sizeof(*p));
    if(!PUMP_ValidateConfig(c)){p->STATUS.ALARMS=PUMP_ALARM_CONFIG;return false;}
    p->CFG=*c;p->INITIALIZED=true;p->LAST_STEP_MS=now;
    for(unsigned i=0;i<3;i++)p->LAST_STOP_MS[i]=now;
    for(unsigned i=0;i<8;i++)p->CHANGED_MS[i]=now;
    return true;
}
bool PUMP_RequestMode(PUMP_CONTROL_t *p,PUMP_MODE_t mode,uint64_t now,uint32_t ttl){

    if(!p->INITIALIZED||!p->CFG.REMOTE_MODE_ENABLE||!p->MODE_KNOWN||mode>PUMP_MANUAL||
       ttl<1000||ttl>300000||p->IO_LATCH)return false;
    p->REMOTE_MODE=mode;p->REMOTE_UNTIL_MS=now+ttl;p->REMOTE_REQUESTED=true;return true;
}

void PUMP_CancelRemote(PUMP_CONTROL_t *p){p->REMOTE_REQUESTED=false;}
static void clear_demand(PUMP_CONTROL_t *p,uint64_t now){
    p->AUTO_DEMAND=0;p->AUTO_PENDING=0;p->LAST_TARGET=0;
    for(unsigned i=0;i<3;i++)p->CONDITION_MS[i]=now;
}
void PUMP_Step(PUMP_CONTROL_t *p,const PUMP_INPUT_t *in){

    PUMP_STATUS_t *s=&p->STATUS; const PUMP_CONFIG_t *c=&p->CFG;uint64_t now=in->NOW_MS;
    if(!p->INITIALIZED)return;
    uint64_t dt=now>=p->LAST_STEP_MS?now-p->LAST_STEP_MS:0;
    for(unsigned i=0;i<3;i++)if(PUMP_HAS(s->RELAY_MASK,i))s->RUN_MS[i]+=dt;
    p->LAST_STEP_MS=now;
    s->RAW_INPUT=in->RAW_INPUT;s->IO_OK=in->IO_OK;
    if(!in->IO_OK){p->IO_LATCH=true;s->READY_MASK=0;}
    if(in->IO_OK){
        s->NORMALIZED=in->RAW_INPUT;
        for(unsigned i=0;i<8;i++){
            if(PUMP_HAS(s->NORMALIZED,i)!=PUMP_HAS(p->CANDIDATE,i)){
                p->CANDIDATE^=PUMP_BIT(i);p->CHANGED_MS[i]=now;
            }else if(elapsed(now,p->CHANGED_MS[i],c->DEBOUNCE_MS[i])){
                s->DEBOUNCED=(s->DEBOUNCED&~PUMP_BIT(i))|(p->CANDIDATE&PUMP_BIT(i));s->READY_MASK|=PUMP_BIT(i);
            }
        }
    }
    bool ready=(s->READY_MASK & (c->SENSOR_MASK|0xf0))==(c->SENSOR_MASK|0xf0);
    s->VALIDATED=PUMP_ValidateSequence(s->DEBOUNCED,c->SENSOR_MASK,&s->SEQUENCE_VALID);
    bool physical=PUMP_HAS(s->DEBOUNCED,4);
    PUMP_MODE_t physical_mode=physical?PUMP_MANUAL:PUMP_AUTO;
    if(PUMP_HAS(s->READY_MASK,4)){
        if(p->MODE_KNOWN&&physical_mode!=p->LAST_PHYSICAL)p->REMOTE_REQUESTED=false;
        p->LAST_PHYSICAL=physical_mode;
    }
    if(now>=p->REMOTE_UNTIL_MS)p->REMOTE_REQUESTED=false;
    s->REMOTE_ACTIVE=p->REMOTE_REQUESTED;
    PUMP_MODE_t mode=p->REMOTE_REQUESTED?p->REMOTE_MODE:physical_mode;
    bool transition=!p->MODE_KNOWN||s->MODE!=mode;
    if(transition||!ready){
        s->MANUAL_ARMED=0;clear_demand(p,now);
    }
    if(ready)p->MODE_KNOWN=true;
    s->MODE=mode;s->PHYSICAL_MODE=physical_mode;s->MANUAL_MASK=(s->DEBOUNCED>>5)&7;
    s->LEVEL_VALID=in->ULTRASONIC_VALID&&isfinite(in->ULTRASONIC_FEET)&&in->ULTRASONIC_FEET>=0&&
        in->ULTRASONIC_FEET<=c->MAX_FEET&&now>=in->ULTRASONIC_MS&&now-in->ULTRASONIC_MS<=c->ULTRASONIC_TIMEOUT_MS;
    s->LEVEL_FEET=s->LEVEL_VALID?in->ULTRASONIC_FEET:0;
    bool mismatch=false;
    if(s->LEVEL_VALID && c->CONTROL_SOURCE==PUMP_COMBINED)
        for(unsigned i=0;i<4;i++)if(PUMP_HAS(c->SENSOR_MASK,i)){
            if((PUMP_HAS(s->DEBOUNCED,i)&&s->LEVEL_FEET<c->LEVEL_FEET[i]-c->MISMATCH_FEET)||
               (!PUMP_HAS(s->DEBOUNCED,i)&&s->LEVEL_FEET>c->LEVEL_FEET[i]+c->MISMATCH_FEET))mismatch=true;
        }
    bool seq_bad=ready&&!s->SEQUENCE_VALID;
    if(seq_bad&&!p->SEQ_BAD)p->BAD_SEQUENCE_MS=now;
    if(mismatch&&!p->MISMATCH_BAD)p->MISMATCH_MS=now;
    p->SEQ_BAD=seq_bad;p->MISMATCH_BAD=mismatch;
    bool low=!PUMP_HAS(s->VALIDATED,c->LOW_SENSOR) || (s->LEVEL_VALID && s->LEVEL_FEET<c->LEVEL_FEET[c->LOW_SENSOR]);
    bool level_required=mode==PUMP_AUTO&&c->CONTROL_SOURCE!=PUMP_FLOAT_ONLY;
    bool hard=p->IO_LATCH||!in->SAFETY_OK||!ready||seq_bad||low||!c->SYSTEM_ENABLED||
        mismatch||(level_required&&!s->LEVEL_VALID);
    uint32_t alarms=0;
    if(p->IO_LATCH)alarms|=PUMP_ALARM_IO;
    if(!in->SAFETY_OK)alarms|=PUMP_ALARM_INTERLOCK;
    if(seq_bad&&elapsed(now,p->BAD_SEQUENCE_MS,c->FAULT_CONFIRM_MS))alarms|=PUMP_ALARM_SEQUENCE;
    if(c->CONTROL_SOURCE!=PUMP_FLOAT_ONLY&&!s->LEVEL_VALID)alarms|=PUMP_ALARM_ULTRASONIC;
    if(mismatch&&elapsed(now,p->MISMATCH_MS,c->FAULT_CONFIRM_MS))alarms|=PUMP_ALARM_MISMATCH;
    if(ready&&low)alarms|=PUMP_ALARM_LOW;
    if(s->LEVEL_VALID&&s->LEVEL_FEET>=c->HIGH_FEET)alarms|=PUMP_ALARM_HIGH;
    if(s->LEVEL_VALID&&s->LEVEL_FEET>=c->CRITICAL_FEET)alarms|=PUMP_ALARM_CRITICAL;
    s->ALARMS=alarms;
    uint8_t target=0;
    if(hard||transition){clear_demand(p,now);s->MANUAL_ARMED=0;}
    else if(mode==PUMP_MANUAL){
        /* OFF seen in manual, with healthy inputs, is required before ON. */
        s->MANUAL_ARMED|=(uint8_t)(~s->MANUAL_MASK)&7;
        target=s->MANUAL_MASK&s->MANUAL_ARMED;
    }else{
        for(unsigned i=0;i<3;i++){
            const PUMP_MOTOR_CONFIG_t *m=&c->MOTOR[i];
            if(!m->ENABLED){p->AUTO_DEMAND&=~PUMP_BIT(i);continue;}
            bool wet=PUMP_HAS(s->VALIDATED,m->START_SENSOR);
            bool start=c->CONTROL_SOURCE==PUMP_FLOAT_ONLY?wet:compare(s->LEVEL_FEET,m->ON_OP,m->ON_FEET);
            if(c->CONTROL_SOURCE==PUMP_COMBINED)start=start&&wet;
            bool stop=c->CONTROL_SOURCE==PUMP_FLOAT_ONLY?!PUMP_HAS(s->VALIDATED,m->STOP_SENSOR):compare(s->LEVEL_FEET,m->OFF_OP,m->OFF_FEET);
            bool demand=PUMP_HAS(p->AUTO_DEMAND,i);
            bool condition=demand?stop:start;
            if(!condition){p->AUTO_PENDING&=~PUMP_BIT(i);continue;}
            if(!PUMP_HAS(p->AUTO_PENDING,i)){p->AUTO_PENDING|=PUMP_BIT(i);p->CONDITION_MS[i]=now;}
            if(elapsed(now,p->CONDITION_MS[i],demand?m->STOP_MS:m->START_MS)){
                if(demand)p->AUTO_DEMAND&=~PUMP_BIT(i);else p->AUTO_DEMAND|=PUMP_BIT(i);
                p->AUTO_PENDING&=~PUMP_BIT(i);
            }
        }
        target=p->AUTO_DEMAND;
        bool lower_missing=false;
        for(unsigned i=0;i<3;i++)if(c->MOTOR[i].ENABLED){
            if(!PUMP_HAS(target,i))lower_missing=true;
            if(lower_missing)target&=~PUMP_BIT(i);
        }
    }
    for(unsigned i=0;i<3;i++)if(!c->MOTOR[i].ENABLED)target&=~PUMP_BIT(i);
    s->REQUEST_MASK=target;
    /* OFF immediately on lost demand; min-off only delays starts. */
    for(int i=2;i>=0;i--)if(!PUMP_HAS(target,i)&&PUMP_HAS(s->RELAY_MASK,i)){
        s->RELAY_MASK&=~PUMP_BIT(i);p->LAST_STOP_MS[i]=now;
    }
    for(unsigned i=0;i<3;i++){
        if(PUMP_HAS(target,i)&&!PUMP_HAS(s->RELAY_MASK,i)&&elapsed(now,p->LAST_STOP_MS[i],c->MOTOR[i].MIN_OFF_MS)&&
           (!p->STARTED_ONCE||elapsed(now,p->LAST_START_MS,c->START_STAGGER_MS))){
            /* AUTO stages require lower enabled requested stages running. */
            uint8_t prior=target&(PUMP_BIT(i)-1u);
            if(mode==PUMP_AUTO&&(s->RELAY_MASK&prior)!=prior)continue;
            s->RELAY_MASK|=PUMP_BIT(i);p->LAST_START_MS=now;p->STARTED_ONCE=true;
            break; /* only one start per cycle */
        }
    }
    for(unsigned i=0;i<3;i++)s->MOTOR_STATE[i]=hard?PUMP_FAULT:PUMP_HAS(s->RELAY_MASK,i)?PUMP_RUNNING:
       PUMP_HAS(target,i)?PUMP_START_PENDING:!elapsed(now,p->LAST_STOP_MS[i],c->MOTOR[i].MIN_OFF_MS)?PUMP_COOLDOWN:PUMP_OFF;
}
static void line(char dst[21],const char *src){snprintf(dst,21,"%-20.20s",src);}
void PUMP_LCD_Format(const PUMP_STATUS_t *s,char lines[4][21]){
    char buf[64];
    if(s->LEVEL_VALID)snprintf(buf,sizeof(buf),"LEVEL:%5.2fft %s",s->LEVEL_FEET,s->MODE==PUMP_AUTO?"AUTO":"MAN");
    else snprintf(buf,sizeof(buf),"LEVEL:--- %s",s->MODE==PUMP_AUTO?"AUTO":"MAN");
    line(lines[0],buf);
    snprintf(buf,sizeof(buf),"R1:%s R2:%s R3:%s",PUMP_HAS(s->RELAY_MASK,0)?"ON":"OFF",PUMP_HAS(s->RELAY_MASK,1)?"ON":"OFF",PUMP_HAS(s->RELAY_MASK,2)?"ON":"OFF");
    line(lines[1],buf);
    if(s->MODE==PUMP_MANUAL)snprintf(buf,sizeof(buf),"MAN SW:%u%u%u ARM:%u",PUMP_HAS(s->MANUAL_MASK,0),PUMP_HAS(s->MANUAL_MASK,1),PUMP_HAS(s->MANUAL_MASK,2),s->MANUAL_ARMED);
    else snprintf(buf,sizeof(buf),"S:%u%u%u%u %s",PUMP_HAS(s->DEBOUNCED,0),PUMP_HAS(s->DEBOUNCED,1),PUMP_HAS(s->DEBOUNCED,2),PUMP_HAS(s->DEBOUNCED,3),s->SEQUENCE_VALID?"VALID":"INVALID");
    line(lines[2],buf);
    const char *a=s->ALARMS&PUMP_ALARM_IO?"ALARM:TCA I2C":s->ALARMS&PUMP_ALARM_CONFIG?"ALARM:CONFIG":
      s->ALARMS&PUMP_ALARM_INTERLOCK?"ALARM:INTERLOCK":s->ALARMS&PUMP_ALARM_SEQUENCE?"ALARM:FLOAT SEQUENCE":
      s->ALARMS&PUMP_ALARM_MISMATCH?"ALARM:LEVEL MISMATCH":s->ALARMS&PUMP_ALARM_ULTRASONIC?"ALARM:ULTRASONIC":
      s->ALARMS&PUMP_ALARM_CRITICAL?"ALARM:CRITICAL LEVEL":s->ALARMS&PUMP_ALARM_HIGH?"ALARM:HIGH LEVEL":
      s->ALARMS&PUMP_ALARM_LOW?"LOW LEVEL INHIBIT":"SYSTEM NORMAL";
    line(lines[3],a);
}

#ifndef PUMP_CONTROL_HOST_TEST
/* ================= 3. TCA, TASKS, NVS, SD, LCD ================= */
#include "esp_err.h"
#include "esp_http_server.h"
#include "cJSON.h"
#include "nvs.h"
#include "freertos/semphr.h"
#include "TCA9555_GPIO_EXT.h"
#include "USERS_AUTH_API.h"
#include <sys/stat.h>
#include "SD_CARD.h"
#include "esp_timer.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "freertos/queue.h"
#include <stdio.h>
#include <time.h>
#include <string.h>
#include <math.h>

#define PUMP_NVS_NS "PUMP_NVS"
#define PUMP_NVS_KEY "CFG_V2"
#define PUMP_POLL_MS 100
static const char *PUMP_TAG="PUMP_CONTROL";
static SemaphoreHandle_t lock;
static QueueHandle_t event_q;
static struct {
    bool (*safety_ok)(void);
    void (*disable)(void);
    bool (*kick)(void);
    void (*lcd_write)(const char lines[4][21]);
} board;
static SemaphoreHandle_t log_lock;
bool PUMP_SYSTEM_Status(PUMP_STATUS_t *out, bool *output_known, uint8_t *mask);
static PUMP_CONTROL_t ctl;
static PUMP_CONFIG_t boot_cfg;
static PUMP_STATUS_t status;
static bool known, ap, uplink, level_valid, config_fault, io_latched, config_pending;
static uint8_t applied;
static float level;
static uint64_t level_ms;
static bool started;
static uint32_t dropped;
typedef struct {PUMP_STATUS_t s; bool known; uint8_t applied; time_t epoch; uint64_t mono; char user[16];} EVENT_t;
static char mode_user[16]="LOCAL";
static uint64_t ms(void){return (uint64_t)(esp_timer_get_time()/1000);}
static void take(void){xSemaphoreTake(lock,portMAX_DELAY);}
static void give(void){xSemaphoreGive(lock);}
static void disable(void){if(board.disable)board.disable();}
static bool gate_available(void){return board.safety_ok&&board.disable&&board.kick;}
/* All C numbers are defined by TCA9555_GPIO_EXT.h (1-based).
 * No configuration writes; normal driver APIs only.
 * Polling task MUST own TCA I/O and its shadows. No concurrent legacy TCA task.
 */
enum {
    PUMP_LS1=C1, PUMP_LS2=C2, PUMP_LS3=C3, PUMP_LS4=C4,
    PUMP_MODE_SWITCH=C5, PUMP_M1_SWITCH=C6, PUMP_M2_SWITCH=C7, PUMP_M3_SWITCH=C8,
    PUMP_M1_RELAY=C9, PUMP_M2_RELAY=C10, PUMP_M3_RELAY=C11,
    PUMP_AP_LED=C12, PUMP_UPLINK_LED=C13, PUMP_BOOT_LED=C14, PUMP_ALARM_RELAY=C15
};
static bool layout_ok(void){
    if(!TCA.INITIALIZED || TCA.CONFIG0!=0xff || (TCA.CONFIG1&0x7f)!=0 ||
       TCA.POLARITY0!=0 || TCA.POLARITY1!=0)return false;
    for(unsigned i=0;i<8;i++)
        if(!TCA.PIN[i].ENABLED || TCA.PIN[i].MODE!=PIN_INPUT)return false;
    for(unsigned i=8;i<15;i++)
        if(!TCA.PIN[i].ENABLED || TCA.PIN[i].MODE!=PIN_OUTPUT || TCA.PIN[i].DEFAULT_LEVEL)return false;
    return true;
}
static uint8_t read_input_mask(void){
    uint8_t bits=0;
    for(uint8_t pin=PUMP_LS1;pin<=PUMP_M3_SWITCH;pin++)
        if(TCA9555_READ_INPUT_PIN(pin))bits|=PUMP_BIT(pin-PUMP_LS1);
    return bits;
}
static bool verify_motors(uint8_t expected){
    /* Requires successful fresh TCA9555_ReadInputs(). These are expander pin
     * voltage readings, NOT auxiliary contactor contacts or actual motor RPM. */
    for(uint8_t i=0;i<3;i++)
        if(TCA9555_READ_INPUT_PIN(PUMP_M1_RELAY+i)!=PUMP_HAS(expected,i))return false;
    return true;
}
static bool set_port(uint8_t before,uint8_t after,bool force){
    /* First stop motors in reverse order; then start in forward order.
     * Driver writes one pin at a time and preserves unrelated C16. */
    for(int i=2;i>=0;i--)
        if(!PUMP_HAS(after,i)&&(force||PUMP_HAS(before,i)))
            if(TCA9555_WITE_OUTPUT(PUMP_M1_RELAY+i,false)!=ESP_OK)return false;
    for(unsigned i=0;i<3;i++)
        if(PUMP_HAS(after,i)&&(force||!PUMP_HAS(before,i)))
            if(TCA9555_WITE_OUTPUT(PUMP_M1_RELAY+i,true)!=ESP_OK)return false;
    for(unsigned i=3;i<7;i++)
        if(force||PUMP_HAS(before^after,i))
            if(TCA9555_WITE_OUTPUT(PUMP_M1_RELAY+i,PUMP_HAS(after,i))!=ESP_OK)return false;
    return TCA9555_ReadInputs()==ESP_OK && verify_motors(after);
}
static bool init_io(void){
    disable();
    return layout_ok()&&set_port(0,0,true);
}
static void output_fault(void){
    disable(); io_latched=true;
    /* Best effort OFF even when one write fails. Do not mark state known. */
    for(int i=2;i>=0;i--)(void)TCA9555_WITE_OUTPUT(PUMP_M1_RELAY+i,false);
    (void)TCA9555_WITE_OUTPUT(PUMP_ALARM_RELAY,true);
}
#define PUMP_LOG_PATH MOUNT_POINT "/PUMP_EVENTS.csv"
#define PUMP_LOG_OLD MOUNT_POINT "/PUMP_EVENTS_OLD.csv"
#define PUMP_LOG_MAX_BYTES (2L*1024L*1024L)
static bool append_event(const EVENT_t *e){

    if(!SD_CARD_INITALIZE_SUCCESS_FLAG)return false;
    if(xSemaphoreTake(log_lock,pdMS_TO_TICKS(500))!=pdTRUE)return false;
    struct stat st;bool ok=true;
    if(stat(PUMP_LOG_PATH,&st)==0 && st.st_size>=PUMP_LOG_MAX_BYTES){
        (void)remove(PUMP_LOG_OLD);
        if(rename(PUMP_LOG_PATH,PUMP_LOG_OLD)!=0)ok=false;
    }
    FILE *f=ok?fopen(PUMP_LOG_PATH,"a"):NULL;
    if(!f)ok=false;
    else{
        long pos=ftell(f);
        if(pos<0)ok=false;
        if(pos==0 && fprintf(f,"epoch,monotonic_ms,mode,wet_mask,request_mask,applied_known,applied_mask,level_valid,feet,alarms,user,run1_ms,run2_ms,run3_ms\n")<0)ok=false;
        if(fprintf(f,"%lld,%llu,%d,%u,%u,%d,%u,%d,%.3f,%lu,%s,%llu,%llu,%llu\n",
            (long long)e->epoch,(unsigned long long)e->mono,e->s.MODE,e->s.DEBOUNCED&15,e->s.REQUEST_MASK,
            e->known,e->applied,e->s.LEVEL_VALID,e->s.LEVEL_FEET,(unsigned long)e->s.ALARMS,e->user,
            (unsigned long long)e->s.RUN_MS[0],(unsigned long long)e->s.RUN_MS[1],(unsigned long long)e->s.RUN_MS[2])<0)ok=false;
        if(fclose(f)!=0)ok=false;
    }
    xSemaphoreGive(log_lock);
    return ok;
}
static void log_task(void *arg){
    (void)arg; EVENT_t e; char last[4][21]={{0}}, lines[4][21];
    for(;;){
        if(xQueueReceive(event_q,&e,pdMS_TO_TICKS(500))==pdTRUE){
            ESP_LOGI(PUMP_TAG,"mode=%d request=%u output=%d/%u alarms=%lu user=%s",
                e.s.MODE,e.s.REQUEST_MASK,e.known,e.applied,(unsigned long)e.s.ALARMS,e.user);
            if(!append_event(&e)){take();dropped++;give();}
        }
        PUMP_STATUS_t snap; bool ok;uint8_t out;
        if(board.lcd_write&&PUMP_SYSTEM_Status(&snap,&ok,&out)){
            snap.RELAY_MASK=ok?out:0; PUMP_LCD_Format(&snap,lines);
            if(!ok)line(lines[1],"OUTPUT STATE UNKNOWN");
            if(memcmp(last,lines,sizeof last)){board.lcd_write(lines);memcpy(last,lines,sizeof last);}
        }
    }
}
static void control_task(void *arg){
    (void)arg;
    /* Gate disabled before TCA reads/writes; no direction-register writes here. */
    bool hw=init_io(); /* monitoring permitted without a gate; actuation is not */
    if(!hw){disable();io_latched=true;if(layout_ok())output_fault();}
    uint8_t last_port=0; bool last_known=hw; uint8_t last_applied=0;
    PUMP_STATUS_t prior={0}; bool prior_known=false; uint8_t prior_applied=0; uint64_t last_event=0;
    for(;;){
        uint8_t raw=0;
        bool io=hw&&!io_latched&&layout_ok()&&TCA9555_ReadInputs()==ESP_OK&&verify_motors(last_port);
        if(hw&&!io&&!io_latched)output_fault();
        if(io)raw=read_input_mask();
        bool safe=gate_available()&&board.safety_ok();
        take();
        PUMP_INPUT_t in={.NOW_MS=ms(),.RAW_INPUT=raw,.IO_OK=io,.SAFETY_OK=safe,
             .ULTRASONIC_VALID=level_valid,.ULTRASONIC_FEET=level,.ULTRASONIC_MS=level_ms};
        PUMP_Step(&ctl,&in);
        PUMP_STATUS_t next=ctl.STATUS; bool net_ap=ap,net_up=uplink;char user[16];
        snprintf(user,sizeof user,"%s",next.REMOTE_ACTIVE?mode_user:"LOCAL");
        give();
        if(config_fault)next.ALARMS|=PUMP_ALARM_CONFIG;
        uint8_t port=(next.RELAY_MASK&7)|(net_ap?8:0)|(net_up?16:0)|32|
            ((next.ALARMS & ~PUMP_ALARM_LOW) || ((next.ALARMS&PUMP_ALARM_LOW)&&next.MODE==PUMP_MANUAL&&next.MANUAL_MASK)?64:0); /* C16 untouched; low standby alone is not alarm */
        if(!safe||!boot_cfg.SYSTEM_ENABLED||config_fault||io_latched){disable();port&=~7u;}
        if(io){
            if(!(port&7))disable();
            if(port!=last_port&&!set_port(last_port,port,false)){output_fault();last_known=false;}
            else{last_port=port;last_known=true;last_applied=port&7;}
            /* external watchdog may permit actuation only after verified port and permissive */
            if((port&7)&&!io_latched){
                if(!safe||!board.safety_ok()||!board.kick()){output_fault();last_known=false;}
            } else disable();
        }else{disable();last_known=false;}
        if(io_latched){
            next.ALARMS|=PUMP_ALARM_IO;next.IO_OK=false;next.RELAY_MASK=0;last_known=false;
            for(unsigned i=0;i<3;i++)next.MOTOR_STATE[i]=PUMP_FAULT;
        }
        take();
        if(io_latched){ctl.IO_LATCH=true;ctl.STATUS.RELAY_MASK=0;ctl.STATUS.MANUAL_ARMED=0;}
        status=next;known=last_known;applied=last_known?last_applied:0;
        give();
        if(!last_event||prior.ALARMS!=next.ALARMS||prior.MODE!=next.MODE||prior.DEBOUNCED!=next.DEBOUNCED||
           prior.REQUEST_MASK!=next.REQUEST_MASK||prior.REMOTE_ACTIVE!=next.REMOTE_ACTIVE||
           prior_known!=last_known||prior_applied!=last_applied||ms()-last_event>=30000){
            EVENT_t e={.s=next,.known=last_known,.applied=last_known?last_applied:0,.epoch=time(NULL),.mono=ms()};
            snprintf(e.user,sizeof e.user,"%s",user);
            /* CSV sanitize externally supplied identity */
            if(e.user[0]=='='||e.user[0]=='+'||e.user[0]=='-'||e.user[0]=='@')e.user[0]='_';
            for(char *p=e.user;*p;p++)if(*p==','||*p=='\r'||*p=='\n'||*p=='"')*p='_';
            if(xQueueSend(event_q,&e,0)!=pdTRUE){take();dropped++;give();}
            prior=next;prior_known=last_known;prior_applied=last_applied;last_event=ms();
        }
        vTaskDelay(pdMS_TO_TICKS(PUMP_POLL_MS)>0?pdMS_TO_TICKS(PUMP_POLL_MS):1);
    }
}
esp_err_t PUMP_SYSTEM_Start(bool (*safety_ok)(void), void (*gate_disable)(void),bool (*gate_kick)(void), void (*lcd_write)(const char [4][21])){
   
    if(started)return ESP_ERR_INVALID_STATE;
    board.safety_ok=safety_ok;board.disable=gate_disable;board.kick=gate_kick;board.lcd_write=lcd_write;
    disable();
    PUMP_DefaultConfig(&boot_cfg);
    PUMP_CONFIG_t saved;
    /* direct NVS read avoids shared global response strings in legacy helpers */
    nvs_handle_t n;esp_err_t e=nvs_open(PUMP_NVS_NS,NVS_READONLY,&n);
    if(e==ESP_OK){size_t z=sizeof(saved);e=nvs_get_blob(n,PUMP_NVS_KEY,&saved,&z);nvs_close(n);
       if(e==ESP_OK&&(z!=sizeof(saved)||!PUMP_ValidateConfig(&saved)))e=ESP_ERR_INVALID_SIZE;
       if(e==ESP_OK)boot_cfg=saved;
    }
    if(e!=ESP_OK&&e!=ESP_ERR_NVS_NOT_FOUND){config_fault=true;boot_cfg.SYSTEM_ENABLED=0;}
    if(!PUMP_Init(&ctl,&boot_cfg,ms()))return ESP_ERR_INVALID_ARG;

    lock=xSemaphoreCreateMutex();log_lock=xSemaphoreCreateMutex();event_q=xQueueCreate(16,sizeof(EVENT_t));
    if(!lock||!event_q||!log_lock){if(lock)vSemaphoreDelete(lock);if(log_lock)vSemaphoreDelete(log_lock);if(event_q)vQueueDelete(event_q);lock=NULL;log_lock=NULL;event_q=NULL;return ESP_ERR_NO_MEM;}
    status.ALARMS=PUMP_ALARM_INTERLOCK;known=false;applied=0;
    started=true;

    TaskHandle_t logger=NULL;
    if(xTaskCreate(log_task,"PUMP_LOG",4096,NULL,tskIDLE_PRIORITY+1,&logger)!=pdPASS){
        started=false;vQueueDelete(event_q);vSemaphoreDelete(lock);vSemaphoreDelete(log_lock);lock=NULL;log_lock=NULL;event_q=NULL;return ESP_ERR_NO_MEM;
    }

    if(xTaskCreate(control_task,"PUMP_CONTROL",4096,NULL,tskIDLE_PRIORITY+5,NULL)!=pdPASS){
        disable();started=false;vTaskDelete(logger);vQueueDelete(event_q);vSemaphoreDelete(lock);vSemaphoreDelete(log_lock);lock=NULL;log_lock=NULL;event_q=NULL;return ESP_ERR_NO_MEM;
    }

    return ESP_OK;
}
bool PUMP_SYSTEM_Status(PUMP_STATUS_t *out,bool *output_known,uint8_t *mask){
    if(!started||!out||!output_known||!mask)return false;
    take();*out=status;*output_known=known;*mask=applied;give();return true;
}
void PUMP_SYSTEM_LevelUpdate(float feet,bool valid){
    if(!started)return;
    take();level=feet;level_valid=valid;level_ms=ms();give();
}
void PUMP_SYSTEM_NetworkUpdate(bool a,bool u){
    if(started){
        take();ap=a;uplink=u;give();}
}

esp_err_t PUMP_SYSTEM_Mode(PUMP_MODE_t mode,uint32_t lease,const char *user){
    if(!started||!user)return ESP_ERR_INVALID_STATE;
    take();bool ok=PUMP_RequestMode(&ctl,mode,ms(),lease);
    if(ok)snprintf(mode_user,sizeof mode_user,"%s",user);
    give();return ok?ESP_OK:ESP_ERR_INVALID_STATE;
}
bool PUMP_SYSTEM_GetConfig(PUMP_CONFIG_t *c){if(!started||!c)return false;*c=boot_cfg;return true;}
esp_err_t PUMP_SYSTEM_SaveConfig(const PUMP_CONFIG_t *c){
    if(!started||!PUMP_ValidateConfig(c))return ESP_ERR_INVALID_ARG;
    /* Immutable running config; apply by controlled reboot under a local service inhibit. */
    if(boot_cfg.SYSTEM_ENABLED && (!gate_available() || board.safety_ok()))return ESP_ERR_INVALID_STATE;
    nvs_handle_t n;esp_err_t e=nvs_open(PUMP_NVS_NS,NVS_READWRITE,&n);
    if(e==ESP_OK){
        e=nvs_set_blob(n,PUMP_NVS_KEY,c,sizeof(*c));
        if(e==ESP_OK)e=nvs_commit(n);
        nvs_close(n);
    }
    if(e==ESP_OK){take();config_pending=true;give();}
    return e;
}
cJSON *PUMP_SYSTEM_StatusJSON(void){

    PUMP_STATUS_t s;bool ok;uint8_t out;
    cJSON *j=cJSON_CreateObject();if(!j)return NULL;
    cJSON_AddStringToObject(j,"DEVICE_TYPE","WATER_LEVEL");
    cJSON_AddStringToObject(j,"PROTOCOL","LOCAL_TCA9555");
    if(!PUMP_SYSTEM_Status(&s,&ok,&out)){cJSON_AddStringToObject(j,"STATUS","NOT_STARTED");return j;}
    cJSON_AddStringToObject(j,"MODE",s.MODE==PUMP_AUTO?"AUTO":"MANUAL");
    cJSON_AddStringToObject(j,"PHYSICAL_MODE",s.PHYSICAL_MODE==PUMP_AUTO?"AUTO":"MANUAL");
    cJSON_AddBoolToObject(j,"REMOTE_ACTIVE",s.REMOTE_ACTIVE);
    cJSON_AddNumberToObject(j,"INPUT_LOGIC_MASK",s.RAW_INPUT);
    
    cJSON_AddNumberToObject(j,"WET_MASK",s.DEBOUNCED&15);
    cJSON_AddNumberToObject(j,"SENSOR_MASK",boot_cfg.SENSOR_MASK);
    cJSON *sensors=cJSON_AddArrayToObject(j,"LEVEL_SWITCHES");
    if(sensors)for(unsigned i=0;i<4;i++){
        cJSON *v=cJSON_CreateObject();if(!v)break;
        cJSON_AddItemToArray(sensors,v);
        cJSON_AddNumberToObject(v,"PIN",i+1);
        cJSON_AddNumberToObject(v,"FEET",boot_cfg.LEVEL_FEET[i]);
        cJSON_AddBoolToObject(v,"ENABLED",PUMP_HAS(boot_cfg.SENSOR_MASK,i));
        cJSON_AddBoolToObject(v,"WET",PUMP_HAS(s.DEBOUNCED,i));
        cJSON_AddBoolToObject(v,"VALIDATED",PUMP_HAS(s.VALIDATED,i));
    }
    cJSON_AddNumberToObject(j,"VALIDATED_MASK",s.VALIDATED);
    cJSON_AddBoolToObject(j,"SEQUENCE_VALID",s.SEQUENCE_VALID);
    cJSON_AddNumberToObject(j,"MANUAL_SWITCH_MASK",s.MANUAL_MASK);
    cJSON_AddNumberToObject(j,"MANUAL_ARMED_MASK",s.MANUAL_ARMED);
    cJSON_AddNumberToObject(j,"REQUEST_MASK",s.REQUEST_MASK);
    cJSON_AddBoolToObject(j,"OUTPUT_KNOWN",ok);
    cJSON_AddBoolToObject(j,"SYSTEM_ENABLED",boot_cfg.SYSTEM_ENABLED);
    cJSON_AddBoolToObject(j,"HARDWARE_GATE_CONFIGURED",gate_available());
    if(ok)cJSON_AddNumberToObject(j,"APPLIED_RELAY_MASK",out);else cJSON_AddNullToObject(j,"APPLIED_RELAY_MASK");
    cJSON_AddBoolToObject(j,"MOTOR_FEEDBACK_AVAILABLE",false);
    cJSON *motors=cJSON_AddArrayToObject(j,"MOTORS");
    if(motors)for(unsigned i=0;i<3;i++){
        cJSON *v=cJSON_CreateObject();if(!v)break;
        cJSON_AddItemToArray(motors,v);
        cJSON_AddNumberToObject(v,"MOTOR",i+1);
        cJSON_AddNumberToObject(v,"RELAY_PIN",PUMP_M1_RELAY+i);
        cJSON_AddBoolToObject(v,"MANUAL_SWITCH_ON",PUMP_HAS(s.MANUAL_MASK,i));
        cJSON_AddBoolToObject(v,"REQUESTED",PUMP_HAS(s.REQUEST_MASK,i));
        if(ok)cJSON_AddBoolToObject(v,"RELAY_COMMAND_ON",PUMP_HAS(out,i));
        else cJSON_AddNullToObject(v,"RELAY_COMMAND_ON");
        cJSON_AddNumberToObject(v,"COMMAND_RUNTIME_MS",(double)s.RUN_MS[i]);
    }
    cJSON *runtime=cJSON_AddArrayToObject(j,"COMMAND_RUNTIME_MS");
    if(runtime)for(unsigned i=0;i<3;i++)cJSON_AddItemToArray(runtime,cJSON_CreateNumber((double)s.RUN_MS[i]));
    cJSON *states=cJSON_AddArrayToObject(j,"MOTOR_CONTROL_STATES");
    if(states)for(unsigned i=0;i<3;i++)cJSON_AddItemToArray(states,cJSON_CreateNumber(s.MOTOR_STATE[i]));
    cJSON_AddBoolToObject(j,"LEVEL_VALID",s.LEVEL_VALID);
    if(s.LEVEL_VALID)cJSON_AddNumberToObject(j,"LEVEL_FEET",s.LEVEL_FEET);else cJSON_AddNullToObject(j,"LEVEL_FEET");
    cJSON_AddNumberToObject(j,"ALARMS",s.ALARMS);
    cJSON_AddBoolToObject(j,"INPUT_VALID",s.IO_OK);
    cJSON *faults=cJSON_AddObjectToObject(j,"ALARM_FLAGS");
    if(faults){
        cJSON_AddBoolToObject(faults,"SENSOR_SEQUENCE",s.ALARMS&PUMP_ALARM_SEQUENCE);
        cJSON_AddBoolToObject(faults,"ULTRASONIC_INVALID",s.ALARMS&PUMP_ALARM_ULTRASONIC);
        cJSON_AddBoolToObject(faults,"SENSOR_MISMATCH",s.ALARMS&PUMP_ALARM_MISMATCH);
        cJSON_AddBoolToObject(faults,"LOW_LEVEL_INHIBIT",s.ALARMS&PUMP_ALARM_LOW);
        cJSON_AddBoolToObject(faults,"HIGH_LEVEL",s.ALARMS&PUMP_ALARM_HIGH);
        cJSON_AddBoolToObject(faults,"CRITICAL_LEVEL",s.ALARMS&PUMP_ALARM_CRITICAL);
        cJSON_AddBoolToObject(faults,"TCA_IO_ERROR",s.ALARMS&PUMP_ALARM_IO);
        cJSON_AddBoolToObject(faults,"SAFETY_INTERLOCK",s.ALARMS&PUMP_ALARM_INTERLOCK);
        cJSON_AddBoolToObject(faults,"CONFIG_ERROR",s.ALARMS&PUMP_ALARM_CONFIG);
    }
    take();uint32_t drop=dropped;bool pending=config_pending;give();
    cJSON_AddNumberToObject(j,"LOG_DROPPED",drop);
    cJSON_AddBoolToObject(j,"CONFIG_REBOOT_REQUIRED",pending);
    return j;
}

/* ================= 4. AUTHENTICATED HTTP HANDLERS ================= */

#include "USERS_AUTH_API.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define PUMP_MAX_BODY 4096

static esp_err_t send_json(httpd_req_t *r,cJSON *j){

    if(!j)return httpd_resp_send_err(r,HTTPD_500_INTERNAL_SERVER_ERROR,"JSON allocation failed");
    char *s=cJSON_PrintUnformatted(j);cJSON_Delete(j);
    if(!s)return httpd_resp_send_err(r,HTTPD_500_INTERNAL_SERVER_ERROR,"JSON allocation failed");
    httpd_resp_set_type(r,"application/json");esp_err_t e=httpd_resp_sendstr(r,s);cJSON_free(s);return e;
}
static bool unique_keys(const cJSON *j){
    if(!j)return false;
    if(cJSON_IsObject(j)){
        for(const cJSON *a=j->child;a;a=a->next){
            if(!a->string)return false;
            for(const cJSON *b=a->next;b;b=b->next)
                if(b->string&&strcmp(a->string,b->string)==0)return false;
            if(!unique_keys(a))return false;
        }
    }else if(cJSON_IsArray(j)){
        for(const cJSON *a=j->child;a;a=a->next)if(!unique_keys(a))return false;
    }
    return true;
}
static cJSON *body(httpd_req_t *r){

    if(!r->content_len||r->content_len>PUMP_MAX_BODY)return NULL;
    char *s=malloc(r->content_len+1);if(!s)return NULL;size_t got=0;
   
    while(got<r->content_len){int n=httpd_req_recv(r,s+got,r->content_len-got);if(n<=0){free(s);return NULL;}got+=n;}
    if(memchr(s,0,got)){free(s);return NULL;}s[got]=0;
    cJSON *j=cJSON_ParseWithOpts(s,NULL,true);free(s);
    if(!cJSON_IsObject(j)||!unique_keys(j)){cJSON_Delete(j);return NULL;}return j;
}
static bool integer(const cJSON *j,const char *key,uint32_t max,uint32_t *o){

    const cJSON *n=cJSON_GetObjectItemCaseSensitive(j,key);
    if(!cJSON_IsNumber(n)||!isfinite(n->valuedouble)||n->valuedouble<0||n->valuedouble>max||
       floor(n->valuedouble)!=n->valuedouble)return false;
    *o=(uint32_t)n->valuedouble;return true;
}
static bool real(const cJSON *j,const char *key,float *o){

    const cJSON *n=cJSON_GetObjectItemCaseSensitive(j,key);
    if(!cJSON_IsNumber(n)||!isfinite(n->valuedouble)||n->valuedouble<0||n->valuedouble>100)return false;
    *o=(float)n->valuedouble;return true;
}
static bool real_array(cJSON *j,const char *key,float *a,unsigned n){

    cJSON *q=cJSON_GetObjectItemCaseSensitive(j,key);if(!cJSON_IsArray(q)||cJSON_GetArraySize(q)!=(int)n)return false;
    for(unsigned i=0;i<n;i++){cJSON *v=cJSON_GetArrayItem(q,i);if(!cJSON_IsNumber(v)||!isfinite(v->valuedouble)||v->valuedouble<0||v->valuedouble>100)return false;a[i]=v->valuedouble;}return true;
}
static bool ms_array(cJSON *j,const char *key,uint32_t *a,unsigned n){

    cJSON *q=cJSON_GetObjectItemCaseSensitive(j,key);if(!cJSON_IsArray(q)||cJSON_GetArraySize(q)!=(int)n)return false;
    for(unsigned i=0;i<n;i++){cJSON *v=cJSON_GetArrayItem(q,i);if(!cJSON_IsNumber(v)||!isfinite(v->valuedouble)||v->valuedouble<0||v->valuedouble>60000||floor(v->valuedouble)!=v->valuedouble)return false;a[i]=v->valuedouble;}return true;
}

#define PUMP_READ_INT(obj,key,dest,max) do{uint32_t x;if(!integer(obj,key,max,&x))return false;dest=x;}while(0)
static bool parse_config(cJSON *j,PUMP_CONFIG_t *c){
    memset(c,0,sizeof(*c));
    PUMP_READ_INT(j,"VERSION",c->VERSION,UINT32_MAX);
    PUMP_READ_INT(j,"SYSTEM_ENABLED",c->SYSTEM_ENABLED,1);
    PUMP_READ_INT(j,"SENSOR_MASK",c->SENSOR_MASK,15);
    PUMP_READ_INT(j,"LOW_SENSOR",c->LOW_SENSOR,3);
    PUMP_READ_INT(j,"CONTROL_SOURCE",c->CONTROL_SOURCE,2);
    PUMP_READ_INT(j,"REMOTE_MODE_ENABLE",c->REMOTE_MODE_ENABLE,1);
    if(!real_array(j,"LEVEL_FEET",c->LEVEL_FEET,4)||!ms_array(j,"DEBOUNCE_MS",c->DEBOUNCE_MS,8)||
       !real(j,"HIGH_FEET",&c->HIGH_FEET)||!real(j,"CRITICAL_FEET",&c->CRITICAL_FEET)||
       !real(j,"MAX_FEET",&c->MAX_FEET)||!real(j,"MISMATCH_FEET",&c->MISMATCH_FEET))return false;
    PUMP_READ_INT(j,"FAULT_CONFIRM_MS",c->FAULT_CONFIRM_MS,60000);
    PUMP_READ_INT(j,"ULTRASONIC_TIMEOUT_MS",c->ULTRASONIC_TIMEOUT_MS,60000);
    PUMP_READ_INT(j,"START_STAGGER_MS",c->START_STAGGER_MS,600000);
    cJSON *arr=cJSON_GetObjectItemCaseSensitive(j,"MOTORS");
    if(!cJSON_IsArray(arr)||cJSON_GetArraySize(arr)!=3)return false;
    for(unsigned i=0;i<3;i++){
        cJSON *m=cJSON_GetArrayItem(arr,i);if(!cJSON_IsObject(m))return false;PUMP_MOTOR_CONFIG_t *p=&c->MOTOR[i];
        PUMP_READ_INT(m,"ENABLED",p->ENABLED,1);
        PUMP_READ_INT(m,"START_SENSOR",p->START_SENSOR,3);PUMP_READ_INT(m,"STOP_SENSOR",p->STOP_SENSOR,3);
        PUMP_READ_INT(m,"ON_OP",p->ON_OP,3);PUMP_READ_INT(m,"OFF_OP",p->OFF_OP,3);
        if(!real(m,"ON_FEET",&p->ON_FEET)||!real(m,"OFF_FEET",&p->OFF_FEET))return false;
        PUMP_READ_INT(m,"START_MS",p->START_MS,600000);PUMP_READ_INT(m,"STOP_MS",p->STOP_MS,600000);
        PUMP_READ_INT(m,"MIN_OFF_MS",p->MIN_OFF_MS,3600000);
    }
    return PUMP_ValidateConfig(c);
}
#define PUMP_JSON_NUM(j,k,x) cJSON_AddNumberToObject(j,k,x)
static cJSON *config_json(const PUMP_CONFIG_t *c){

    cJSON *j=cJSON_CreateObject();if(!j)return NULL;
    PUMP_JSON_NUM(j,"VERSION",c->VERSION);PUMP_JSON_NUM(j,"SYSTEM_ENABLED",c->SYSTEM_ENABLED);PUMP_JSON_NUM(j,"SENSOR_MASK",c->SENSOR_MASK);
    PUMP_JSON_NUM(j,"LOW_SENSOR",c->LOW_SENSOR);PUMP_JSON_NUM(j,"CONTROL_SOURCE",c->CONTROL_SOURCE);PUMP_JSON_NUM(j,"REMOTE_MODE_ENABLE",c->REMOTE_MODE_ENABLE);
    PUMP_JSON_NUM(j,"HIGH_FEET",c->HIGH_FEET);PUMP_JSON_NUM(j,"CRITICAL_FEET",c->CRITICAL_FEET);PUMP_JSON_NUM(j,"MAX_FEET",c->MAX_FEET);PUMP_JSON_NUM(j,"MISMATCH_FEET",c->MISMATCH_FEET);
    PUMP_JSON_NUM(j,"FAULT_CONFIRM_MS",c->FAULT_CONFIRM_MS);PUMP_JSON_NUM(j,"ULTRASONIC_TIMEOUT_MS",c->ULTRASONIC_TIMEOUT_MS);PUMP_JSON_NUM(j,"START_STAGGER_MS",c->START_STAGGER_MS);
    cJSON_AddItemToObject(j,"LEVEL_FEET",cJSON_CreateFloatArray(c->LEVEL_FEET,4));
    cJSON *a=cJSON_AddArrayToObject(j,"DEBOUNCE_MS");for(unsigned i=0;i<8;i++)if(a)cJSON_AddItemToArray(a,cJSON_CreateNumber(c->DEBOUNCE_MS[i]));
    a=cJSON_AddArrayToObject(j,"MOTORS");
    for(unsigned i=0;i<3 && a;i++){
        const PUMP_MOTOR_CONFIG_t *m=&c->MOTOR[i];cJSON *o=cJSON_CreateObject();if(!o)break;
        cJSON_AddItemToArray(a,o);
        PUMP_JSON_NUM(o,"ENABLED",m->ENABLED);PUMP_JSON_NUM(o,"START_SENSOR",m->START_SENSOR);PUMP_JSON_NUM(o,"STOP_SENSOR",m->STOP_SENSOR);
        PUMP_JSON_NUM(o,"ON_OP",m->ON_OP);PUMP_JSON_NUM(o,"OFF_OP",m->OFF_OP);PUMP_JSON_NUM(o,"ON_FEET",m->ON_FEET);PUMP_JSON_NUM(o,"OFF_FEET",m->OFF_FEET);
        PUMP_JSON_NUM(o,"START_MS",m->START_MS);PUMP_JSON_NUM(o,"STOP_MS",m->STOP_MS);PUMP_JSON_NUM(o,"MIN_OFF_MS",m->MIN_OFF_MS);
    }return j;
}
static esp_err_t status_handler(httpd_req_t *r){
    AUTH_CONTEXT_t ctx;
    if(JWT_AUTHORIZE_PERMISSION(r,PERM_VIEW_DEVICE,&ctx)!=ESP_OK)return ESP_OK;
    AUTH_SET_RESPONSE_HEADERS(r);return send_json(r,PUMP_SYSTEM_StatusJSON());
}
static esp_err_t config_handler(httpd_req_t *r){
    AUTH_CONTEXT_t ctx;
    if(JWT_AUTHORIZE_PERMISSION(r,PERM_SYSTEM_CONFIGURATION,&ctx)!=ESP_OK)return ESP_OK;
    AUTH_SET_RESPONSE_HEADERS(r);PUMP_CONFIG_t c;
    if(r->method==HTTP_GET){
        if(!PUMP_SYSTEM_GetConfig(&c))return httpd_resp_send_err(r,HTTPD_500_INTERNAL_SERVER_ERROR,"Pump system not started");
        return send_json(r,config_json(&c));
    }
    cJSON *j=body(r);bool valid=j&&parse_config(j,&c);cJSON_Delete(j);
    if(!valid)return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Invalid complete configuration");
    if(PUMP_SYSTEM_SaveConfig(&c)!=ESP_OK)return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Save rejected: service inhibit required or NVS error");
    httpd_resp_set_type(r,"application/json");return httpd_resp_sendstr(r,"{\"SAVED\":true,\"REBOOT_REQUIRED\":true}");
}
static esp_err_t mode_handler(httpd_req_t *r){
    AUTH_CONTEXT_t ctx;
    if(JWT_AUTHORIZE_PERMISSION(r,PERM_CONTROL_DEVICE,&ctx)!=ESP_OK)return ESP_OK;
    AUTH_SET_RESPONSE_HEADERS(r);
    cJSON *j=body(r);uint32_t lease;PUMP_MODE_t m=PUMP_AUTO;
    cJSON *v=j?cJSON_GetObjectItemCaseSensitive(j,"MODE"):NULL;
    bool valid=cJSON_IsString(v)&&(!strcmp(v->valuestring,"AUTO")||!strcmp(v->valuestring,"MANUAL"))&&integer(j,"LEASE_MS",300000,&lease);
    if(valid&&strcmp(v->valuestring,"MANUAL")==0)m=PUMP_MANUAL;
    cJSON_Delete(j);
    if(!valid||PUMP_SYSTEM_Mode(m,lease,ctx.USER_ID)!=ESP_OK)return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Mode request denied");
    httpd_resp_set_type(r,"application/json");return httpd_resp_sendstr(r,"{\"ACCEPTED\":true}");
}
/* Latest complete CSV rows, at most 16 KiB; full current and rotated files remain on SD. */
static esp_err_t log_handler(httpd_req_t *r){

    AUTH_CONTEXT_t ctx;
    if(JWT_AUTHORIZE_PERMISSION(r,PERM_VIEW_DEVICE,&ctx)!=ESP_OK)return ESP_OK;
    AUTH_SET_RESPONSE_HEADERS(r);
    if(!started||!SD_CARD_INITALIZE_SUCCESS_FLAG)
        return httpd_resp_send_err(r,HTTPD_404_NOT_FOUND,"SD log unavailable");
    const size_t cap=16384;

    char *data=malloc(cap+1);
    if(!data)return httpd_resp_send_err(r,HTTPD_500_INTERNAL_SERVER_ERROR,"No memory");
    if(xSemaphoreTake(log_lock,pdMS_TO_TICKS(500))!=pdTRUE){
        free(data);return httpd_resp_send_err(r,HTTPD_500_INTERNAL_SERVER_ERROR,"SD busy");
    }
    FILE *f=fopen(PUMP_LOG_PATH,"r");size_t len=0;long offset=0;bool ok=false;
    if(f){
        if(fseek(f,0,SEEK_END)==0){
            long size=ftell(f);
            if(size>=0){
                offset=size>(long)cap?size-(long)cap:0;
                if(fseek(f,offset,SEEK_SET)==0){
                    len=fread(data,1,cap,f);ok=!ferror(f);
                }
            }
        }
        fclose(f);
    }
    xSemaphoreGive(log_lock);
    if(!ok){free(data);return httpd_resp_send_err(r,HTTPD_404_NOT_FOUND,"Log unavailable");}
    size_t first=0;
    if(offset>0){while(first<len&&data[first]!='\n')first++;if(first<len)first++;}
    httpd_resp_set_type(r,"text/csv");
    esp_err_t e=httpd_resp_send(r,data+first,len-first);free(data);return e;
}

esp_err_t PUMP_HTTP_Register(httpd_handle_t srv){

    if(!srv)return ESP_ERR_INVALID_ARG;
    const httpd_uri_t handlers[]={
      {.uri="/PUMP_STATUS",.method=HTTP_GET,.handler=status_handler},
      {.uri="/PUMP_CONFIG",.method=HTTP_GET,.handler=config_handler},
      {.uri="/PUMP_CONFIG",.method=HTTP_POST,.handler=config_handler},
      {.uri="/PUMP_MODE",.method=HTTP_POST,.handler=mode_handler},
      {.uri="/PUMP_LOG",.method=HTTP_GET,.handler=log_handler},
      {.uri="/PUMP_LOG",.method=HTTP_OPTIONS,.handler=AUTH_CORS_PREFLIGHT_HANDLER},
      {.uri="/PUMP_STATUS",.method=HTTP_OPTIONS,.handler=AUTH_CORS_PREFLIGHT_HANDLER},
      {.uri="/PUMP_CONFIG",.method=HTTP_OPTIONS,.handler=AUTH_CORS_PREFLIGHT_HANDLER},
      {.uri="/PUMP_MODE",.method=HTTP_OPTIONS,.handler=AUTH_CORS_PREFLIGHT_HANDLER},
    };
    for(unsigned i=0;i<sizeof(handlers)/sizeof(handlers[0]);i++){
        esp_err_t e=httpd_register_uri_handler(srv,&handlers[i]);
        if(e!=ESP_OK){while(i>0){--i;httpd_unregister_uri_handler(srv,handlers[i].uri,handlers[i].method);}return e;}
    }return ESP_OK;
}
#endif /* PUMP_CONTROL_HOST_TEST */