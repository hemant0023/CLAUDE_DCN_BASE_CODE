#include "PUMP_CONTROL.h"
/*
 * USERS_CONFIGURATION.c
 *
 *  Created on: 24-Aug-2026
 *      Author: Acer
 */

#include <stdint.h>
#include "esp_http_server.h"
#include "stdbool.h"
#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <string.h>
#include "unistd.h"
#include <math.h>
#include <inttypes.h>

#include <esp_log.h>
#include <esp_err.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "esp_wifi.h"
#include "esp_mac.h"
#include "esp_netif.h"

#include "esp_event.h"
#include "cJSON.h"

// #include "I2C_CONFIGURATION.h"
 #include "RTC_CONFIGURATION.h"
#include "GLOBAL_VARIABLE.h"
// #include "CUSTUM_EVENT.h"
// #include <WIFI_CONFIGURATION.h>
#include <HTTP_SERVER.h>
#include <CUSTUM_NVS_CONFIGURATION.h>
// #include "SIREN_SYSTEM.h"
// #include "TCA9555_GPIO_EXT.h"
// #include <UART_CONFIGURATION.h>
// #include "OTHERS_CHANNEL_MODBUS.h"
// #include "DCN_CONFIGURATION.h"


#include "USERS_CONFIGURATION.h"
#include "JWT_AUTH.h"
#include "USERS_AUTH_API.h"

#define TAG "USER_MANAGER"
#define NVS_NAMESPACE "USER_NVS"
#define NVS_KEY_USERS "USER_CONT"

typedef struct
{
    uint8_t  TOTAL_USER_STORED;
    uint32_t TOTAL_USER_CREATED;
} USER_META_STRUCT;



USER_META_STRUCT USER_META = {0};
USER_CONFIG_STRUCT USER_CONFIG_DATA = {0};
AUTH_CONTEXT_t auth = {0};

// GET JSON

// API : http:192.168.4.1//USER_CONFIGURATION    METHOD HTTP_GET

// JSON FORMAT:
// {
//     "USER_CONFIGURATION": {
//         "USER_AVAILABLE_COUNT": 5,
//         "USERS": {
//             "U_1": {
//                 "USER_ID": "MOHIT@123",
//                 "USER_NAME": "mohit patel"
//                 "USER_DESIGNATION": "",
//             },
//             "U_2": {
//                 "USER_NAME": "PETER PAWAR"
//                 "USER_ID": "PETER@123",
//                 "USER_DESIGNATION": "",
//             },
//             "U_3": {
//                 "USER_ID": "HARSH@123",
//                 "USER_NAME": "HARSH"
//                 "USER_DESIGNATION": "",
//             },
//             "U_4": {
//                 "USER_ID": "hakaa@123",
//                 "USER_NAME": "HAKAA"
//                 "USER_DESIGNATION": "",
//             },
//             "U_5": {
//                 "USER_ID": "suuuuu@123",
//                 "USER_NAME": "suuuu"
//                 "USER_DESIGNATION": "",
//             }
//
//         }
//     }
// }

/*esp_err_t FETCH_HTTP_POST_CONTENT(httpd_req_t *req, char **content_out)
{
    #define TAG_FETCH "FETCH_HTTP_POST_CONTENT"

    if (!req || !content_out) {
        ESP_LOGE(TAG_FETCH, "Invalid argument");
        return ESP_FAIL;
    }

    size_t content_len = req->content_len;

    if (content_len == 0) {
        ESP_LOGW(TAG_FETCH, "No content received");
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "No content");
        return ESP_FAIL;
    }

    // Free any previously allocated buffer
    if (*content_out) {
        free(*content_out);
        *content_out = NULL;
    }

    // Allocate new buffer (+1 for '\0')
    *content_out = (char *)calloc(content_len + 1, 1);
    if (!*content_out) {
        ESP_LOGE(TAG_FETCH, "Failed to allocate %d bytes", content_len);
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Memory allocation failed");
        return ESP_FAIL;
    }

    size_t received = 0;
    while (received < content_len) {
        int ret = httpd_req_recv(req, *content_out + received, content_len - received);
        if (ret < 0) {
            if (ret == HTTPD_SOCK_ERR_TIMEOUT) {
                ESP_LOGW(TAG_FETCH, "Socket timeout, retrying...");
                continue;
            }
            ESP_LOGE(TAG_FETCH, "Receive failed: %d", ret);
            httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Failed to receive data");
            free(*content_out);
            *content_out = NULL;
            return ESP_FAIL;

        } else if (ret == 0) {
            ESP_LOGE(TAG_FETCH, "Connection closed by peer");
            httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Connection closed");
            free(*content_out);
            *content_out = NULL;
            return ESP_FAIL;
        }
        received += ret;
    }

    (*content_out)[content_len] = '\0';
    ESP_LOGI(TAG_FETCH, "Received %d bytes POST content", content_len);

    return ESP_OK;
}*/



const char *USER_ROLE_TO_STRING(USER_ROLE_t role)
{
    switch (role)
    {
        case USER_ROLE_USER:
            return "USER";

        case USER_ROLE_ADMIN:
            return "ADMIN";

        case USER_ROLE_MASTER_ADMIN:
            return "MASTER_ADMIN";

        default:
            return "UNKNOWN";
    }
}


USER_ROLE_t PARSE_USER_ROLE(const char *role){

    if (strcmp(role, "USER") == 0)
    {
        return USER_ROLE_USER;
    }

    if (strcmp(role, "ADMIN") == 0)
    {
        return USER_ROLE_ADMIN;
    }

    if (strcmp(role, "MASTER_ADMIN") == 0)
    {
        return USER_ROLE_MASTER_ADMIN;
    }

    return -1;
}

bool AUTH_ROLE_ALLOWED(USER_ROLE_t user_role,USER_ROLE_t required_role){

    switch (required_role){

        case USER_ROLE_USER:

            return (user_role == USER_ROLE_USER);

        case USER_ROLE_ADMIN:

            return (user_role == USER_ROLE_ADMIN) ;


        case USER_ROLE_MASTER_ADMIN:

            return (user_role == USER_ROLE_MASTER_ADMIN);


        default:

            return false;
    }
}

bool ROLE_HAS_PERMISSION(USER_ROLE_t role,USER_PERMISSION_t permission)
{
    switch (role){

        case USER_ROLE_USER:

            return
                permission == PERM_VIEW_DEVICE || permission == PERM_CONTROL_DEVICE;

        case USER_ROLE_ADMIN:

            return
                permission == PERM_VIEW_DEVICE ||
                permission == PERM_CONTROL_DEVICE ||
                permission == PERM_VIEW_USERS ||
                permission == PERM_SYSTEM_CONFIGURATION;


        case USER_ROLE_MASTER_ADMIN:

            return true;


        default:

        return false;
    }
}

// bool IS_USER_LOGGED_IN(void){

//     return AUTH_SESSION.authenticated;
// }
// void LOGOUT_USER(void){
//     ESP_LOGI("LOGOUT_USER","LOGOUT USER=%s",AUTH_SESSION.USER_ID);
//     memset(&AUTH_SESSION, 0, sizeof(AUTH_SESSION));
// }
// if (!AUTH_SESSION.authenticated)
// {    
//        httpd_resp_set_status(req, "401 Unauthorized");
//        httpd_resp_set_type(req, "application/json");
//        const char *response ="{\"authenticated\":false,\"redirect\":\"/login.html\"}";
//        httpd_resp_send(req, response, HTTPD_RESP_USE_STRLEN);

//         return ESP_OK;
// }

// if (!AUTH_ROLE_ALLOWED(AUTH_SESSION.role, USER_ROLE_ADMIN))
// {
//     httpd_resp_set_status(req, "403 Forbidden");
//     httpd_resp_send(req,"{\"error\":\"Access denied\"}",HTTPD_RESP_USE_STRLEN);
//     return ESP_OK;
// }



