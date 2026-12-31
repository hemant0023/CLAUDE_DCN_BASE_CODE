/*
 * SETUP_MENU.h
 *
 * The choices of the step by step setup. They are JSON files in the flash of the web pages (SPIFFS), one for each type
 * of operation: SERVER/SETUP/ENERGY_METER.json, PID_CONTROLLER.json, SENSORS.json, MODBUS.json, CUSTOM_CONTROLLER.json,
 * WATER_CONTROLLER.json, SIREN_SYSTEM.json. A new sub category, company, make or option is a new line in its file, and a new file is a new type. The web page builds
 * its steps from them and has no choices of its own. The files come into the device with the web pages.
 *   GET   /api/v1/setup-menu         the types, without their steps
 *   GET   /api/v1/setup-menu/<ID>    one file
 *   POST  /api/v1/setup-menu, PUT and DELETE /api/v1/setup-menu/<ID>   own types, made on the page "Slave types". They
 *         have the same form, are saved in the flash with the templates, and need the right for templates
 *
 * {"ID":"MODBUS", "LABEL":"Modbus", "NOTE":"...", "GROUP":"...", "STEPS":[STEP, ...]}
 *         GROUP, if it is there, is the type under which the page shows this one: CUSTOM_CONTROLLER
 * STEP   {"ID":"COMPANY", "LABEL":"Company", "OPTIONS":[OPTION, ...]}
 * OPTION {"ID":"SDM630", "LABEL":"SDM630", "NOTE":"...", "TEMPLATE":"SDM630", "SET":{...}, "DEFAULT":{...},
 *         "STEPS":[STEP, ...]}   STEPS of an option come right after it is chosen
 * SET has values for the port or the device: PORT (LOGIC with the TEMPLATE of a logic program), PROTOCOL, BAUD_RATE, PARITY, DATA_BITS, STOP_BITS, SCAN_MS,
 * TIMEOUT_MS, WORD_ORDER. DEFAULT has POINTS like a template, to be
 * changed by the person. An option without TEMPLATE needs them.
 */
#ifndef MAIN_SETUP_MENU_H_
#define MAIN_SETUP_MENU_H_

#include <stdbool.h>

#include "cJSON.h"

#define OPERATION_LEN 23

void SETUP_MENU_HTTP_REGISTER(void);
/* For the setting OPERATION. NULL: this type can be chosen, else the reason. */
const char *SETUP_MENU_REFUSE(const cJSON *BODY);
/* CHANGE 2026-12-30: types that work at the same time. REASON: an energy meter and a PID controller in one system.
 * true: ENERGY_METER, PID_CONTROLLER, SENSORS, MODBUS and every new file without a GROUP. A custom controller and
 * the siren system are a system of their own, and work alone. */
bool SETUP_MENU_TOGETHER(const char *ID);
/* CHANGE 2026-12-31: slaves of all types above work beside the water controller too, while it is the present type.
 * REASON: asked for, the energy meter of the pumps and sensors belong to it. The siren system still works alone. */
bool SETUP_MENU_HOST(const char *ID);
/* true: an own slave type gives this template. TYPE gets the ID of the first one. */
bool SETUP_MENU_USES(const char *TEMPLATE, char *TYPE, size_t SIZE);
/* The name of the present type for people. */
void SETUP_MENU_LABEL(const char *ID, char *OUT, size_t SIZE);

#endif /* MAIN_SETUP_MENU_H_ */
