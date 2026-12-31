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
/* SLAVE_SYSTEM_BASED energy adapter. Legacy ENERGY_METER.c is archived
 * because its original slave globals/dependencies are absent from this ZIP.
 * Register maps below are derived from that user's legacy code. Verify
 * exact model, word order, engineering units and CT ratio using the meter
 * manual/known load before enabling it. */
#include "PUMP_METER.h"
#include "PUMP_CONTROL.h"
#include "UART_CONFIGURATION.h"
#include "USERS_AUTH_API.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "nvs.h"
#include "cJSON.h"
#include <math.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#define METER_NVS "PUMP_METER"
#define METER_VERSION 1
typedef enum {METER_DISABLED,METER_EM368,METER_EM2M} METER_MODEL_t;
typedef struct {
    uint32_t version, baud, poll_ms;
    uint8_t model,address,parity,stop_bits;
} METER_CONFIG_t;
static METER_CONFIG_t config={METER_VERSION,9600,2000,METER_DISABLED,1,0,1};
static SemaphoreHandle_t meter_lock;
static uint32_t generation;
static bool meter_started;
static bool validate(const METER_CONFIG_t *c) {
    return c->version==METER_VERSION&&c->model<=METER_EM2M&&
      c->address>=1&&c->address<=247&&c->baud>=1200&&c->baud<=115200&&
      c->poll_ms>=1000&&c->poll_ms<=60000&&c->parity<=2&&
      (c->stop_bits==1||c->stop_bits==2);
}
static const char *model_text(unsigned m) {
    return m==METER_EM368?"EM368":m==METER_EM2M?"EM2M":"DISABLED";
}
/* Legacy Selec map: low word first, bytes big endian inside a register. */
static float float_low_word(const uint16_t *r,unsigned off) {
    uint32_t bits=((uint32_t)r[off+1]<<16)|r[off];float f;memcpy(&f,&bits,sizeof(f));return f;
}
static void meter_task(void *arg) {
    (void)arg;
    while(1) {
        xSemaphoreTake(meter_lock,portMAX_DELAY);
        METER_CONFIG_t c=config;uint32_t gen=generation;
        xSemaphoreGive(meter_lock);
        if(c.model==METER_DISABLED) {
            PUMP_SYSTEM_EnergyUpdate("",false,false,NAN,NAN,NAN,NAN,NAN);
            vTaskDelay(pdMS_TO_TICKS(1000));continue;
        }
        uint16_t registers[34];
        unsigned n=c.model==METER_EM368?18:34;
        char id[24];snprintf(id,sizeof(id),"%s-%u",model_text(c.model),c.address);
        esp_err_t ret=DCN_RS485_ReadRegisters(c.address,4,0,n,registers,c.baud,c.parity,c.stop_bits);
        bool valid=ret==ESP_OK;
        if(!valid){char msg[96];snprintf(msg,sizeof(msg),"%s RS485 poll: %s",id,esp_err_to_name(ret));PUMP_FAIL(msg);}
        float v=NAN,i=NAN,p=NAN,e=NAN,pf=NAN;
        if(valid){
            e=float_low_word(registers,0);p=float_low_word(registers,14);
            pf=float_low_word(registers,c.model==METER_EM368?12:24);
            if(c.model==METER_EM2M){v=float_low_word(registers,20);i=float_low_word(registers,22);}
            valid=isfinite(e)&&e>=0&&isfinite(p)&&isfinite(pf)&&fabsf(pf)<=1.0f&&
              (c.model==METER_EM368||(isfinite(v)&&v>=0&&isfinite(i)&&i>=0));
        }
        xSemaphoreTake(meter_lock,portMAX_DELAY);
        if(gen==generation) PUMP_SYSTEM_EnergyUpdate(id,true,valid,v,i,p,e,pf);
        xSemaphoreGive(meter_lock);
        vTaskDelay(pdMS_TO_TICKS(c.poll_ms));
    }
}
esp_err_t PUMP_METER_Start(void) {
    if(meter_started) PUMP_RETURN_ERROR(ESP_ERR_INVALID_STATE,"Meter already started");
    if(DCN_RS485_BusInit()!=ESP_OK) PUMP_RETURN_ERROR(ESP_FAIL,"RS485 bus initialization failed");
    meter_lock=xSemaphoreCreateMutex();if(!meter_lock) PUMP_RETURN_ERROR(ESP_ERR_NO_MEM,"Meter mutex allocation failed");
    nvs_handle_t h;
    if(nvs_open(METER_NVS,NVS_READONLY,&h)==ESP_OK) {
        METER_CONFIG_t saved;size_t len=sizeof(saved);
        if(nvs_get_blob(h,"CONFIG",&saved,&len)==ESP_OK&&len==sizeof(saved)&&validate(&saved))config=saved;
        nvs_close(h);
    }
    if(xTaskCreate(meter_task,"PUMP_METER",4096,NULL,3,NULL)!=pdPASS){
        vSemaphoreDelete(meter_lock);meter_lock=NULL;PUMP_RETURN_ERROR(ESP_ERR_NO_MEM,"Meter task allocation failed");
    }
    meter_started=true;return ESP_OK;
}
static bool number(cJSON *j,const char *name,unsigned min,unsigned max,unsigned *value) {
    cJSON *v=cJSON_GetObjectItemCaseSensitive(j,name);
    if(!cJSON_IsNumber(v)||!isfinite(v->valuedouble)||v->valuedouble<min||v->valuedouble>max||
       floor(v->valuedouble)!=v->valuedouble)return false;
    *value=(unsigned)v->valuedouble;return true;
}
static esp_err_t send_config(httpd_req_t *req) {
    xSemaphoreTake(meter_lock,portMAX_DELAY);METER_CONFIG_t c=config;xSemaphoreGive(meter_lock);
    char json[240];snprintf(json,sizeof(json),
        "{\"MODEL\":\"%s\",\"ADDRESS\":%u,\"BAUD\":%lu,\"PARITY\":%u,\"STOP_BITS\":%u,\"POLL_MS\":%lu}",
        model_text(c.model),c.address,(unsigned long)c.baud,c.parity,c.stop_bits,(unsigned long)c.poll_ms);
    httpd_resp_set_type(req,"application/json");return httpd_resp_sendstr(req,json);
}
static esp_err_t meter_handler(httpd_req_t *req) {
    AUTH_CONTEXT_t ctx;
    if(JWT_AUTHORIZE_PERMISSION(req,req->method==HTTP_GET?PERM_VIEW_DEVICE:PERM_SYSTEM_CONFIGURATION,&ctx)!=ESP_OK)return ESP_OK;
    AUTH_SET_RESPONSE_HEADERS(req);
    if(!meter_started)return PUMP_HTTP_ERROR(req,HTTPD_500_INTERNAL_SERVER_ERROR,"Meter task unavailable");
    if(req->method==HTTP_GET)return send_config(req);
    char body[256];size_t n=0;
    if(!req->content_len||req->content_len>=sizeof(body))return PUMP_HTTP_ERROR(req,HTTPD_400_BAD_REQUEST,"Invalid body");
    while(n<req->content_len){int r=httpd_req_recv(req,body+n,req->content_len-n);if(r<=0)return ESP_FAIL;n+=r;}
    if(memchr(body,0,n))return PUMP_HTTP_ERROR(req,HTTPD_400_BAD_REQUEST,"Invalid body");
    body[n]=0;cJSON *j=cJSON_ParseWithOpts(body,NULL,true);
    cJSON *m=j?cJSON_GetObjectItemCaseSensitive(j,"MODEL"):NULL;
    unsigned a,b,pa,st,poll;METER_CONFIG_t c={.version=METER_VERSION};
    bool ok=cJSON_IsObject(j)&&cJSON_IsString(m)&&m->valuestring&&
      number(j,"ADDRESS",1,247,&a)&&number(j,"BAUD",1200,115200,&b)&&
      number(j,"PARITY",0,2,&pa)&&number(j,"STOP_BITS",1,2,&st)&&number(j,"POLL_MS",1000,60000,&poll);
    if(ok) {
        if(!strcmp(m->valuestring,"DISABLED"))c.model=METER_DISABLED;
        else if(!strcmp(m->valuestring,"EM368"))c.model=METER_EM368;
        else if(!strcmp(m->valuestring,"EM2M"))c.model=METER_EM2M;
        else ok=false;
        c.address=a;c.baud=b;c.parity=pa;c.stop_bits=st;c.poll_ms=poll;
    }
    cJSON_Delete(j);
    if(!ok||!validate(&c))return PUMP_HTTP_ERROR(req,HTTPD_400_BAD_REQUEST,"Invalid meter configuration");
    xSemaphoreTake(meter_lock,portMAX_DELAY);
    nvs_handle_t h;esp_err_t r=nvs_open(METER_NVS,NVS_READWRITE,&h);
    if(r==ESP_OK){r=nvs_set_blob(h,"CONFIG",&c,sizeof(c));if(r==ESP_OK)r=nvs_commit(h);nvs_close(h);}
    if(r==ESP_OK){config=c;generation++;PUMP_SYSTEM_EnergyUpdate(model_text(c.model),c.model!=METER_DISABLED,false,NAN,NAN,NAN,NAN,NAN);}
    xSemaphoreGive(meter_lock);
    if(r!=ESP_OK)return PUMP_HTTP_ERROR(req,HTTPD_500_INTERNAL_SERVER_ERROR,"NVS commit failed");
    PUMP_ACTIVITY_LOG("CONFIG_CHANGE",ctx.USER_ID,"Pump feeder meter configuration saved");
    return send_config(req);
}
esp_err_t PUMP_METER_Register(httpd_handle_t server) {
    const httpd_uri_t routes[]={
      {.uri="/PUMP_METER_CONFIG",.method=HTTP_GET,.handler=meter_handler},
      {.uri="/PUMP_METER_CONFIG",.method=HTTP_POST,.handler=meter_handler},
      {.uri="/PUMP_METER_CONFIG",.method=HTTP_OPTIONS,.handler=AUTH_CORS_PREFLIGHT_HANDLER}};
    for(unsigned i=0;i<3;i++){
        esp_err_t r=httpd_register_uri_handler(server,&routes[i]);
        if(r!=ESP_OK){while(i>0){i--;httpd_unregister_uri_handler(server,routes[i].uri,routes[i].method);}return r;}
    }
    return ESP_OK;
}

PUMP_ENERGY_t PUMP_ENERGY;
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
    if (changed && configured && !valid) PUMP_FAIL("RS485 energy meter poll invalid");
    if (changed) PUMP_ACTIVITY_LOG("METER_STATUS", "SYSTEM",!configured ? "Meter not configured" :valid ? "Meter data available" : "Meter read failed");
}

