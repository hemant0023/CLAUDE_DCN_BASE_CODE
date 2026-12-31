/*
 * USERS_CONFIGURATION.h
 *
 * Users, roles and rights. A role is data: a name and, for each module, the rights VIEW, CONTROL and CONFIGURE.
 * One user can have extra rights. Role 0 is the master admin: it always has every right and cannot be changed.
 *
 *   /api/v1/users   GET list, POST new, PUT ?USER_ID=, DELETE ?USER_ID=
 *   /api/v1/roles   GET list, POST new, PUT ?ROLE=, DELETE ?ROLE=
 *
 * Users and roles are only changed in the task of the web server, one change after the other. All tasks may read,
 * a lock protects the copy.
 *
 * CHANGE 2026-12-28: roles as data, passwords as salted PBKDF2-SHA256, storage in one block.
 * REASON: PROMPT.md part 7. The passwords were stored as plain text and the roles were fixed in the code.
 * CHANGE 2026-12-30: one module for each web page, and users are also made by an Admin and an Operator, see MAY_GIVE.
 * REASON: Czarai: "IN ROLE AND ACCESS KEEP OPTION FOR ALL".
 */
#ifndef USER_MANAGER_H_
#define USER_MANAGER_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <esp_err.h>
#include "cJSON.h"

#define MAX_USERS 10
#define MAX_ROLES 8
#define ROLE_MASTER_ADMIN 0

#define USER_ID_MAX_LEN 15
#define USER_NAME_MAX_LEN 25
#define USER_DESIGNATION_MAX_LEN 25
#define USER_PASSWORD_MAX_LEN 32
#define ROLE_NAME_MAX_LEN 23

/* One for each web page. Saved by place: add new modules only at the end. */
typedef enum {
    MODULE_DEVICE,
    MODULE_LOGGING,
    MODULE_CLOCK,
    MODULE_WIFI,      // was NETWORK
    MODULE_RS232,     // was SERIAL
    MODULE_DASHBOARD, // state of the DCN itself. Was DISPLAY, without a page
    MODULE_MQTT,      // was SERVER
    MODULE_BRANDING,
    MODULE_USERS,
    MODULE_ROLES,
    MODULE_ACTIVITY_LOG,
    MODULE_DEBUG,
    MODULE_UPDATE,
    MODULE_ALARMS,
    MODULE_FILES,
    MODULE_DEVICES,   // Home: the values of the slaves, and commands to them
    MODULE_TEMPLATES, // models of devices
    MODULE_WATER,     // water controller
    MODULE_BACKUP,    // backup and restore. The factory reset is only for the master admin
    MODULE_BATCHES,
    MODULE_ENERGY,
    MODULE_PID,
    MODULE_REPORT,
    MODULE_CONFIGURATION, // DCN configuration: which slaves there are, and their settings
    MODULE_ETHERNET,
    MODULE_GSM,
    MODULE_LORA,
    MODULE_COMMUNICATION,
    MODULE_RS485,
    MODULE_HTTP,
    MODULE_CERTIFICATES,
    MODULE_CLOUD_SERVER,
    MODULE_REPORT_HEADER,
    MODULE_PORT_TEST,
    MODULE_COUNT
} DCN_MODULE_t;

#define MODULE_PLACES 48 // in the saved lists. More than now, so a new module keeps users and roles

#define RIGHT_VIEW 0x01
#define RIGHT_CONTROL 0x02
#define RIGHT_CONFIGURE 0x04
#define RIGHTS_ALL 0x07

/* Who sent the request, with the rights of this moment. */
typedef struct {
    char USER_ID[USER_ID_MAX_LEN + 1];
    char USER_NAME[USER_NAME_MAX_LEN + 1];
    char ROLE_NAME[ROLE_NAME_MAX_LEN + 1];
    uint8_t ROLE;
    uint8_t RIGHTS[MODULE_PLACES];
    uint32_t LOGIN_NUMBER;
} AUTH_CONTEXT_t;

/* Loads users and roles. Damaged data gives the standard roles or an empty user list, and the setup code is needed
 * again. After NVS, DEVICE_IDENTITY_INIT and SETTINGS_INIT. */
void INIT_USER_MANAGER(void);
void INIT_USER_MANAGER_URI(void);

bool USERS_ADMIN_EXISTS(void); // at least one user who can log in as master admin
const char *MODULE_NAME(uint8_t MODULE);
const char *RIGHT_NAME(uint8_t RIGHT);
bool USER_MAY(const AUTH_CONTEXT_t *U, uint8_t MODULE, uint8_t RIGHT);
cJSON *RIGHTS_JSON(const uint8_t RIGHTS[MODULE_PLACES]); // {"DEVICE":["VIEW"],...}. NULL: no memory

/* false: the user is gone, disabled, or has a new login number. */
bool USERS_CONTEXT(const char *USER_ID, uint32_t LOGIN_NUMBER, AUTH_CONTEXT_t *OUT);
/* The rights of a user for requests of the cloud server. false: the user is gone or disabled. */
bool USERS_REMOTE(const char *USER_ID, AUTH_CONTEXT_t *OUT);
/* Compares the password. Takes the same time when the user does not exist. false: no login. */
bool USERS_LOGIN(const char *USER_ID, const char *PASSWORD, AUTH_CONTEXT_t *OUT);

/* The roles for a backup, without the users. ROLES_RESTORE changes and adds roles. Roles that users have and that are
 * not in IN stay. NULL: done, otherwise the reason and nothing is changed. */
cJSON *ROLES_BACKUP(void);
const char *ROLES_RESTORE(const cJSON *IN);

/* The first master admin. ESP_ERR_INVALID_STATE: there is one already. IN: USER_ID, USER_NAME, USER_PASSWORD */
esp_err_t USERS_FIRST_ADMIN(const cJSON *IN, char *WHY, size_t SIZE);
/* A new password for the own login. Ends the other logins of this user. ESP_ERR_INVALID_ARG: WHY has the reason. */
esp_err_t USERS_OWN_PASSWORD(const char *USER_ID, const char *PASSWORD, char *WHY, size_t SIZE);

#endif /* USER_MANAGER_H_ */