esp_err_t AUTHENTICATE_USER(const char *username, const char *password,user_record_t **matched_user){
	
    if (username == NULL || password == NULL || matched_user == NULL){
		return ESP_ERR_INVALID_ARG;
	}

	*matched_user = NULL;

	//for (uint8_t i = 0; i < USER_CONFIG_DATA.TOTAL_USER_STORED; i++){

         for (uint8_t i = 0;i < MAX_USERS; i++){
    
            if (USER_CONFIG_DATA.USERS[i].USER_ID[0] == '\0'){
               continue;
            }

          

		user_record_t *user = &USER_CONFIG_DATA.USERS[i];

           ESP_LOGW("AUTHENTICATE_USER", "USER_ID not found: %s/%s", user->USER_ID, username);

		if (strcmp(user->USER_ID, username) == 0){

			if (strcmp(user->USER_PASSWORD, password) == 0){
				*matched_user = user;
				ESP_LOGI("AUTHENTICATE_USER", "Authentication successful: %s",user->USER_ID);
				return ESP_OK;
			}

			ESP_LOGW("AUTHENTICATE_USER", "Invalid password for USER_ID=%s", username);
			return ESP_ERR_INVALID_STATE;
		}
	}//LOOP

	ESP_LOGW("AUTHENTICATE_USER", "USER_ID not found: %s", username);
	return ESP_ERR_NOT_FOUND;
}

esp_err_t AUTHENTICATE_REQUEST(httpd_req_t *req, AUTH_CONTEXT_t *auth){

    if (!req || !auth) {
		return ESP_ERR_INVALID_ARG;
	}

	memset(auth, 0, sizeof(AUTH_CONTEXT_t));

	size_t header_len = httpd_req_get_hdr_value_len(req, "Authorization");
	if (header_len == 0) {
		return ESP_ERR_NOT_FOUND;
	}

	char *header = calloc(1, header_len + 1);
	if (!header) {
		return ESP_ERR_NO_MEM;
	}

	esp_err_t err = httpd_req_get_hdr_value_str(req, "Authorization", header,header_len + 1);
	if (err != ESP_OK) {
			if(header){free(header); header = NULL;}
		return err;
	}

	char username[USER_ID_MAX_LEN + 1] = {0};
	char password[USER_PASSWORD_MAX_LEN + 1] = {0};

	err = PARSE_BASIC_AUTH(header, username, sizeof(username), password,sizeof(password)); // HTTP SERVER FILE
	if(header){free(header); header = NULL;}
	if (err != ESP_OK){
		return ESP_ERR_INVALID_ARG;
	}

	user_record_t *matched_user = NULL;
	err = AUTHENTICATE_USER(username, password, &matched_user);
	if (err != ESP_OK || matched_user == NULL){
		return ESP_ERR_INVALID_STATE;
	}

	auth->authenticated = true;
	auth->role = matched_user->USER_ROLE;
	snprintf(auth->USER_ID, sizeof(auth->USER_ID), "%s", matched_user->USER_ID);
	snprintf(auth->USER_NAME, sizeof(auth->USER_NAME), "%s",matched_user->USER_NAME);

	return ESP_OK;
}


esp_err_t AUTHORIZE_REQUEST(httpd_req_t *req, USER_ROLE_t required_role,AUTH_CONTEXT_t *auth){
	
    if (!req || !auth){
		return ESP_ERR_INVALID_ARG;
	}

	esp_err_t err = AUTHENTICATE_REQUEST(req, auth);
	if (err != ESP_OK){

		httpd_resp_set_status(req, "401 Unauthorized");
		httpd_resp_set_hdr(req, "WWW-Authenticate","Basic realm=\"Secure Area\"");
		httpd_resp_set_type(req, "application/json");
		httpd_resp_send(req,"{\"authenticated\":false,""\"message\":\"Unauthorized\"}",HTTPD_RESP_USE_STRLEN);
		return ESP_ERR_INVALID_STATE;
	}

	if (!AUTH_ROLE_ALLOWED(auth->role, required_role)){

		ESP_LOGW("AUTH", "ACCESS DENIED USER=%s ROLE=%d REQUIRED=%d",auth->USER_ID, auth->role, required_role);

		httpd_resp_set_status(req, "403 Forbidden");
		httpd_resp_set_type(req, "application/json");
		httpd_resp_send(req,"{\"authenticated\":true,""\"message\":\"Access denied\"}",HTTPD_RESP_USE_STRLEN);

		return ESP_ERR_INVALID_STATE;
	}

	return ESP_OK;

}

esp_err_t USER_LOGIN_handler(httpd_req_t *req){

 if (AUTHENTICATE_REQUEST(req,&auth) == ESP_OK){

     ESP_LOGI("USER_API","Authorized USER=%s ROLE=%d",auth.USER_ID,auth.role);
   
                    
    httpd_resp_set_status(req, HTTPD_200);
    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Connection", "keep-alive");
   char TEMP_CHAR_150_STR[150] = {0};
    snprintf(TEMP_CHAR_150_STR,sizeof(TEMP_CHAR_150_STR),"{\"authenticated\": true,\"ROLE\": \"%s\",\"USER_ID\": \"%s\",\"USER_NAME\": \"%s\"}",USER_ROLE_TO_STRING(auth.role),auth.USER_ID,auth.USER_NAME);
    ESP_LOGI("USER_LOGIN_handler","TEMP_CHAR_150_STR = %s",TEMP_CHAR_150_STR);
   
    httpd_resp_send(req,TEMP_CHAR_150_STR,HTTPD_RESP_USE_STRLEN);
	
    }else{

       	httpd_resp_set_status(req, "401 Unauthorized");
		httpd_resp_set_hdr(req, "WWW-Authenticate","Basic realm=\"Secure Area\"");
		httpd_resp_set_type(req, "application/json");
		httpd_resp_send(req,"{\"authenticated\":false,""\"message\":\"Unauthorized\"}",HTTPD_RESP_USE_STRLEN);
	

      }

     return ESP_OK;

}


void PRINT_ALL_USER_CONFIG()
{

    for (uint8_t i = 0;i < MAX_USERS; i++){
    
    if (USER_CONFIG_DATA.USERS[i].USER_ID[0] == '\0'){
        continue;
    }

        ESP_LOGI("PRINT_ALL_USER_CONFIG", "USER_ID :  %s", USER_CONFIG_DATA.USERS[i].USER_ID);
        ESP_LOGI("PRINT_ALL_USER_CONFIG", "USER_NAME :  %s", USER_CONFIG_DATA.USERS[i].USER_NAME);
       // ESP_LOGI("PRINT_ALL_USER_CONFIG", "USER_DATE_TIME :  %s", USER_CONFIG_DATA.USERS[i].USER_DATE_TIME);
        ESP_LOGI("PRINT_ALL_USER_CONFIG", "USER_DESIGNATION :  %s", USER_CONFIG_DATA.USERS[i].USER_DESIGNATION);
        // ESP_LOGI("PRINT_ALL_USER_CONFIG", "USER_PASSWORD :  %s", USER_CONFIG_DATA.USERS[i].USER_PASSWORD);

        ESP_LOGI("PRINT_ALL_USER_CONFIG", "==============================================================================================================");
    }
}

//CHANGE-MOHIT-2026-10-06-12-07

