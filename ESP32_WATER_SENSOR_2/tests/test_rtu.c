#include <assert.h>
#include <string.h>
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "esp_timer.h"
#include "UART_CONFIGURATION.h"
#include "rtu_fragment.inc" /* extracted from actual active UART_CONFIGURATION.c */
static uint8_t response[9];static size_t cursor,total;
static int fault_mode;
static int64_t timer_us;
SemaphoreHandle_t xSemaphoreCreateMutex(void){return (void*)1;}
int xSemaphoreTake(SemaphoreHandle_t h,TickType_t t){(void)h;(void)t;return 1;}
int xSemaphoreGive(SemaphoreHandle_t h){(void)h;return 1;}
void vTaskDelay(TickType_t n){timer_us+=1000*n;}
int64_t esp_timer_get_time(void){return timer_us;}
esp_err_t uart_param_config(uart_port_t p,const uart_config_t*c){(void)p;(void)c;return ESP_OK;}
esp_err_t uart_set_pin(uart_port_t p,int a,int b,int c,int d){(void)p;(void)a;(void)b;(void)c;(void)d;return ESP_OK;}
esp_err_t gpio_set_direction(int p,int m){(void)p;(void)m;return ESP_OK;}
esp_err_t gpio_set_level(int p,int m){(void)p;(void)m;return ESP_OK;}
esp_err_t uart_driver_install(uart_port_t p,int a,int b,int c,void*d,int e){(void)p;(void)a;(void)b;(void)c;(void)d;(void)e;return ESP_OK;}
esp_err_t uart_driver_delete(uart_port_t p){(void)p;return ESP_OK;}
esp_err_t uart_set_mode(uart_port_t p,int m){(void)p;(void)m;return ESP_OK;}
bool uart_is_driver_installed(uart_port_t p){(void)p;return false;}
esp_err_t uart_flush_input(uart_port_t p){(void)p;return ESP_OK;}
esp_err_t uart_wait_tx_done(uart_port_t p,uint32_t t){(void)p;(void)t;return ESP_OK;}
int uart_write_bytes(uart_port_t p,const void *v,size_t size){
    (void)p;const uint8_t *b=v;assert(size==8&&b[0]==1&&b[1]==4&&b[5]==2);
    assert(DCN_RTU_CRC(b,6)==((uint16_t)b[6]|((uint16_t)b[7]<<8)));
    response[0]=fault_mode==2?2:1;response[1]=4;response[2]=4;
    response[3]=0x12;response[4]=0x34;response[5]=0xab;response[6]=0xcd;
    uint16_t crc=DCN_RTU_CRC(response,7);response[7]=crc&255;response[8]=crc>>8;
    if(fault_mode==1)response[8]^=1;
    cursor=0;total=fault_mode==3?0:9;return size;
}
int uart_read_bytes(uart_port_t p,void *buf,uint32_t len,uint32_t ticks){
    (void)p;timer_us+=ticks*1000;
    if(cursor>=total)return 0;
    if(len>total-cursor)len=total-cursor;
    if(len>2)len=2; /* simulate fragmented response */
    memcpy(buf,response+cursor,len);cursor+=len;return len;
}
int main(void){
    assert(DCN_RS485_BusInit()==ESP_OK);
    uint16_t reg[2]={0,0};
    assert(DCN_RS485_ReadRegisters(1,4,0,2,reg,9600,0,1)==ESP_OK&&reg[0]==0x1234&&reg[1]==0xabcd);
    fault_mode=1;assert(DCN_RS485_ReadRegisters(1,4,0,2,reg,9600,0,1)==ESP_ERR_INVALID_CRC);
    fault_mode=2;assert(DCN_RS485_ReadRegisters(1,4,0,2,reg,9600,0,1)==ESP_ERR_INVALID_RESPONSE);
    fault_mode=3;assert(DCN_RS485_ReadRegisters(1,4,0,2,reg,9600,0,1)==ESP_ERR_TIMEOUT);
    assert(DCN_RS485_ReadRegisters(0,4,0,2,reg,9600,0,1)==ESP_ERR_INVALID_ARG);
    puts("PASS RTU fragmented response, request/response CRC, wrong address, timeout, invalid address");
}
