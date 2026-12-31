/*
 * BATCH.h
 *
 * Batches: a name, some slaves and one logging time for all of them. Only a running batch writes values on the SD card.
 * DATA_LOG.c saves all its slaves at the same moments, each slave in a file of its own in the folder of the slave:
 * /sdcard/<serial number>/D01_<slave>/<batch>.CSV
 *   GET   /api/v1/batches           list. ENERGY has for each energy meter [slave, counter at the start, counter now or at
 *                                   the end, used kWh, ENERGY.TOTAL at the start]. null: not read yet
 *   POST  /api/v1/batches           {"NAME":"Lot 12","SLAVES":[1,2],"EVERY_S":60,"START":true,"USER_PASSWORD":"..."}
 *                                   START_AT and END_AT, seconds since 1970: it starts and ends by itself. 0: by hand
 *   PUT   /api/v1/batches/<number>  SLAVES, EVERY_S and START_AT, only before the start and while it is paused.
 *                                   END_AT also while it runs. What is not sent stays
 *   POST  /api/v1/batches/action    {"BATCH":1,"ACTION":"PAUSE","USER_PASSWORD":"..."}
 *                                   START, PAUSE, CONTINUE, COMPLETE, CANCEL, DELETE (only the entry, the files stay)
 *
 * Every change needs the login password of the user who sends it. It is only compared, never saved or logged here.
 * The state is in NVS after each change. After a restart a running batch goes on in the same files, and a paused one
 * stays paused, until it is completed or cancelled. Such a batch is finished and cannot start again.
 *
 * CHANGE 2026-12-30: START_AT and END_AT. REASON: Czarai wants batches with a schedule.
 * Both are in NVS with the batch. A start that was missed without power comes late, as long as END_AT is not over. A
 * batch that never ran until its END_AT is cancelled. A running or paused batch is completed at END_AT, or at the next
 * start of the device. Nothing happens as long as the clock is not set.
 */
#ifndef MAIN_BATCH_H_
#define MAIN_BATCH_H_

#include <stdbool.h>
#include <stdint.h>
#include <esp_err.h>
#include "cJSON.h"

#define BATCH_NAME_LEN 23
#define BATCH_EVENT_LEN 31

typedef struct {
    char NAME[BATCH_NAME_LEN + 1];
    uint32_t SLAVES; // bit 0: device 1
    uint32_t EVERY_S;
    uint32_t RUN; // another number after each start and change
    char EVENT[BATCH_EVENT_LEN + 1]; // for the next row: START, PAUSE, RESTART ... Empty: a normal row
    bool ENDS;                       // the batch does not run any more, this event is its last row for now
} BATCH_COPY_t;

esp_err_t BATCH_START(void); // after DEVICES_START and before DATA_LOG_START. Without it the other parts work
void BATCH_HTTP_REGISTER(void);

/* For DATA_LOG.c. NUMBER from 1. false: this batch does not run and has no row left to write. */
bool BATCH_RUNNING(int NUMBER, BATCH_COPY_t *OUT);
void BATCH_SAVED(int NUMBER, uint32_t RUN, bool OK);
/* Starts and ends the batches whose time has come. Once a second, before BATCH_RUNNING. */
void BATCH_TIMES_WORK(void);
/* For PID_CONTROLLER.c: completes the batch if DEVICE is in it. false: busy, try again. */
bool BATCH_END(int NUMBER, int DEVICE);
int BATCHES_COUNT_NOW(void);     // running ones
uint32_t BATCH_CHANGES(void);    // another number after each change, so the home page knows when to read the list again
/* The slaves of all running batches, bit 0: device 1. */
uint32_t BATCH_SLAVES_NOW(void);
/* The batch fields of the live JSON of the first DCN program, for the slave NUMBER. */
void BATCH_OLD_FORM_ADD(cJSON *O, int NUMBER);

#endif /* MAIN_BATCH_H_ */