esp_err_t USER_INVENTORY_CONFIGURATION_NVS(const char *STATE, uint8_t USER_COUNT){

    esp_err_t err;
    if (STATE == NULL){
        ESP_LOGE(TAG, "STATE is NULL");
        return ESP_ERR_INVALID_ARG;
    }

    if (USER_COUNT >= MAX_USERS){
        ESP_LOGE(TAG, "Invalid USER_COUNT: %d", USER_COUNT);
        return ESP_ERR_INVALID_ARG;
    }

    /* =========================================================
     * SAVE / UPDATE ONE USER
     * ========================================================= */

   char key[16];
    
    if (strcmp(STATE, "USER_SAVE") == 0){

        snprintf(key, sizeof(key), "USER_%u", USER_COUNT);
        err = STORE_BLOB_TO_NVS("USER_NVS",key,&USER_CONFIG_DATA.USERS[USER_COUNT],sizeof(user_record_t));
        if (err == ESP_OK){
            ESP_LOGI(TAG,"[USER_INVENTORY_CONFIGURATION_NVS] : User index %d saved successfully",USER_COUNT);
            return ESP_OK;
        }

        ESP_LOGE(TAG,"[USER_INVENTORY_CONFIGURATION_NVS] : Failed to save User index %d, error = %s",USER_COUNT,esp_err_to_name(err));
        return err;
    
   
    }else if (strcmp(STATE, "USER_READ") == 0){

       
        snprintf(key, sizeof(key), "USER_%u", USER_COUNT);
        memset(&USER_CONFIG_DATA.USERS[USER_COUNT],0,sizeof(user_record_t));
        err = READ_BLOB_TO_NVS("USER_NVS",key,&USER_CONFIG_DATA.USERS[USER_COUNT],0);  //sizeof(user_record_t)
        if (err == ESP_OK){
            ESP_LOGI(TAG,"[USER_INVENTORY_CONFIGURATION_NVS] : User index %d read successfully",USER_COUNT);
            return ESP_OK;
        }

        ESP_LOGW(TAG,"[USER_INVENTORY_CONFIGURATION_NVS] : User index %d not found, error = %s",USER_COUNT,esp_err_to_name(err));
        return err;
    
    }else if (strcmp(STATE, "USER_DELETE") == 0){

        snprintf(key, sizeof(key), "USER_%u", USER_COUNT);
        err = ERASE_KEY_FROM_NVS("USER_NVS",key);
        if (err == ESP_OK){
            memset(&USER_CONFIG_DATA.USERS[USER_COUNT],0,sizeof(user_record_t));
            ESP_LOGI(TAG,"[USER_INVENTORY_CONFIGURATION_NVS] : User index %d deleted successfully",USER_COUNT);
            return ESP_OK;
        }

        ESP_LOGE(TAG,"[USER_INVENTORY_CONFIGURATION_NVS] : Failed to delete user index %d, error = %s",USER_COUNT,esp_err_to_name(err));

        return err;
    
    }else{
        ESP_LOGE(TAG,"USER_CONFIGURATION_NVS ERROR: %s",STATE);
        return ESP_ERR_INVALID_ARG;
    }
     return ESP_FAIL;
}


esp_err_t USER_CONFIGURATION_NVS(const char *STATE, uint8_t USER_COUNT){


    if (strcmp(STATE, "USER_SAVE") == 0){

		USER_META.TOTAL_USER_STORED =  USER_CONFIG_DATA.TOTAL_USER_STORED;
        USER_META.TOTAL_USER_CREATED = USER_CONFIG_DATA.TOTAL_USER_CREATED;
        err = STORE_BLOB_TO_NVS("USER_NVS", "USER_META", &USER_META, sizeof(USER_META));
        if (err == ESP_OK) {   
            ESP_LOGI(TAG, "Configuration saved. Total records in NVS: %d" , USER_CONFIG_DATA.TOTAL_USER_STORED);
            err = USER_INVENTORY_CONFIGURATION_NVS(STATE,USER_COUNT);
            return err;
        }

    }else if (strcmp(STATE, "USER_READ") == 0){

        memset(&USER_CONFIG_DATA, 0, sizeof(USER_CONFIG_STRUCT)); // Default zero state
        memset(&USER_META, 0, sizeof(USER_META));
        // size_t len = sizeof(USER_CONFIG_STRUCT);

        err = READ_BLOB_TO_NVS("USER_NVS", "USER_META", &USER_META, 0);
        if (err == ESP_OK){

             USER_CONFIG_DATA.TOTAL_USER_STORED =  USER_META.TOTAL_USER_STORED ;
             USER_CONFIG_DATA.TOTAL_USER_CREATED = USER_META.TOTAL_USER_CREATED ;

            if (USER_CONFIG_DATA.TOTAL_USER_STORED > MAX_USERS){
                ESP_LOGE("USER_CONFIGURATION_NVS", "Corrupted NVS data");
                memset(&USER_CONFIG_DATA, 0, sizeof(USER_CONFIG_DATA));
                return ESP_FAIL;
            }

            ESP_LOGI("USER_CONFIGURATION_NVS", " TOTAL NVS USER RECORDSNVS: %d", USER_CONFIG_DATA.TOTAL_USER_STORED);
            
            for (uint8_t i = 0; i < MAX_USERS; i++){
                err = USER_INVENTORY_CONFIGURATION_NVS(STATE,i);
               if (err == ESP_OK){
                ESP_LOGI("INIT_USER_MANAGER","USER_%d loaded successfully",i);
               }else if(err == ESP_ERR_NVS_NOT_FOUND){
                 ESP_LOGI("INIT_USER_MANAGER","USER_%d not found / empty",i);
                }else{
                 ESP_LOGE("INIT_USER_MANAGER","Failed to read USER_%d: %s",i,esp_err_to_name(err));
               }

            }//for  loop
            
            
            return ESP_OK;
      
        }else{
            USER_CONFIG_DATA.TOTAL_USER_STORED = 0;
            return ESP_FAIL; 
        }
    
    }else if (strcmp(STATE, "USER_DELETE") == 0){
                   
	    USER_META.TOTAL_USER_STORED =  USER_CONFIG_DATA.TOTAL_USER_STORED;
        USER_META.TOTAL_USER_CREATED = USER_CONFIG_DATA.TOTAL_USER_CREATED;
      err = STORE_BLOB_TO_NVS("USER_NVS","USER_META",&USER_META, sizeof(USER_META));
      if (err == ESP_OK){   

                err = USER_INVENTORY_CONFIGURATION_NVS(STATE,USER_COUNT);
               if (err == ESP_OK){
                ESP_LOGI("INIT_USER_MANAGER","USER_%d loaded successfully",USER_COUNT);
                 return ESP_OK;
               }else if(err == ESP_ERR_NVS_NOT_FOUND){
                 ESP_LOGI("INIT_USER_MANAGER","USER_%d not found / empty",USER_COUNT);
                }else{
                 ESP_LOGE("INIT_USER_MANAGER","Failed to read USER_%d: %s",USER_COUNT,esp_err_to_name(err));
               }
        }
            return err;
   }else{
        ESP_LOGE("USER_CONFIGURATION_NVS", "USER_CONFIGURATION_NVS ERROR %s", STATE);
        return ESP_FAIL;
    }

    return ESP_OK;
}

void CLEAR_ALL_USER_CONFIG_NVS(void){
    
    ESP_LOGW("CLEAR_ALL_USER_CONFIG_NVS", "Wiping all stored USERS from memory and NVS...");

    err = NVS_CLEAR_NAMESPACE("USER_NVS");
    if (err == ESP_OK)
    { // Reset counters and clear the array memory
        USER_CONFIG_DATA.TOTAL_USER_STORED = 0;
         USER_CONFIG_DATA.TOTAL_USER_CREATED =  0;  //DO MAKE IT ZEO OR NULL
        memset(USER_CONFIG_DATA.USERS, 0, sizeof(USER_CONFIG_DATA.USERS));
    }

    ESP_LOGI("CLEAR_ALL_USER_CONFIG_NVS", "All USERS successfully cleared.");
}

//CHANGE-MOHIT-2026-10-06-12-07

