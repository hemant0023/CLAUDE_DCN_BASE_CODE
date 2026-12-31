/*
 * PUMP_PRIVATE.h - shared by the PUMP_ files only
 */
#ifndef MAIN_PUMP_PRIVATE_H_
#define MAIN_PUMP_PRIVATE_H_

#include <esp_timer.h>
#include "PUMP_CONTROL.h"
#include "PUMP_LOGIC.h"

extern WATER_SET_t PUMP_SET; // the settings from the start of the device

static inline uint64_t PUMP_Now(void) {
    return esp_timer_get_time() / 1000;
}

/* PUMP_CONTROL.c: a new measurement. CM is NAN when only the level is known. */
void PUMP_LevelUpdate(int32_t LEVEL, float CM, uint64_t AT_MS, bool VALID);

/* PUMP_BOARD.c: the safety chain. Without all three pins the gate stays off and nothing is safe. */
esp_err_t PUMP_BOARD_InitSafe(void);
bool PUMP_BOARD_Connected(void);
bool PUMP_BOARD_SafetyOK(void);
void PUMP_BOARD_GateOff(void);
bool PUMP_BOARD_GateKick(void); // every round while a motor runs. false: not safe any more, the gate is off
void PUMP_BOARD_Inhibit(void);  // for ever, before a restart

/* PUMP_BOARD.c: inputs and relays. false: the TCA9555 did not answer, or a relay is not as it should be. */
bool PUMP_BOARD_ReadInputs(PUMP_STATUS_t *P);
bool PUMP_BOARD_VerifyMotors(const bool MOTOR[PUMP_MAX_MOTORS]);
bool PUMP_BOARD_WriteOutputs(PUMP_STATUS_t *P, const bool NEXT[PUMP_MAX_MOTORS], bool FIRST);
void PUMP_BOARD_AllOff(void); // as good as it goes, alarm on

/* PUMP_ULTRASONIC.c */
esp_err_t PUMP_ULTRASONIC_Start(void);

#endif /* MAIN_PUMP_PRIVATE_H_ */
