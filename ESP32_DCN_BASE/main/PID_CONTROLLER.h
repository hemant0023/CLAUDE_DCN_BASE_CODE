/*
 * PID_CONTROLLER.h
 *
 * Profiles with ramps and hold times for PID controllers, see PID_CONTROLLER.c. The ready templates of this category
 * are declared in APP_DEVICE.h.
 */
#ifndef MAIN_PID_CONTROLLER_H_
#define MAIN_PID_CONTROLLER_H_

#include <esp_err.h>

#define PROFILE_MINUTES_MAX 60000 // one ramp or hold, about 41 days

esp_err_t PID_PROFILES_START(void); // after DEVICES_START. Without it the other parts work
void PID_DEVICES_CHANGED(void);     // a device or its template is new: starts what a PID controller needs
void PID_HTTP_REGISTER(void);

#endif /* MAIN_PID_CONTROLLER_H_ */