cJSON *CREATE_USERS_CONFIG_JSON( uint8_t START_INDEX,uint8_t USER_TO_READ,uint8_t MAX_COUNT){

    cJSON *root = cJSON_CreateObject();
    if (!root){
        ESP_LOGE("CREATE_USERS_CONFIG_JSON", "root OBJ CREATE ERROR");
        return NULL;
    }

    cJSON *config_obj = cJSON_CreateObject();
    if (!config_obj){
        ESP_LOGE("CREATE_USERS_CONFIG_JSON", "config_obj OBJ CREATE ERROR");
        cJSON_Delete(root);
        return NULL;
    }

   cJSON_AddNumberToObject(config_obj, "USER_TOTAL_COUNT", MAX_COUNT); // USER_CONFIG_DATA.TOTAL_USER_STORED
   cJSON_AddNumberToObject(config_obj, "USER_AVAILABLE_COUNT",USER_TO_READ); 

    // cJSON_AddNumberToObject(config_obj, "USER_AVAILABLE_COUNT", USER_CONFIG_DATA.TOTAL_USER_STORED);

    cJSON *USERS_obj = cJSON_CreateObject();
    if (!USERS_obj){
        ESP_LOGE("CREATE_USERS_CONFIG_JSON", "USERS_obj OBJ CREATE ERROR");
        cJSON_Delete(config_obj);
        cJSON_Delete(root);
        return NULL;
    }

    char key_name[16];
    uint8_t count = 0;
    //for (uint8_t i = 0; i < USER_CONFIG_DATA.TOTAL_USER_STORED; i++){
     if(USER_TO_READ == 0 || USER_TO_READ > MAX_USERS){
        USER_TO_READ = MAX_COUNT;
     }

    if(START_INDEX ==0){
        START_INDEX = 0 + MASTER_ADMIN_COUNT; // Skip the master admin user
    }
    for (uint8_t i = START_INDEX;i < MAX_USERS; i++){
    
    if (USER_CONFIG_DATA.USERS[i].USER_ID[0] == '\0'){
        continue;
    }
        cJSON *user = cJSON_CreateObject();
        if (!user){
            ESP_LOGE("CREATE_USERS_CONFIG_JSON", "user OBJ CREATE ERROR");
            cJSON_Delete(USERS_obj);
            cJSON_Delete(config_obj);
            cJSON_Delete(root);
            return NULL;
        }

        cJSON_AddStringToObject(user, "USER_ID", USER_CONFIG_DATA.USERS[i].USER_ID);
        cJSON_AddStringToObject(user, "USER_NAME", USER_CONFIG_DATA.USERS[i].USER_NAME);
        cJSON_AddStringToObject(user, "USER_DESIGNATION", USER_CONFIG_DATA.USERS[i].USER_DESIGNATION);
       // cJSON_AddStringToObject(user, "USER_PASSWORD", USER_CONFIG_DATA.USERS[i].USER_PASSWORD);
       strcpy(TEMP_CHAR_20_STR ,USER_ROLE_TO_STRING(USER_CONFIG_DATA.USERS[i].USER_ROLE));
        cJSON_AddStringToObject(user,"USER_ROLE",TEMP_CHAR_20_STR );

        snprintf(key_name, sizeof(key_name), "U_%d", count + 1);
        cJSON_AddItemToObject(USERS_obj, key_name, user);

        count++; /// count is diddrerent from i because we are skipping empty USER
       if(count >= START_INDEX + USER_TO_READ ){break;}
    }

    cJSON_AddItemToObject(config_obj, "USERS", USERS_obj);
    cJSON_AddItemToObject(root, "USER_CONFIGURATION", config_obj);

    return root;

}



bool IS_VALID_USER_ID_CHARACTER(char character){

    //  character == '@' ||
    //     character == '&'||
    //     character == '#'||
    //     character == '$'||

    if ((character >= 'A' && character <= 'Z') ||
        (character >= 'a' && character <= 'z') ||
        (character >= '0' && character <= '9') ||
        character == '_' || 
        character == '-')
    {
        return true;
    }
    return false;
}


//CHANGE-MOHIT-2026-10-06-12-07
int USER_ID_ALREADY_EXISTS(const char *user_id){


    if (user_id == NULL)
    {
        return -1;
    }

    for (uint8_t i = 0; i < MAX_USERS; i++)
    {
        // if (strcmp(USER_CONFIG_DATA.USERS[i].USER_ID, user_id) == 0)
        // {
        //     ESP_LOGW(TAG, "Duplicate USER_ID found: %s", user_id);
        //     return i;
        // }

        if (USER_CONFIG_DATA.USERS[i].USER_ID[0] == '\0'){
            continue;
        }

        if (strncmp(USER_CONFIG_DATA.USERS[i].USER_ID,user_id,USER_ID_MAX_LEN + 1) == 0){
            ESP_LOGW("USER_ID_ALREADY_EXISTS", "Duplicate USER_ID found: %s", user_id);
            return i;
        }

    }
    
    return -1;
}


int USER_FIND_FREE_INDEX(void)
{
    for (uint8_t i = 0 + MASTER_ADMIN_COUNT; i < MAX_USERS; i++)
    {
        if (USER_CONFIG_DATA.USERS[i].USER_ID[0] == '\0')
        {
            return i;
        }
    }

    return -1;
}


esp_err_t VALIDED_USERS_CONFIG_JSON(user_record_t *user){

    if (user == NULL){
        return ESP_ERR_INVALID_ARG;
    }

    /* USER ID */
    if (strlen(user->USER_ID) == 0){
        ESP_LOGE(TAG, "[VALIDED_USERS_CONFIG_JSON] : USER_ID EMPTY");
        return ESP_FAIL;
    }

    if (strlen(user->USER_ID) > USER_ID_MAX_LEN){
        ESP_LOGE(TAG, "[VALIDED_USERS_CONFIG_JSON] : USER_ID TOO LONG");
        return ESP_FAIL;
    }

    for (uint8_t i = 0;user->USER_ID[i] != '\0';i++){
        if (!IS_VALID_USER_ID_CHARACTER(user->USER_ID[i])){
            ESP_LOGE(TAG," [VALIDED_USERS_CONFIG_JSON] : INVALID USER_ID CHARACTER: %c",user->USER_ID[i]);
            return ESP_FAIL;
        }
    }


    /* USER NAME */
    if (strlen(user->USER_NAME) == 0){
        ESP_LOGE(TAG, "[VALIDED_USERS_CONFIG_JSON] : USER_NAME EMPTY");
        return ESP_FAIL;
    }

    if (strlen(user->USER_NAME) > USER_NAME_MAX_LEN){
        ESP_LOGE(TAG, "[VALIDED_USERS_CONFIG_JSON] : USER_NAME TOO LONG");
        return ESP_FAIL;
    }


    /* DESIGNATION */
    if (strlen(user->USER_DESIGNATION) == 0){
        ESP_LOGE(TAG, "[VALIDED_USERS_CONFIG_JSON] : USER_DESIGNATION EMPTY");
        //return ESP_FAIL;
    }

    if (strlen(user->USER_DESIGNATION) > USER_DESIGNATION_MAX_LEN){
        ESP_LOGE(TAG, "[VALIDED_USERS_CONFIG_JSON] : USER_DESIGNATION TOO LONG");
        return ESP_FAIL;
    }

     if (user->USER_ROLE < 0){
         ESP_LOGE(TAG, " [VALIDED_USERS_CONFIG_JSON] : USER_ROLE EMPTY ERROR");
        return ESP_FAIL;
     }

    /* PASSWORD */
    if (strlen(user->USER_PASSWORD) == 0){
        ESP_LOGE(TAG, " [VALIDED_USERS_CONFIG_JSON] : USER_PASSWORD EMPTY");
        return ESP_FAIL;
    }

    if (strlen(user->USER_PASSWORD) > USER_PASSWORD_MAX_LEN){
        ESP_LOGE(TAG, " [VALIDED_USERS_CONFIG_JSON] : USER_PASSWORD TOO LONG");
        return ESP_FAIL;
    }



    return ESP_OK;
}

//CHANGE-MOHIT-2026-10-06-12-07
esp_err_t USER_UPDATE_BY_ID(const user_record_t *user){

    if (user == NULL){
        return ESP_ERR_INVALID_ARG;
    }

  
    int index = USER_ID_ALREADY_EXISTS(user->USER_ID);
    if (index == 0|| index < 0 ||  index >= MAX_USERS ){
        ESP_LOGE(TAG,"USER_ID not found for update || index 0 master admin : [%d ]: %s",index,user->USER_ID);
        return ESP_ERR_NOT_FOUND;
    }

    // esp_err_t err = VALIDED_USERS_CONFIG_JSON((user_record_t *)user);
    // if (err != ESP_OK){
    //     ESP_LOGE(TAG, "Updated user validation failed");
    //     return ESP_ERR_INVALID_ARG;
    // }

    // memcpy(&USER_CONFIG_DATA.USERS[index],user,sizeof(user_record_t));
   
    err = USER_CONFIGURATION_NVS("USER_SAVE", index);
    if (err != ESP_OK){
        ESP_LOGE(TAG,"Failed to save updated USER configuration");
        return err;
    }

    ESP_LOGI(TAG,"USER updated successfully. ID=%s INDEX=%d",USER_CONFIG_DATA.USERS[index].USER_ID,index);
    return ESP_OK;
}



