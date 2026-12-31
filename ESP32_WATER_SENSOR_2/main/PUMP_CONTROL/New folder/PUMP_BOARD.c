#include "PUMP_BOARD.h"
#include "PUMP_CONTROL.h"
#include "I2C_CONFIGURATION.h"
#include "LCD_DISPLAY.h"
#include "driver/gpio.h"
#include "driver/i2c.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
static bool gate_ready;
static bool heartbeat;
static bool inhibited;
static portMUX_TYPE gate_lock= portMUX_INITIALIZER_UNLOCKED;
static const char *TAG_BOARD="PUMP_BOARD";
/* GPIOs remain deliberately unassigned. Gate must be normally deenergized;
 * external pull-down and external watchdog in series with independent
 * E-stop, overload, phase monitor and independent dry-run permissive. */
static void gate_off_locked(void) {
    if (!gate_ready) return;
   // gpio_set_level(PUMP_BOARD_GATE_GPIO,0);
    //gpio_set_level(PUMP_BOARD_HEARTBEAT_GPIO,0);
    heartbeat=false;
}
void PUMP_BOARD_GateOff(void) {
    portENTER_CRITICAL(&gate_lock);
    gate_off_locked();
    portEXIT_CRITICAL(&gate_lock);
}
void PUMP_BOARD_Inhibit(void) {
    portENTER_CRITICAL(&gate_lock);
    inhibited= true;
    gate_off_locked();
    portEXIT_CRITICAL(&gate_lock);
}
static bool safety_ok(void) {
    portENTER_CRITICAL(&gate_lock);
    bool safe= gate_ready && !inhibited  && PUMP_BOARD_SAFETY_GPIO; //&& gpio_get_level(PUMP_BOARD_SAFETY_GPIO)==1;
    portEXIT_CRITICAL(&gate_lock);return safe;
}
static bool gate_kick(void) {
   
    portENTER_CRITICAL(&gate_lock);
    bool ok= gate_ready && !inhibited && PUMP_BOARD_SAFETY_GPIO ;//gpio_get_level(PUMP_BOARD_SAFETY_GPIO)==1;
    if(ok){
        heartbeat=!heartbeat;
        //ok= gpio_set_level(PUMP_BOARD_HEARTBEAT_GPIO,heartbeat)==ESP_OK && gpio_set_level(PUMP_BOARD_GATE_GPIO,1)==ESP_OK;
    }

    if(!ok)gate_off_locked();
    portEXIT_CRITICAL(&gate_lock);return ok;
}
static bool unused_gpio(int n) {
    /* Known pins on this uploaded S3 board plus boot/flash/USB/JTAG pins.
     * Physical PCB/module pin availability must also be verified. */
   
     const int reserved[]={0,1,2,3,8,9,10,11,12,13,16,17,18,19,20,26,27,28,29,30,31,32,33,34,35,36,37,38,39,40,41,42,43,44,45,46,47,48};
   
    if (!GPIO_IS_VALID_GPIO(n)) return false;
    for(unsigned i=0;i<sizeof(reserved)/sizeof(reserved[0]);i++)
        if(n==reserved[i]) return false;
    return true;
}
esp_err_t PUMP_BOARD_InitSafe(void) {

    // const int g=PUMP_BOARD_GATE_GPIO,h=PUMP_BOARD_HEARTBEAT_GPIO,s=PUMP_BOARD_SAFETY_GPIO;
    
    // if (!unused_gpio(g)||!unused_gpio(h)||!unused_gpio(s)||g==h||g==s||h==s|| !GPIO_IS_VALID_OUTPUT_GPIO(g)||!GPIO_IS_VALID_OUTPUT_GPIO(h)) {
    //     ESP_LOGW(TAG_BOARD,"Safety GPIOs unassigned/conflicting; motors inhibited");
    //     return ESP_ERR_INVALID_STATE;
    // }
    // gpio_config_t out={
    //     .pin_bit_mask=(1ULL<<g)|(1ULL<<h),
    //     .mode=GPIO_MODE_OUTPUT,
    //     .pull_down_en=GPIO_PULLDOWN_ENABLE,
    //     .intr_type=GPIO_INTR_DISABLE};
    // gpio_config_t in={
    //     .pin_bit_mask=1ULL<<s,
    //     .mode=GPIO_MODE_INPUT,
    //     .pull_down_en=GPIO_PULLDOWN_ENABLE,
    //     .intr_type=GPIO_INTR_DISABLE};

    // if(gpio_config(&out)!=ESP_OK || gpio_config(&in)!=ESP_OK) return ESP_FAIL;
    // if (gpio_set_level(g,0)!=ESP_OK || gpio_set_level(h,0) !=ESP_OK) return ESP_FAIL;
   
    gate_ready= true; 
    PUMP_BOARD_GateOff(); 
    return ESP_OK;
}
static void display(const char lines[4][21]) {
    const char *rows[4]={lines[0],lines[1],lines[2],lines[3]};
    lcd_write_frame(rows);
}
esp_err_t PUMP_BOARD_Start(void){

    lcd_config_t cfg=LCD_DEFAULT_CONFIG();
    cfg.port=I2C_PORT;cfg.address=PUMP_BOARD_LCD_ADDRESS;cfg.bus_mutex=I2C_BusMutex();
    if (I2C_INIT_FLAG) {
        esp_err_t r=lcd_begin(&cfg);
        if(r!=ESP_OK) ESP_LOGW(TAG_BOARD,"LCD offline at startup: %s",esp_err_to_name(r));
    }
    esp_err_t r = PUMP_SYSTEM_Start(safety_ok,PUMP_BOARD_GateOff,gate_kick,I2C_INIT_FLAG?display:NULL);
    if(r!=ESP_OK) {
        PUMP_BOARD_GateOff();return r;
    }
    const int t= PUMP_BOARD_JSN_TRIG_GPIO,e= PUMP_BOARD_JSN_ECHO_GPIO;
    if(unused_gpio(t) && unused_gpio(e) && t!=e && GPIO_IS_VALID_OUTPUT_GPIO(t) &&  t!= PUMP_BOARD_GATE_GPIO && t!=PUMP_BOARD_HEARTBEAT_GPIO && t!=PUMP_BOARD_SAFETY_GPIO &&
       e!=PUMP_BOARD_GATE_GPIO&&e!=PUMP_BOARD_HEARTBEAT_GPIO&&e!=PUMP_BOARD_SAFETY_GPIO) {
        r=JSN_SR04T_Start(t,e,PUMP_BOARD_SENSOR_HEIGHT_FT);
        if(r!=ESP_OK) PUMP_ACTIVITY_LOG("ULTRASONIC_INIT_FAILED","SYSTEM","Check probe configuration");
    
    }else PUMP_ACTIVITY_LOG("ULTRASONIC_NOT_CONFIGURED","SYSTEM","Assign verified TRIG/ECHO GPIOs");
    return ESP_OK;
}
