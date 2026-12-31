#include <assert.h>
#include <time.h>
#include "SD_CARD.h"
#undef MOUNT_POINT
#define MOUNT_POINT "/tmp/dcn_pump_test_sd"
static time_t wall=1797854400;
static time_t fake_time(time_t *p) {if(p)*p=wall;return wall;}
#define time fake_time
#include "../main/PUMP_CONTROL.c"
#undef time
static uint64_t fake_ms=10000;
static PUMP_EVENT_t events[100];
static unsigned n;
int64_t esp_timer_get_time(void){return fake_ms*1000;}
int xSemaphoreTake(SemaphoreHandle_t s,TickType_t t){(void)s;(void)t;return 1;}
int xSemaphoreGive(SemaphoreHandle_t s){(void)s;return 1;}
int xQueueSend(QueueHandle_t q,const void *v,TickType_t t){(void)q;(void)t;assert(n<100);events[n++]=*(const PUMP_EVENT_t*)v;return 1;}
static void step(PUMP_RUNTIME_t *r,PUMP_STATUS_t *p,bool first,unsigned seconds){
    const char actors[3][16]={"LOCAL","LOCAL","LOCAL"};
    fake_ms+=seconds*1000;wall+=seconds;
    PUMP_RuntimeTick(r,p,actors,first);
}
int main(void){
    PUMP_DefaultConfiguration();assert(PUMP_ValidateConfig());
    assert(PUMP_SOURCE==PUMP_FLOAT_ONLY);
    PUMP_STATUS_t p={.SOURCE=PUMP_FLOAT_ONLY,.INPUT_READY=true,.FLOAT_READY=true,.OUTPUT_KNOWN=true};
    for(int a=0;a<2;a++)for(int m=0;m<2;m++){
        PUMP_SelectMode(&p,m,a,true);
        assert(p.OFF==((!m&&!a)||(m&&a)));
        assert(p.SELECTOR_ERROR==(m&&a));
        assert(p.MANUAL==(m&&!a));
    }
    PUMP_SelectMode(&p,true,false,false);assert(p.OFF&&!PUMP_Allowed(&p));
    PUMP_SelectMode(&p,true,false,true);PUMP_CheckLevel(&p);
    assert(p.MANUAL&&p.LEVEL_TOO_LOW&&PUMP_Allowed(&p));
    p.SENSOR[3]=true;PUMP_CheckLevel(&p);assert(p.SENSOR_ERROR&&PUMP_Allowed(&p));
    p.INTERLOCK_ERROR=true;assert(!PUMP_Allowed(&p));p.INTERLOCK_ERROR=false;
    p.IO_ERROR=true;assert(!PUMP_Allowed(&p));p.IO_ERROR=false;
    for(int src=0;src<=2;src++){p.SOURCE=src;assert(PUMP_Allowed(&p));}
    p.SOURCE=PUMP_FLOAT_ONLY;PUMP_SelectMode(&p,false,true,true);PUMP_CheckLevel(&p);assert(!PUMP_Allowed(&p));
    p.SENSOR[3]=false;bool demand[3]={0};
    for(int i=0;i<4;i++){p.SENSOR[i]=true;PUMP_CheckLevel(&p);PUMP_AutoControl(&p,demand);for(int m=0;m<3;m++)assert(demand[m]==(i>=m+1));}
    assert(PUMP_Allowed(&p));
    p.SOURCE=PUMP_ULTRASONIC_ONLY;p.LEVEL_VALID=true;p.LEVEL_FEET=5;
    PUMP_CheckLevel(&p);PUMP_AutoControl(&p,demand);assert(demand[0]&&demand[1]&&demand[2]);
    p.LEVEL_FEET=4.5;PUMP_AutoControl(&p,demand);assert(demand[0]&&demand[1]&&!demand[2]);
    p.LEVEL_FEET=3.5;PUMP_AutoControl(&p,demand);assert(demand[0]&&!demand[1]);
    p.SOURCE=PUMP_COMBINED;p.LEVEL_FEET=5;PUMP_CheckLevel(&p);assert(PUMP_Allowed(&p));PUMP_AutoControl(&p,demand);assert(demand[2]);
    p.SENSOR[1]=false;PUMP_CheckLevel(&p);assert(!PUMP_Allowed(&p));p.SENSOR[1]=true;
    PUMP_SelectMode(&p,true,false,true);bool armed[3]={0};
    p.SWITCH[2]=true;PUMP_ManualControl(&p,demand,armed);assert(!demand[2]);
    p.SWITCH[2]=false;PUMP_ManualControl(&p,demand,armed);
    p.SWITCH[2]=true;PUMP_ManualControl(&p,demand,armed);assert(demand[2]&&!demand[0]&&!demand[1]);
    float a[]={100,101,102,99,400},average=0;assert(JSN_FilterSamples(a,5,&average)&&fabsf(average-100.5f)<0.01f);
    PUMP_RUNTIME_t rt={0};p.MOTOR[2]=false;step(&rt,&p,true,0);
    p.MOTOR[2]=true;step(&rt,&p,false,1);step(&rt,&p,false,60);
    p.MOTOR[2]=false;step(&rt,&p,false,30);assert(n==5&&events[0].daily_checkpoint);
    assert(!strcmp(events[1].reason,"MOTOR_START")&&events[1].motor==3);
    assert(events[2].daily_checkpoint&&events[2].day_delta[2]==60000);
    assert(!strcmp(events[3].reason,"MOTOR_STOP")&&events[3].duration_ms==90000);
    assert(events[4].daily_checkpoint&&events[4].day_delta[2]==30000);
    char path[96];assert(PUMP_DailyPath(events[2].day,path,sizeof(path)));remove(path);
    assert(PUMP_WriteDaily(&events[0]));assert(PUMP_WriteDaily(&events[2]));assert(PUMP_WriteDaily(&events[4]));
    FILE *f=fopen(path,"r");assert(f);char line[160];while(fgets(line,sizeof(line),f)) {}assert(strstr(line,",0,0,90000"));fclose(f);
    PUMP_EVENT_t e=events[3];e.meter=(PUMP_ENERGY_t){.configured=true,.valid=true,.sample_ms=e.monotonic_ms-100,.voltage_v=415,.current_a=12.5,.power_kw=7.5,.energy_kwh=100,.pf=.9};
    strcpy(e.meter.id,"FEEDER1");assert(PUMP_MeterFresh(&e));remove(MOUNT_POINT "/test.csv");
    assert(PUMP_WriteEventCSV(&e,MOUNT_POINT "/test.csv",MOUNT_POINT "/test.old"));
    e.monotonic_ms+=20000;assert(!PUMP_MeterFresh(&e));assert(PUMP_WriteEventCSV(&e,MOUNT_POINT "/test.csv",MOUNT_POINT "/test.old"));
    n=0;p.MOTOR[2]=true;step(&rt,&p,false,1);wall+=3600;step(&rt,&p,false,1);
    bool clock=false,undated=false;
    for(unsigned i=0;i<n;i++){if(!strcmp(events[i].reason,"CLOCK_CHANGE"))clock=true;if(events[i].daily_checkpoint&&!strcmp(events[i].day,"UNDATED"))undated=true;}
    assert(clock&&undated);
    puts("PASS selector, independent manual and dry S1, hardware interlock veto, AUTO sources, filtering, runtime and daily CSV, meter staleness, clock jump");
}