esp_err_t USER_DELETE_BY_ID(const user_record_t *user){
    
    if (user == NULL){
        ESP_LOGE("USER_DELETE_BY_ID","USER not ESP_ERR_INVALID_ARG found");
        return ESP_ERR_INVALID_ARG;
    }


    int delete_index = USER_ID_ALREADY_EXISTS(user->USER_ID);
    if (delete_index == 0 || delete_index < 0 || delete_index >= MAX_USERS  ){
        ESP_LOGE(TAG,"USER_ID not found delete or  || index 0 master admin for : [%d]:%s",delete_index,user->USER_ID);
        return ESP_ERR_NOT_FOUND;
    }

    ESP_LOGI(TAG,"Deleting USER_ID=%s INDEX=%d",user->USER_ID,delete_index);



    if (USER_CONFIG_DATA.TOTAL_USER_STORED > 0){
        USER_CONFIG_DATA.TOTAL_USER_STORED--;
    }

    esp_err_t err =USER_CONFIGURATION_NVS("USER_DELETE", delete_index);
    if (err != ESP_OK){
        ESP_LOGE("USER_DELETE_BY_ID","NVS save failed after  USER_ID=%s INDEX=%d",user->USER_ID,delete_index);
        return err;
    }

    memset(&USER_CONFIG_DATA.USERS[delete_index],0,sizeof(user_record_t));


    ESP_LOGI("USER_DELETE_BY_ID","Deleting USER_ID=%s INDEX=%d",user->USER_ID,delete_index);

    ESP_LOGI("USER_DELETE_BY_ID","TOTAL_USER_STORED=%d",USER_CONFIG_DATA.TOTAL_USER_STORED);
    return ESP_OK;
}




esp_err_t PARSE_USERS_CONFIG_JSON(const char *CONTENT, user_record_t *temp_user)
{

    if (CONTENT == NULL || temp_user == NULL)
    {
        return ESP_FAIL;
    }

    cJSON *root = cJSON_Parse(CONTENT);
    if (root == NULL){
        ESP_LOGE("PARSE_USERS_CONFIG_JSON", "Error parsing JSON");
        return ESP_FAIL;
    }

    cJSON *JSON = cJSON_GetObjectItem(root, "USER_CONFIGURATION");
    if (JSON == NULL || !cJSON_IsObject(JSON))
    {
        ESP_LOGE("PARSE_USERS_CONFIG_JSON", "USER_CONFIGURATION not found in JSON");
        if(root){cJSON_Delete(root); }
         return ESP_FAIL;
    }
    

    cJSON *temp = NULL;
    // uint8_t NEW_USER_ADD_COUNT = 0;
    
    // temp = cJSON_GetObjectItem(JSON, "NEW_USER_ADD_COUNT");
    // if (temp && cJSON_IsString(temp))
    // {
    //     NEW_USER_ADD_COUNT = atoi(temp->valuestring);
    // }
    // else if (temp && cJSON_IsNumber(temp))
    // {
    //     NEW_USER_ADD_COUNT = cJSON_GetNumberValue(temp);
    // }

    cJSON *USERS_OBJ = cJSON_GetObjectItem(JSON, "USERS");
    if (USERS_OBJ == NULL)
    {
        ESP_LOGE("PARSE_USERS_CONFIG_JSON", "USERS_OBJ not found in JSON");
        if (root){
            cJSON_Delete(root);
        }
        return ESP_FAIL;
    }

    char key_name[16];

    // for (uint8_t i = 0; i < NEW_USER_ADD_COUNT; i++){


    snprintf(key_name, sizeof(key_name), "U_%d", 1);

    cJSON *DATA_OBJ = cJSON_GetObjectItem(USERS_OBJ, key_name);
    if (DATA_OBJ == NULL){
        ESP_LOGE("PARSE_USERS_CONFIG_JSON", "DATA_OBJ not found in JSON");
         if(root){cJSON_Delete(root); }
         return ESP_FAIL;
    }



    temp = cJSON_GetObjectItem(DATA_OBJ, "USER_ID");
    if (temp && cJSON_IsString(temp) && temp->valuestring != NULL){
        snprintf(temp_user->USER_ID, sizeof(temp_user->USER_ID), "%s", temp->valuestring);
    }else{
        ESP_LOGE("PARSE_USERS_CONFIG_JSON", "USER_ID INVALID");
        if (root){cJSON_Delete(root);}
        return ESP_FAIL;
    }


    temp = cJSON_GetObjectItem(DATA_OBJ, "USER_NAME");
    if (temp && cJSON_IsString(temp) && temp->valuestring != NULL){
        snprintf(temp_user->USER_NAME, sizeof(temp_user->USER_NAME), "%s", temp->valuestring);
    }else{  
        ESP_LOGE("PARSE_USERS_CONFIG_JSON", "USER_NAME INVALID");
     //   if (root){cJSON_Delete(root);}
        //return ESP_FAIL;
    }



    temp = cJSON_GetObjectItem(DATA_OBJ, "USER_PASSWORD");
    
    if (temp && cJSON_IsString(temp) && temp->valuestring != NULL){
        snprintf(temp_user->USER_PASSWORD, sizeof(temp_user->USER_PASSWORD), "%s", temp->valuestring);
    }else{
      
        ESP_LOGE("PARSE_USERS_CONFIG_JSON", "USER_PASSWORD INVALID");
       // if (root){cJSON_Delete(root);}
        //return ESP_FAIL;
    }


    temp = cJSON_GetObjectItem(DATA_OBJ, "USER_DESIGNATION");
    
    if (temp && cJSON_IsString(temp) && temp->valuestring != NULL){
        snprintf(temp_user->USER_DESIGNATION, sizeof(temp_user->USER_DESIGNATION), "%s", temp->valuestring);
    }else{
        ESP_LOGE("PARSE_USERS_CONFIG_JSON", "USER_DESIGNATION INVALID");
     //  if (root){cJSON_Delete(root);}
      // return ESP_FAIL;
     }

    temp = cJSON_GetObjectItem(DATA_OBJ, "USER_ROLE");
    if (temp && cJSON_IsString(temp) && temp->valuestring != NULL){
         //snprintf(temp_user->USER_ROLE, sizeof(temp_user->USER_ROLE), "%s", temp->valuestring);
         temp_user->USER_ROLE = PARSE_USER_ROLE(temp->valuestring);
    }else{
        ESP_LOGE("PARSE_USERS_CONFIG_JSON", "USER_ROLE INVALID");
       //  if (root){cJSON_Delete(root);}
       //  return ESP_FAIL;
    }

  

       //snprintf(temp_user->USER_DATE_TIME,sizeof(temp_user->USER_DATE_TIME),"%s",DATE_TIME_STR);

    //}//LOOP

     if (root){cJSON_Delete(root);}

    return ESP_OK;
}




//CHANGE-MOHIT-2026-10-06-12-07

