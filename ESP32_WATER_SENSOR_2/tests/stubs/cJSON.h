#pragma once
#include <stdbool.h>
typedef struct cJSON {struct cJSON *next,*child; char *valuestring,*string; double valuedouble;} cJSON;
cJSON *cJSON_CreateObject(void);
void cJSON_Delete(cJSON*);
void cJSON_free(void*);
cJSON *cJSON_AddStringToObject(cJSON*,const char*,const char*);
cJSON *cJSON_AddBoolToObject(cJSON*,const char*,bool);
cJSON *cJSON_AddNumberToObject(cJSON*,const char*,double);
cJSON *cJSON_AddNullToObject(cJSON*,const char*);
char *cJSON_PrintUnformatted(cJSON*);
cJSON *cJSON_ParseWithOpts(const char*,const char**,bool);
cJSON *cJSON_GetObjectItemCaseSensitive(cJSON*,const char*);
bool cJSON_IsObject(const cJSON*);
bool cJSON_IsNumber(const cJSON*);
bool cJSON_IsBool(const cJSON*);
bool cJSON_IsTrue(const cJSON*);
bool cJSON_IsString(const cJSON*);
