/*
 * MODBUS_TCP.h
 *
 * Modbus TCP: the same requests as on a serial line, over Ethernet or WiFi. MODBUS_CONFIGURATION.c uses it for every
 * slave with the port PORT_TCP. Only IP addresses, no names.
 */
#ifndef MAIN_MODBUS_TCP_H_
#define MAIN_MODBUS_TCP_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "MODBUS_CONFIGURATION.h"

#define MODBUS_TCP_PORT 502
#define MODBUS_TCP_WAIT_MS 2000 // for the connection and for the answer

/* DATA: slave, function and data without CRC, LENGTH bytes. Later the answer in the same form.
 * GOT: length of the answer. NULL: an answer came. Else the reason. */
const char *MODBUS_TCP_EXCHANGE(const MODBUS_SLAVE_t *S, uint8_t *DATA, uint16_t LENGTH, size_t SIZE, int *GOT);
/* "192.168.1.20" into S->IP. false: no address of a device. */
bool MODBUS_TCP_IP(const char *TEXT, uint32_t *IP);

#endif /* MAIN_MODBUS_TCP_H_ */