esp_err_t PARSE_UPDATE_USERS_CONFIG_JSON(const char *CONTENT, user_record_t *temp_user)
{

    if (CONTENT == NULL || temp_user == NULL){
        return ESP_FAIL;
    }

    cJSON *root = cJSON_Parse(CONTENT);
    if (root == NULL)
    {
        ESP_LOGE("PARSE_UPDATE_USERS_CONFIG_JSON", "Error parsing JSON");
        return ESP_FAIL;
    }

    cJSON *JSON = cJSON_GetObjectItem(root, "USER_CONFIGURATION");
    if (JSON == NULL || !cJSON_IsObject(JSON))
    {
        ESP_LOGE("PARSE_UPDATE_USERS_CONFIG_JSON", "USER_CONFIGURATION not found in JSON");
        if(root){cJSON_Delete(root); }
         return ESP_FAIL;
    }
    

    cJSON *temp = NULL;
    // uint8_t NEW_USER_ADD_COUNT = 0;
    
    // temp = cJSON_GetObjectItem(JSON, "NEW_USER_ADD_COUNT");
    // if (temp && cJSON_IsString(temp))
    // {
    //     NEW_USER_ADD_COUNT = atoi(temp->valuestring);
    // }
    // else if (temp && cJSON_IsNumber(temp))
    // {
    //     NEW_USER_ADD_COUNT = cJSON_GetNumberValue(temp);
    // }

    cJSON *USERS_OBJ = cJSON_GetObjectItem(JSON, "USERS");
    if (USERS_OBJ == NULL)
    {
        ESP_LOGE("PARSE_UPDATE_USERS_CONFIG_JSON", "USERS_OBJ not found in JSON");
        if (root){
            cJSON_Delete(root);
        }
        return ESP_FAIL;
    }

    char key_name[16];

    // for (uint8_t i = 0; i < NEW_USER_ADD_COUNT; i++){

    snprintf(key_name, sizeof(key_name), "U_%d", 1);

    cJSON *DATA_OBJ = cJSON_GetObjectItem(USERS_OBJ, key_name);
    if (DATA_OBJ == NULL){
        ESP_LOGE("PARSE_UPDATE_USERS_CONFIG_JSON", "DATA_OBJ not found in JSON");
      if(root){cJSON_Delete(root); }
         return ESP_FAIL;
    }

//CHANGE-MOHIT-2026-10-06-12-07
    // memset(temp_user, 0, sizeof(user_record_t));

    temp = cJSON_GetObjectItem(DATA_OBJ, "USER_ID");
    if (temp && cJSON_IsString(temp) && temp->valuestring != NULL){
        snprintf(temp_user->USER_ID, sizeof(temp_user->USER_ID), "%s", temp->valuestring);
    }else{
        ESP_LOGE("PARSE_UPDATE_USERS_CONFIG_JSON", "USER_ID INVALID");
        if (root){cJSON_Delete(root);}
        return ESP_FAIL;
    }


    temp = cJSON_GetObjectItem(DATA_OBJ, "USER_NAME");
    if (temp && cJSON_IsString(temp) && temp->valuestring != NULL){
        snprintf(temp_user->USER_NAME, sizeof(temp_user->USER_NAME), "%s", temp->valuestring);
    }else{  
        ESP_LOGE("PARSE_UPDATE_USERS_CONFIG_JSON", "USER_NAME INVALID");
        // if (root){cJSON_Delete(root);}
        // return ESP_FAIL;
    }



    temp = cJSON_GetObjectItem(DATA_OBJ, "USER_PASSWORD");
    
    if (temp && cJSON_IsString(temp) && temp->valuestring != NULL){
        snprintf(temp_user->USER_PASSWORD, sizeof(temp_user->USER_PASSWORD), "%s", temp->valuestring);
    }else{
      
        ESP_LOGE("PARSE_UPDATE_USERS_CONFIG_JSON", "USER_PASSWORD INVALID");
        // if (root){cJSON_Delete(root);}
        // return ESP_FAIL;
    }


    temp = cJSON_GetObjectItem(DATA_OBJ, "USER_DESIGNATION");
    
    if (temp && cJSON_IsString(temp) && temp->valuestring != NULL){
        snprintf(temp_user->USER_DESIGNATION, sizeof(temp_user->USER_DESIGNATION), "%s", temp->valuestring);
    }else{
        ESP_LOGE("PARSE_UPDATE_USERS_CONFIG_JSON", "USER_DESIGNATION INVALID");
    //    if (root){cJSON_Delete(root);}
    //    return ESP_FAIL;
     }

    temp = cJSON_GetObjectItem(DATA_OBJ, "USER_ROLE");
    if (temp && cJSON_IsString(temp) && temp->valuestring != NULL){
         //snprintf(temp_user->USER_ROLE, sizeof(temp_user->USER_ROLE), "%s", temp->valuestring);
         temp_user->USER_ROLE = PARSE_USER_ROLE(temp->valuestring);
    }else{
        ESP_LOGE("PARSE_UPDATE_USERS_CONFIG_JSON", "USER_ROLE INVALID");
        //  if (root){cJSON_Delete(root);}
        //  return ESP_FAIL;
    }

  
     if (root){cJSON_Delete(root);}

    return ESP_OK;
}



//CHANGE-MOHIT-2026-10-06-12-07
esp_err_t USER_CONFIGURATION_HANDLER(httpd_req_t *req)
{

    httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");
    httpd_resp_set_hdr(req, "Access-Control-Allow-Methods", "*");
    httpd_resp_set_hdr(req, "Access-Control-Allow-Headers", "*");

    REQUEST_HEADER(req);

    
    AUTH_CONTEXT_t auth_ctx;
    USER_PERMISSION_t permission=req->method==HTTP_GET?PERM_VIEW_USERS:
        req->method==HTTP_POST?PERM_CREATE_USER:req->method==HTTP_PUT?PERM_UPDATE_USER:PERM_DELETE_USER;
    if(JWT_AUTHORIZE_PERMISSION(req,permission,&auth_ctx)!=ESP_OK) return ESP_OK;
if (req->method == HTTP_GET){



       char PAGE_NO_STR[5] ={0};
        int  PAGE_NO = 1;
        #define LOGS_PER_PAGE 5
      int MAX_COUNT = 0;

       size_t buf_len = httpd_req_get_url_query_len(req) + 1;
       if (buf_len >= 3){
       // httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "MISSING QUERY PARAMETERS");
        //return ESP_FAIL;
    

      char *buf = malloc(buf_len);
      if (!buf){
        ESP_LOGE("USER_CONFIGURATION_HANDLER", "Memory allocation failed for query string.");
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "SERVER MEMORY ISSUE");
        return ESP_FAIL; 
    }


    if (httpd_req_get_url_query_str(req, buf, buf_len) != ESP_OK){
        ESP_LOGE("USER_CONFIGURATION_HANDLER", "Failed to extract query string.");
        free(buf);
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "QUERY STRING PARSE ERROR");
        return ESP_FAIL;
    }

    ESP_LOGI("USER_CONFIGURATION_HANDLER","Query String: %s", buf);
    
     if(httpd_query_key_value(buf, "page", PAGE_NO_STR, sizeof(PAGE_NO_STR)) != ESP_OK){
       ESP_LOGE("USER_CONFIGURATION_HANDLER", "MISSING PAGE_NO  ");   
       //  if(buf !=NULL){free(buf);buf = NULL;}
         //httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "MISSING LOG RANGE OR PAGE NO QUERY");
         //return ESP_FAIL;
         PAGE_NO = 1;
        } else {
             PAGE_NO = atoi(PAGE_NO_STR);
            
        }
  

     if(buf !=NULL){free(buf);buf = NULL;}

    }

         if (PAGE_NO < 1) {
        httpd_resp_send_err(req,HTTPD_400_BAD_REQUEST,"INVALID PAGE NUMBER");
         return ESP_FAIL;
       }
  
    for (int i = 0 + MASTER_ADMIN_COUNT ; i < MAX_USERS; i++) {

        if (USER_CONFIG_DATA.USERS[i].USER_ID[0] != '\0') {
            MAX_COUNT++;
        }
    }

    if (MAX_COUNT == 0) {

        // 1. Set the HTTP error status (e.g., 404 Not Found, 400 Bad Request, or 500 Internal Server Error)
        httpd_resp_set_status(req, "404 Not Found");

        // 2. Set the content type to JSON (optional, but recommended for APIs)
        httpd_resp_set_type(req, "application/json");

        // 3. Send the response body
         httpd_resp_send(req,"{\"error\":\"NO USERS AVAILABLE\"}",HTTPD_RESP_USE_STRLEN);
    //    httpd_resp_send_err(req,HTTPD_404_NOT_FOUND,"NO USERS AVAILABLE");
        return ESP_FAIL;
    }
  
     int START_INDEX = (PAGE_NO - 1) * LOGS_PER_PAGE;
    if ( START_INDEX >= MAX_COUNT){
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "PAGE NUMBER OUT OF RANGE");
        return ESP_FAIL;
    }
    
    int RECORDS_TO_READ = MAX_COUNT - START_INDEX;
    if (RECORDS_TO_READ > LOGS_PER_PAGE){
        RECORDS_TO_READ = LOGS_PER_PAGE;
    }
     
            ESP_LOGI("USER_CONFIGURATION_HANDLER","PAGE=%d START=%d READ=%d TOTAL=%d",PAGE_NO,START_INDEX,RECORDS_TO_READ,MAX_COUNT);

            cJSON * root = CREATE_USERS_CONFIG_JSON(START_INDEX,RECORDS_TO_READ,MAX_COUNT);
            if (root){
             char *TEMP_DATA =NULL;
             TEMP_DATA = cJSON_PrintUnformatted(root);
              if(root){cJSON_Delete(root); }

             if(TEMP_DATA){
			  ESP_LOGI("USER_CONFIGURATION_HANDLER" ,"USER_CONFIGURATION JSON = %s",TEMP_DATA);
             httpd_resp_set_type(req, "application/json");
             httpd_resp_send(req, TEMP_DATA, strlen(TEMP_DATA));
             if(TEMP_DATA){free(TEMP_DATA); TEMP_DATA = NULL; }
             
             }else{ 
                ESP_LOGE("USER_CONFIGURATION_HANDLER" ,"TEMP_DATA ERROR");
				 httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "SEVER FAILED");
                  return ESP_FAIL;
			      } 
         
            }else{ 
                  ESP_LOGE("USER_CONFIGURATION_HANDLER" ,"ROOT JSON ERROR");
				 httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "SEVER FAILED");
                  return ESP_FAIL;
			   }      

    }
    
    else if (req->method == HTTP_POST){

        if(user_authentication_enabled_flag == true){
            if(auth_ctx.role != USER_ROLE_ADMIN && auth_ctx.role != USER_ROLE_MASTER_ADMIN){
            ESP_LOGW("USER_CONFIGURATION_HANDLER", "Unauthorized access attempt by user 403 user=%s role=%d required=%d uri=%s",auth_ctx.USER_ID, auth_ctx.role, auth_ctx.role, req->uri);
            send_forbidden(req, true);
            return ESP_ERR_INVALID_STATE;
            } 
         }

        if (USER_CONFIG_DATA.TOTAL_USER_STORED >= MAX_USERS)
        {
            ESP_LOGE("USER_CONFIGURATION_HANDLER", "MAX USER LIMIT REACHED");
            httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "MAX USER LIMIT REACHED");
            return ESP_ERR_NO_MEM;
        }

        if (FETCH_HTTP_POST_CONTENT(req, &HTTP_POST_CONTENT) == ESP_OK)
        {
            uint16_t HTTP_POST_CONTENT_LEN = strlen(HTTP_POST_CONTENT);

            if (HTTP_POST_CONTENT_LEN <= 0)
            {
                ESP_LOGE("USER_CONFIGURATION_HANDLER", "HTTP_POST_CONTENT_LEN INVALID");
                if (HTTP_POST_CONTENT)
                {
                    free(HTTP_POST_CONTENT);
                    HTTP_POST_CONTENT = NULL;
                }
                httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "POST CONTENT INVALID");
                return ESP_FAIL;
            }

            user_record_t TEMP_USER;

            err = PARSE_USERS_CONFIG_JSON(HTTP_POST_CONTENT, &TEMP_USER);
            if (err == ESP_OK)
            {
                     int user_index = USER_ID_ALREADY_EXISTS(TEMP_USER.USER_ID);
                     if (user_index >= 0){
                        ESP_LOGE(TAG, "DUPLICATE USER_ID AT INDEX  : %d", user_index);
                        if(HTTP_POST_CONTENT){free(HTTP_POST_CONTENT); HTTP_POST_CONTENT = NULL;}
                        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "USERS ALREADY EXITS");
                        return ESP_FAIL;
                      }

