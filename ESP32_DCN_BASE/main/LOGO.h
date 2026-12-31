/*
 * LOGO.h
 *
 * The two logos of the web pages, address /api/v1/branding/logo and /branding/logo-dark, and the one of the reports,
 * /api/v1/report-settings/logo. Each picture has a fixed place in the flash partitions "logos" and "report_logo", so an
 * update of the web pages does not delete it. The reason for each refused picture is in the answer.
 */
#ifndef MAIN_LOGO_H_
#define MAIN_LOGO_H_

#include <esp_err.h>

struct cJSON;

void LOGO_START(void);
void LOGO_HTTP_REGISTER(void);
/* LOGO_SET, LOGO_DARK_SET, REPORT_LOGO_SET and a number for each picture that changes with it. The caller deletes it.
 */
struct cJSON *LOGO_STATE(void);
/* For the factory reset. */
esp_err_t LOGO_DELETE_ALL(void);

#endif /* MAIN_LOGO_H_ */
