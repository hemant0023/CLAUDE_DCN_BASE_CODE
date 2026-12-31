/*
 * LORA_PAYLOAD.h
 *
 * The data format for LoRa. JSON is too long for LoRa, so the same values are sent as short binary
 * records. Nothing here depends on the module. All numbers are little-endian.
 *
 *   FRAME   VERSION 1 | NETWORK 2 | FROM 2 | TO 2 | COUNTER 4 | records, encrypted | TAG 8
 *           AES-128-CCM. Nonce = the 11 header bytes and two zero bytes. The header is checked too.
 *           COUNTER only goes up, also over a restart. A frame with an old counter is ignored.
 *   RECORD  TYPE 1 | LENGTH 1 | DATA LENGTH.   A receiver skips a TYPE it does not know.
 *
 *   type            data
 *   1 DEVICE        time (Unix) 4, seconds since start 4
 *   5 COMMAND       command ID 4, command (text)
 *   6 ANSWER        command ID 4, status 1 (1 RECEIVED, 2 PROCESSING, 3 SUCCESS, 4 FAILED, 5 TIMEOUT)
 * 5 comes from the gateway, all others go to it. 2 to 4 are free for the records of the devices.
 */
#ifndef MAIN_LORA_PAYLOAD_H_
#define MAIN_LORA_PAYLOAD_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define LORA_VERSION   1
#define LORA_HEADER    11
#define LORA_TAG       8
#define LORA_FRAME_MAX 255

/* CHANGE 2026-12-28: records of pump, nozzle, tank and price removed.
 * REASON: this base has no fuel parts. */
typedef enum { LORA_R_DEVICE = 1, LORA_R_COMMAND = 5, LORA_R_ANSWER } LORA_RECORD_t;

typedef struct { uint16_t NETWORK, FROM, TO; uint32_t COUNTER; } LORA_ADDRESS_t;

/* Records are collected here. LIMIT: the most bytes of records in one frame. */
typedef struct { uint8_t B[LORA_FRAME_MAX]; size_t N, LIMIT; } LORA_RECORDS_t;
void LORA_PUT(uint8_t *P, size_t *N, uint32_t V, int BYTES);
uint32_t LORA_GET(const uint8_t *P, int BYTES);
bool LORA_ADD(LORA_RECORDS_t *R, LORA_RECORD_t TYPE, const uint8_t *DATA, size_t N);       // false: does not fit
/* Next record from *AT. False at the end or when the data is cut off. */
bool LORA_NEXT(const uint8_t *B, size_t N, size_t *AT, uint8_t *TYPE, const uint8_t **DATA, uint8_t *LEN);

/* Both return the number of bytes, 0 = not possible or not genuine. */
size_t LORA_CLOSE(const uint8_t KEY[16], const LORA_ADDRESS_t *A, const LORA_RECORDS_t *R, uint8_t OUT[LORA_FRAME_MAX]);
size_t LORA_OPEN(const uint8_t KEY[16], const uint8_t *FRAME, size_t N, LORA_ADDRESS_t *A, uint8_t OUT[LORA_FRAME_MAX]);

/* Time on the air of N bytes in ms: preamble 8, explicit header, CRC on. CODING_RATE 5 to 8 means 4/5 to 4/8. */
uint32_t LORA_AIR_TIME(size_t N, int SPREADING_FACTOR, int BANDWIDTH_KHZ, int CODING_RATE);

#endif