//CHANGE-MOHIT-2026-10-06-12-07

                err = VALIDED_USERS_CONFIG_JSON(&TEMP_USER);
                if (err == ESP_OK){
                    // uint8_t index = USER_CONFIG_DATA.TOTAL_USER_STORED;
                    int index = USER_FIND_FREE_INDEX();
                    if (index < 0){
                        ESP_LOGE(TAG, "No free user slot");
                        httpd_resp_send_err(req,HTTPD_400_BAD_REQUEST,"MAX USER LIMIT REACHED");
                        if(HTTP_POST_CONTENT){free(HTTP_POST_CONTENT); HTTP_POST_CONTENT = NULL;}
                        return ESP_ERR_NO_MEM;
                    }

                    memcpy(&USER_CONFIG_DATA.USERS[index], &TEMP_USER, sizeof(user_record_t));
                    USER_CONFIG_DATA.TOTAL_USER_STORED++;
                    USER_CONFIG_DATA.TOTAL_USER_CREATED++;

                    err = USER_CONFIGURATION_NVS("USER_SAVE",index);
                          if(err == ESP_OK){
                           httpd_resp_send(req,"USER CONFIGURED", HTTPD_RESP_USE_STRLEN);
			              PUMP_ACTIVITY_LOG("CONFIG_CHANGE",auth_ctx.USER_ID,"User created");
                          }else{
                            httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "USER STORAGE ERROR");
                        }
                    }else{
                        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "USERS VALIDATION ERROR");
                    }
           
                }else{

                httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "INVALID JSON");
                ESP_LOGI("USER_CONFIGURATION_HANDLER", "Failed to PARSE_USERS_CONFIG_JSON ");
                if(HTTP_POST_CONTENT){free(HTTP_POST_CONTENT); HTTP_POST_CONTENT = NULL;}
                return ESP_FAIL;
            }

            if (HTTP_POST_CONTENT){
                free(HTTP_POST_CONTENT);
                HTTP_POST_CONTENT = NULL;
            }
       
        }else{
            httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "POST DATA CONTENT ERROR");
        }
    
    
//CHANGE-MOHIT-2026-10-06-12-07
 }else if (req->method == HTTP_PUT || req->method == HTTP_PATCH){

        if(user_authentication_enabled_flag == true){
            if(auth_ctx.role != USER_ROLE_ADMIN && auth_ctx.role != USER_ROLE_MASTER_ADMIN){
            ESP_LOGW("USER_CONFIGURATION_HANDLER", "Unauthorized access attempt by user 403 user=%s role=%d required=%d uri=%s",auth_ctx.USER_ID, auth_ctx.role, auth_ctx.role, req->uri);
            send_forbidden(req, true);
            return ESP_ERR_INVALID_STATE;
            } 
         }



        if (FETCH_HTTP_POST_CONTENT(req, &HTTP_POST_CONTENT) == ESP_OK){
            uint16_t HTTP_POST_CONTENT_LEN = strlen(HTTP_POST_CONTENT);

            if (HTTP_POST_CONTENT_LEN <= 0){
                ESP_LOGE("USER_CONFIGURATION_HANDLER", "HTTP_POST_CONTENT_LEN INVALID");
                if (HTTP_POST_CONTENT){
                    free(HTTP_POST_CONTENT);
                    HTTP_POST_CONTENT = NULL;
                }
                httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "POST CONTENT INVALID");
                return ESP_FAIL;
            }

             //CHANGE-MOHIT
            // user_record_t TEMP_USER;
            user_record_t TEMP_USER = {0};
             err = PARSE_UPDATE_USERS_CONFIG_JSON(HTTP_POST_CONTENT, &TEMP_USER);

             if (err != ESP_OK) {
                 httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "INVALID JSON");
                 if(HTTP_POST_CONTENT){free(HTTP_POST_CONTENT); HTTP_POST_CONTENT = NULL;}
                 return ESP_FAIL;
             }

              int index = USER_ID_ALREADY_EXISTS(TEMP_USER.USER_ID);
                if (index < 0){
                        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "USER_ID  NOT EXITS");
                        if(HTTP_POST_CONTENT){free(HTTP_POST_CONTENT); HTTP_POST_CONTENT = NULL;}
                        return ESP_FAIL;
                      }

            err = PARSE_UPDATE_USERS_CONFIG_JSON(HTTP_POST_CONTENT, &USER_CONFIG_DATA.USERS[index]);
            if (err == ESP_OK){
                err = USER_UPDATE_BY_ID(&USER_CONFIG_DATA.USERS[index]);
                if (err == ESP_OK){
                    httpd_resp_send(req, "USER UPDATEED", HTTPD_RESP_USE_STRLEN);
                    PUMP_ACTIVITY_LOG("CONFIG_CHANGE",auth_ctx.USER_ID,"User updated");
                }else{
                    httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "USERS VALIDATION ERROR");
                }

            }else{

                httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "INVALID JSON");
                ESP_LOGI("USER_CONFIGURATION_HANDLER", "Failed to PARSE_USERS_CONFIG_JSON ");
                //CHANGE-MOHIT-2026-10-06-12-07
                if(HTTP_POST_CONTENT){free(HTTP_POST_CONTENT); HTTP_POST_CONTENT = NULL;}

                return ESP_FAIL;
            }

            if (HTTP_POST_CONTENT){
                free(HTTP_POST_CONTENT);
                HTTP_POST_CONTENT = NULL;
            }
      
      
        }else{
            httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "POST DATA CONTENT ERROR");
        }
   
    }else if (req->method == HTTP_DELETE){
    
        if(user_authentication_enabled_flag == true){
            if(auth_ctx.role != USER_ROLE_ADMIN && auth_ctx.role != USER_ROLE_MASTER_ADMIN){
            ESP_LOGW(TAG, "Unauthorized access attempt by user 403 user=%s role=%d required=%d uri=%s",auth_ctx.USER_ID, auth_ctx.role, auth_ctx.role, req->uri);
            send_forbidden(req, true);
            return ESP_ERR_INVALID_STATE;
            } 
         }


     if (FETCH_HTTP_POST_CONTENT(req, &HTTP_POST_CONTENT) == ESP_OK){
            uint16_t HTTP_POST_CONTENT_LEN = strlen(HTTP_POST_CONTENT);

            if (HTTP_POST_CONTENT_LEN <= 0){
                ESP_LOGE("USER_CONFIGURATION_HANDLER", "HTTP_POST_CONTENT_LEN INVALID");
                
                if (HTTP_POST_CONTENT){
                    free(HTTP_POST_CONTENT);
                    HTTP_POST_CONTENT = NULL;
                }
                httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "POST CONTENT INVALID");
                return ESP_FAIL;
            }

            user_record_t TEMP_USER;
            err = PARSE_USERS_CONFIG_JSON(HTTP_POST_CONTENT, &TEMP_USER);
            if (err == ESP_OK){
                err = USER_DELETE_BY_ID(&TEMP_USER);
                if (err == ESP_OK){
                    PUMP_ACTIVITY_LOG("CONFIG_CHANGE",auth_ctx.USER_ID,"User deleted");
                    httpd_resp_send(req, "USER DELETEED", HTTPD_RESP_USE_STRLEN);
                }else{
                    httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "USERS VALIDATION ERROR");
                }

            }else{

                httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "INVALID JSON");
                ESP_LOGI("USER_CONFIGURATION_HANDLER", "Failed DELETE to PARSE_USERS_CONFIG_JSON ");
