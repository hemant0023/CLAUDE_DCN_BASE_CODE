#include <assert.h>
#include <string.h>
#include "TCA9555_GPIO_EXT.h"
#include "I2C_CONFIGURATION.h"
static uint8_t regs[8];static int writes,gate_off;static bool fail_write;
void PUMP_BOARD_GateOff(void){gate_off++;}
SemaphoreHandle_t xSemaphoreCreateRecursiveMutex(void){return(void*)1;}
int xSemaphoreTakeRecursive(SemaphoreHandle_t h,TickType_t t){(void)h;(void)t;return 1;}
int xSemaphoreGiveRecursive(SemaphoreHandle_t h){(void)h;return 1;}
esp_err_t I2C_write(uint8_t addr,uint8_t r,uint8_t v){
 assert(addr==0x20&&r<8);
 if(fail_write)return ESP_FAIL;
 writes++;
 if(r==7&&v==0x80)assert((regs[3]&7)==7); /* OFF latch before direction */
 regs[r]=v;return ESP_OK;
}
esp_err_t I2C__read(uint8_t addr,uint8_t r,uint8_t *d,size_t n){assert(addr==0x20&&r+n<=8);memcpy(d,regs+r,n);return ESP_OK;}
int main(void){
 SYSTEM_TCA9555();assert(TCA.INITIALIZED&&TCA.CONFIG0==255&&TCA.CONFIG1==128);
 assert(TCA.PIN[15].MODE==PIN_INPUT&&TCA.PIN[4].MODE==PIN_INPUT);
 assert((regs[3]&7)==7);/* three active-low relays OFF */
 assert(TCA9555_WITE_OUTPUT(C9,true)==ESP_OK&&(regs[3]&7)==6);
 assert(TCA9555_WITE_OUTPUT(C13,true)==ESP_OK&&(regs[3]&7)==6);
 fail_write=true;assert(TCA9555_WITE_OUTPUT(C9,false)!=ESP_OK&&!TCA.INITIALIZED&&gate_off==1);
 fail_write=false;int previous=writes;
 assert(TCA9555_WITE_OUTPUT(C14,true)!=ESP_OK&&writes==previous);
 puts("PASS TCA pin assignment, OFF latch preload, LED/motor bit isolation, failed write prevents stale shadow writes");
}
