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


#include <DATA_CONVERSION_HELPER.h>


uint32_t uint8_t_into_L0NG_int(uint8_t hex0, uint8_t hex1, uint8_t hex2, uint8_t hex3) {

uint32_t conversion;

   mem_val.val_char[3] = hex0;
   mem_val.val_char[2] = hex1;
   mem_val.val_char[1] = hex2;
   mem_val.val_char[0] = hex3;

   conversion = mem_val.val_long;

   return conversion;
}

uint16_t uint8_t_into_L0NG_int_2bytes(uint8_t hex0, uint8_t hex1) {

	uint16_t conversion;


   mem_val.val_char[1] = hex0;
   mem_val.val_char[0] = hex1;

   conversion = mem_val.val_long;

   return conversion;
}


char* hex_to_ascii(uint8_t *hex_data, int len ) {

  static char ascii_str[20];
    for (int i = 0; i < len; ++i) {
        ascii_str[i] =  hex_data[i];
    }
    ascii_str[len] = '\0';

     return ascii_str;
}

