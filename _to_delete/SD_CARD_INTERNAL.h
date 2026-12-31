/*
 * SD_CARD_INTERNAL.h
 *
 * Shared by SD_CARD.c (the card) and SD_CARD_HTTP.c (its web pages). Other files use SD_CARD.h.
 */
#ifndef MAIN_SD_CARD_INTERNAL_H_
#define MAIN_SD_CARD_INTERNAL_H_

#include <dirent.h>
#include <sys/param.h>
#include <sys/stat.h>
#include "cJSON.h"
#include "DCN_CONFIGURATION.h"
#include "SD_CARD.h"

#define FILES_PER_PAGE  20      // rows of one page of a folder

/* One row of a folder */
typedef struct{
	
    char  SLAVE_FOLDER_FILE_NAME[25];  
    char  SLAVE_FOLDER_FILE_TYPE[10];
    char  SLAVE_FOLDER_FILE_PATH[170];
    char  SLAVE_FOLDER_FILE_NEXT_TYPE[25];
    char  SLAVE_FOLDER_FILE_CREATE_DATE[25];
    char  SLAVE_FOLDER_FILE_MODIFICATION_DATE[25];
    char  SLAVE_FOLDER_FILE_COMPANY_MAKE[20];
    char  SLAVE_FOLDER_FILE_MAKE_MODEL[20];
    //char  SLAVE_FOLDER_FILE_COUNT[7];
    char  FILE_LOG_COUNT[7];
    char  FILE_SIZE_BYTES[10];
   
} SD_CARD_FOLDER_FILE_RECORD_STRUCT;

/* One record of a data logger file */
typedef struct{
	
	uint32_t SR_NO;
	char    DATE[16];
    char    TIME[16];
    char PARAMETER_1[22];
    char PARAMETER_2[22]; 
    char PARAMETER_3[22];
    char PARAMETER_4[22];
    char PARAMETER_5[51]; //  ref methof
    char PARAMETER_6[22];
    char PARAMETER_7[22];
    char PARAMETER_8[22];
    char PARAMETER_9[22]; // location 
    char PARAMETER_10[22];
    // char PARAMETER_11[22];
    // char PARAMETER_12[22];
    // char PARAMETER_13[22];
    // char PARAMETER_14[22];
    // char PARAMETER_15[22];
    // char PARAMETER_16[22];
   // char PARAMETER_17[22];
    
}STRCT_REPORT_PARAM;

/* The records of a page, with the details of the file */
typedef struct{
	
	uint16_t  TOTAL_LOG_COUNT;
    uint16_t  AVAILABLE_LOG_COUNT;
    uint16_t  CURRENT_LOG_COUNT;
    char      CREATED_DATE[35];
    
    uint16_t  LOG_COUNT;
    
    char      DCN_SR_NO[22];
    char      FOLDER_NAME[34];
    char      DCN_NAME[34];
    char      DCN_MAC[25];
    
    char      COMPANY_MAKE[26];
    char      MAKE_MODEL[26];
    uint8_t   DEVICE_ID;
    char      DEVICE_NAME[34];
    char      BATCH_ID[34];
    char    REPORT_TYPE[20];

    uint8_t REPORT_PAARAM_HEADER_COUNT;
    STRCT_REPORT_PARAM *REPORT_PARAM;
     
}REPORT_LOG_STRUCT;

/* Filled by SD_CARD_FOLDER_FILE_READ, freed by the caller. Use them only with the card locked. */
extern SD_CARD_FOLDER_FILE_RECORD_STRUCT *FOLDER_ALLOC;
extern int  SLAVE_FOLDER_FILE_COUNT;
extern char *REPORT_FOLDER_DATA_CONTENT;
extern REPORT_LOG_STRUCT REPORT_LOG;

int    SD_CARD_FOLDER_FILE_READ(const char *path, const char *FOLDER_TYPE, int START_INDEX, int RECORDS_TO_READ, const char *FILTER_TYPE);
bool   SD_CARD_FOLDER_FILE_READ_GENERATE_JSON(SD_CARD_FOLDER_FILE_RECORD_STRUCT *folders, int folder_count, const char *FOLDER_TYPE, int START_INDEX, int RECORDS_TO_READ, int FILE_COUNT, bool HAS_NEXT_PAGE_FLAG);
int    READ_DATA_FROM_FILE(const char *SD_FILE_PATH, const char *file_name, int START_INDEX, int REPORT_PARAMETER_COUNT, int READ_MAX_RECORD, REPORT_LOG_STRUCT *REPORT_LOG);
cJSON *READ_DATA_convert_to_json(int record_count, uint8_t REPORT_PARAMETER, REPORT_LOG_STRUCT *REPORT_LOG);

#endif /* MAIN_SD_CARD_INTERNAL_H_ */
