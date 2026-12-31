/*
 * USERS_CONFIGURATION.h
 *
 *  Created on: 24-Aug-2026
 */

#ifndef USER_MANAGER_H_
#define USER_MANAGER_H_


#include <stdint.h>
#include "esp_http_server.h"
#include "cJSON.h"

#define MAX_USERS 10
#define MASTER_ADMIN_COUNT  1
#define  MASTER_ADMIN_INDEX 0 

#define USER_ID_MAX_LEN              15
#define USER_NAME_MAX_LEN            25
#define USER_DATE_TIME_MAX_LEN       45
#define USER_ID_MAX_LEN              15
#define USER_DESIGNATION_MAX_LEN     25
#define USER_PASSWORD_MAX_LEN        12
#define USER_ROLE_MAX_LEN            15

typedef enum
{
    PERM_NONE = 0,
    PERM_VIEW_DEVICE,
    PERM_CONTROL_DEVICE,
    PERM_VIEW_USERS,
    PERM_CREATE_USER,
    PERM_UPDATE_USER,
    PERM_DELETE_USER,
    PERM_SYSTEM_CONFIGURATION,
    PERM_FACTORY_RESET

} USER_PERMISSION_t;


typedef enum{
    USER_ROLE_USER = 0,
    USER_ROLE_GUEST,
    USER_ROLE_ADMIN,
    USER_ROLE_OPERATOR_ADMIN,
    USER_ROLE_MASTER_ADMIN, 
    USER_ROLE_NONE

} USER_ROLE_t;

typedef struct {

    char USER_ID[USER_ID_MAX_LEN + 1];
    char USER_NAME[USER_NAME_MAX_LEN + 1];
    //char USER_DATE_TIME[USER_DATE_TIME_MAX_LEN + 1];
    char USER_DESIGNATION[USER_DESIGNATION_MAX_LEN + 1];
    char USER_PASSWORD[USER_PASSWORD_MAX_LEN + 1];
   // char  USER_ROLE[USER_ROLE_MAX_LEN + 1];
    USER_ROLE_t USER_ROLE;
    
} user_record_t;



typedef struct{

    bool authenticated;
    uint8_t user_index;
    USER_ROLE_t role;
    char USER_ID[USER_ID_MAX_LEN + 1];
    char USER_NAME[USER_NAME_MAX_LEN + 1];

} AUTH_CONTEXT_t;
extern AUTH_CONTEXT_t auth;
// Binary structure for the entire configuration
typedef struct {
	
    uint8_t  TOTAL_USER_STORED;
    uint32_t TOTAL_USER_CREATED;
    user_record_t USERS[MAX_USERS];
    
} USER_CONFIG_STRUCT ;

extern USER_CONFIG_STRUCT USER_CONFIG_DATA;

void INIT_USER_MANAGER(void);
void INIT_USER_MANAGER_URI(void);
esp_err_t USER_CONFIGURATION_NVS(const char* STATE , uint8_t USER_COUNT );  //USER_SAVE //USER_READ 
void CLEAR_ALL_USER_CONFIG_NVS(void);
cJSON * CREATE_USERS_CONFIG_JSON(uint8_t START_INDEX,uint8_t USER_TO_READ,uint8_t MAX_COUNT);
esp_err_t VALIDED_USERS_CONFIG_JSON(user_record_t *temp_user);
esp_err_t USER_CONFIGURATION_HANDLER(httpd_req_t *req);

esp_err_t PARSE_USERS_CONFIG_JSON(const char * CONTENT,user_record_t *temp_user);
esp_err_t PARSE_UPDATE_USERS_CONFIG_JSON(const char *CONTENT, user_record_t *temp_user);

int USER_ID_ALREADY_EXISTS(const char *user_id);


const char *USER_ROLE_TO_STRING(USER_ROLE_t role);
bool        AUTH_ROLE_ALLOWED(USER_ROLE_t user_role, USER_ROLE_t required_role);
bool        ROLE_HAS_PERMISSION(USER_ROLE_t role, USER_PERMISSION_t permission);




#endif /* MAIN_USERS_CONFIGURATION_H_ */