//CHANGE-MOHIT-2026-10-06-12-07
          
                if(HTTP_POST_CONTENT){free(HTTP_POST_CONTENT); HTTP_POST_CONTENT = NULL;}

                return ESP_FAIL;
            }

            if (HTTP_POST_CONTENT){
                free(HTTP_POST_CONTENT);
                HTTP_POST_CONTENT = NULL;
            }
      
      
        }else{
            httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "POST DATA CONTENT ERROR");
        }
    
    }else{

        httpd_resp_send_err(req, HTTPD_405_METHOD_NOT_ALLOWED, "METHOD NOT ALLOWED");
        return ESP_FAIL;
    }

    return ESP_OK;
}




void INIT_USER_MANAGER_URI(void){

    static const httpd_uri_t cors_USER_CONFIGURATION = {
        .uri = "/USER_CONFIGURATION",
        .method = HTTP_OPTIONS,
        .handler = cors_handle,
        .user_ctx = NULL

    };
    httpd_register_uri_handler(server, &cors_USER_CONFIGURATION);

    static const httpd_uri_t GET_URI_USER_CONFIGURATION = {
        .uri = "/USER_CONFIGURATION",
        .method = HTTP_GET,
        .handler = USER_CONFIGURATION_HANDLER,
        .user_ctx = NULL};
    httpd_register_uri_handler(server, &GET_URI_USER_CONFIGURATION);

    static const httpd_uri_t POST_URI_USER_CONFIGURATION = {
        .uri = "/USER_CONFIGURATION",
        .method = HTTP_POST,
        .handler = USER_CONFIGURATION_HANDLER,
        .user_ctx = NULL

    };httpd_register_uri_handler(server, &POST_URI_USER_CONFIGURATION);

    static const httpd_uri_t PUT_URI_USER_CONFIGURATION = {
        .uri = "/USER_CONFIGURATION",
        .method = HTTP_PUT,
        .handler = USER_CONFIGURATION_HANDLER,
        .user_ctx = NULL

    };httpd_register_uri_handler(server, &PUT_URI_USER_CONFIGURATION);

    static const httpd_uri_t DELETE_URI_USER_CONFIGURATION = {
        .uri = "/USER_CONFIGURATION",
        .method = HTTP_DELETE,
        .handler = USER_CONFIGURATION_HANDLER,
        .user_ctx = NULL

    };httpd_register_uri_handler(server, &DELETE_URI_USER_CONFIGURATION);

       
//    static const httpd_uri_t cors_USER_LOGIN = {
//         .uri = "/LOGIN",
//         .method = HTTP_OPTIONS,
//         .handler = cors_handle,
//         .user_ctx = NULL

//     };
//     httpd_register_uri_handler(server, &cors_USER_LOGIN);

//     static const httpd_uri_t GET_URI_USER_LOGIN = {
//         .uri = "/LOGIN",
//         .method = HTTP_GET,
//         .handler = USER_LOGIN_handler,
//         .user_ctx = NULL};
//     httpd_register_uri_handler(server, &GET_URI_USER_LOGIN);
    INIT_USER_AUTH_URI();
}

void INIT_USER_MANAGER(void)
{
    JWT_INIT();
//CHANGE-MOHIT-2026-10-06-12-07

ESP_LOGI("INIT_USER_MANAGER","sizeof(user_record_t) = %u",sizeof(user_record_t));
ESP_LOGI("INIT_USER_MANAGER","sizeof(USER_CONFIG_STRUCT) = %u",sizeof(USER_CONFIG_STRUCT));
   
ESP_LOGI("INIT_USER_MANAGER", "INIT_USER_MANAGER.......");
 

  err = USER_CONFIGURATION_NVS("USER_READ",0);
        if (err == ESP_OK){
            ESP_LOGI("INIT_USER_MANAGER","USER_loaded successfully");
        }else if (err == ESP_ERR_NVS_NOT_FOUND){
            ESP_LOGI("INIT_USER_MANAGER","user not found / empty");
        }else{
            ESP_LOGE("INIT_USER_MANAGER","Failed to read USER: %s",esp_err_to_name(err));
        }


    ESP_LOGI("INIT_USER_MANAGER","TOTAL_USER_STORED = %d",USER_CONFIG_DATA.TOTAL_USER_STORED);

    ESP_LOGI("INIT_USER_MANAGER","TOTAL_USER_CREATED = %" PRIu32,USER_CONFIG_DATA.TOTAL_USER_CREATED);

//CHANGE-MOHIT
    if (!USER_CONFIG_DATA.USERS[0].USER_ID[0]) {
            strncpy(USER_CONFIG_DATA.USERS[0].USER_ID,BASIC_AUTH_USERID, sizeof(USER_CONFIG_DATA.USERS[0].USER_ID));
           strncpy(USER_CONFIG_DATA.USERS[0].USER_NAME,BASIC_AUTH_USERNAME, sizeof(USER_CONFIG_DATA.USERS[0].USER_NAME));
           USER_CONFIG_DATA.USERS[0].USER_ROLE = USER_ROLE_MASTER_ADMIN;
          strncpy(USER_CONFIG_DATA.USERS[0].USER_PASSWORD,BASIC_AUTH_PASSWORD, sizeof(USER_CONFIG_DATA.USERS[0].USER_PASSWORD));
           strncpy(USER_CONFIG_DATA.USERS[0].USER_DESIGNATION,"ADMIN", sizeof(USER_CONFIG_DATA.USERS[0].USER_DESIGNATION));
 
    }
        PRINT_ALL_USER_CONFIG();
}

    //                 USER MANAGER
    //                      |
    //       +--------------+--------------+
    //       |              |              |
    //     CREATE          UPDATE         DELETE
    //       |              |              |
    //       ↓              ↓              ↓
    //   Validate       Find USER_ID    Find USER_ID
    //       |              |              |
    //   Duplicate?       Validate       Shift array
    //       |              |              |
    //       ↓              ↓              ↓
    //  Append at       Replace at      Clear last
    //  count index     found index     index
    //       |              |              |
    //       +--------------+--------------+
    //                      |
    //                      ↓
    //                TOTAL_USER_STORED
    //                      |
    //                      ↓
    //                  NVS SAVE