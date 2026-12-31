/*
 * ENERGY_METER.h
 *
 * What an energy meter needs beyond its template: used energy, days, months and the highest power.
 *   GET /api/v1/energy             all meters: today, yesterday, this month, last month, highest power, price
 *   GET /api/v1/energy?DEVICE=1    the same for one meter, with its last 31 days and 12 months
 *
 * The energy counter of the meter is never copied as a total. Only its steps are added, so a meter that starts again
 * at 0, rolls over or is replaced does not change what was counted before. After a restart of this device the step
 * since the last saved counter is added, so nothing is lost although the flash is written only once an hour.
 */
#ifndef MAIN_ENERGY_METER_H_
#define MAIN_ENERGY_METER_H_

#include <stdbool.h>
#include "cJSON.h"
#include "APP_DEVICE.h"

esp_err_t ENERGY_START(void); // before the first reading. Without it the meters are read, but nothing is counted
void ENERGY_HTTP_REGISTER(void);

/* For APP_DEVICE.c. Never while its lock is taken. */
void ENERGY_RESULT(const SCAN_JOB_t *J);   // new values of an energy meter
void ENERGY_METER_CHANGED(int NUMBER);     // another meter has this number now: go on from its counter
void ENERGY_DELETE(int NUMBER);

/* All in kWh. false: this slave has no energy counter, or it was never read. TOTAL only grows. */
bool ENERGY_NOW(int NUMBER, double *TOTAL, double *COUNTER);
cJSON *ENERGY_JSON(int NUMBER); // for the live values. NULL: not an energy meter

/* Writes at most one meter to the flash when its time has come. From DATA_LOG.c, each second. */
void ENERGY_SAVE_WORK(void);

#endif /* MAIN_ENERGY_METER_H_ */
