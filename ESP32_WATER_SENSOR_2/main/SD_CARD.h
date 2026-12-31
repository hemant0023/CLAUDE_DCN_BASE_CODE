/*
 * SD_CARD.h
 *
 *  Created on: 20-Aug-2026
 *      Author: Acer
 */

#ifndef MAIN_SD_CARD_H_
#define MAIN_SD_CARD_H_

#include <stdint.h>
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
#include "GLOBAL_VARIABLE.h"

#include <HTTP_SERVER.h>
#define MOUNT_POINT "/sdcard"
#define SD_TAG  "SD_CARD_INIT"

 #define MAX_FILE_FOLDER_LEN  170
#define  MAX_SD_CARD_RETRY_COUNT   3  
#define  MAX_SD_WRITE_READ_RETRIES 2 
#define SD_CARD_FILE_RETRY_MS    200
#define SD_CARD_RETRY_DELAY_MS   500  // Delay between retries in milliseconds

#define RECORD_META_DATA_COUNT 6


// #define ESP32_S3_PINOUT_ENABLE

#ifdef ESP32_S3_PINOUT_ENABLE

    // ESP32-S3 Pinout Configuration V1 ATER METER PROJECT KIT 
    #define SD_PIN_NUM_MISO GPIO_NUM_13
    #define SD_PIN_NUM_MOSI GPIO_NUM_11
    #define SD_PIN_NUM_CLK  GPIO_NUM_12
    #define SD_PIN_NUM_CS   GPIO_NUM_10

      //ESP32-S3-CAM MOUDLE Pinout Configuration
    // #define SD_PIN_NUM_MISO GPIO_NUM_40
    // #define SD_PIN_NUM_MOSI GPIO_NUM_38
    // #define SD_PIN_NUM_CLK  GPIO_NUM_39
    // #define SD_PIN_NUM_CS   GPIO_NUM_41



#else

    #define PIN_NUM_MISO  GPIO_NUM_27
    #define PIN_NUM_MOSI  GPIO_NUM_13
    #define PIN_NUM_CLK   GPIO_NUM_14
    #define PIN_NUM_CS    GPIO_NUM_26

// #define PIN_NUM_MISO GPIO_NUM_19
// #define PIN_NUM_MOSI GPIO_NUM_23
// #define PIN_NUM_CLK  GPIO_NUM_18
// #define PIN_NUM_CS   GPIO_NUM_5

#endif



int  hex_to_dec(char hex);
void HANDLE_SD_CARD_ERROR(void);
bool file_exists(const char *path);
void  INIT_SD_CARD(void);
bool SD_CARD_Lock(void);
void SD_CARD_Unlock(void);
char* sanitize_filename(const char *filename);
void  trim_spaces(char *str);
void SANITIZE_COMMA(char *str);
void url_decode(char *str);
 char* get_file_extension(const char *path);
esp_err_t REPORT_LOG_DOWNLOAD_HANDLER(httpd_req_t *req);
esp_err_t REPORT_FILE_LOGS_GET_HANDLER(httpd_req_t *req);
esp_err_t REPORT_FILE_NAME_DATA_GET_HANDLER(httpd_req_t *req);
esp_err_t SD_FILE_DATA_SIZE(char FILE_FOLDER_PATH[160], long *size, int *RECORD_COUNT) ;
int       WRITE_DATA_TO_SBC_MQTT(const char SD_FILE_PATH[160] ,const char *data ,int TOTAL_RECORDS, int START_INDEX, int READ_MAX_RECORD,int AVAILABLE_RECORDS, bool DATA_SYNC);
esp_err_t WRITE_DATA_IN_FILE(const char SD_FILE_PATH[150], char CSV_DATA[514] , uint16_t CSV_DATA_len, uint16_t MAX_CSV_RECORDS);
esp_err_t LOG__FILE_FOLDER_SDCARD(uint8_t SLAVE_POS ,const char *DCN_MAIN_FOLDER,const  char *SLAVE_MAIN_FOLDER, const char *SUB_FOLDER_NAME, const char *FILE_NAME, const char *CREATE_DATE_TIME, const char *company_make, const char *make_model);
void      LOG_CSV_REPORT_DATA_IN_SDCARD(uint8_t SLAVE_POS, time_t REPORT_TIME,time_t CURRENT_TIME_REPORT , bool force_write);
esp_err_t delete_directory(const char *path);
esp_err_t rename_file(const char *old_path,const char *old_name, const char *new_name);
esp_err_t MQTT_REPORT_SYNC_REQUEST_HANDLER(const char*content, int len );
void SD_CARD_HTTPD_REGISTER_URI(httpd_handle_t server);


extern bool REPORT_TRANSMISSION_STATUS_FLAG;
extern bool SD_CARD_INITALIZE_SUCCESS_FLAG;
extern bool FILE_WRITING_READING_FLAG;
extern time_t CURRENT_TIME_REPORT;
#define REPORT_DATA_SYNC  0
extern char     CSV_DATA[514]; 
extern char     FILE_FOLDER_PATH[170];
extern uint16_t CSV_DATA_LEN ;
#endif /* MAIN_SD_CARD_H_ */
