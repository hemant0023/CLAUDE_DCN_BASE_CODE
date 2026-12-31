/*
 * DATA_LOG.h
 *
 * Writes the values of a running batch on the SD card (BATCH.c), and sends the values of the log groups. The list GROUPS
 * is in DATA_LOG.c. Its one group ALL sends everything over MQTT, to the local server and to the cloud server, every
 * DEVICE_STORAGE_RATE seconds. Without a running batch nothing is written on the card.
 *
 * SD card:  /sdcard/<serial number>/D01_<slave>/<batch>.CSV, one row for each time of the batch.
 *           Columns: DATE_TIME, STATE of the slave, EVENT of the batch (START, PAUSE, CONTINUE, RESTART with its
 *           reason, COMPLETE, CANCEL, else empty), ALARM of the slave, then its values
 * MQTT:     BASE/{mac}/data, one message for each device. The same text goes to the HTTP server
 */
#ifndef MAIN_DATA_LOG_H_
#define MAIN_DATA_LOG_H_

#include <esp_err.h>

esp_err_t DATA_LOG_START(void); // after DEVICES_START

#endif /* MAIN_DATA_LOG_H_ */
