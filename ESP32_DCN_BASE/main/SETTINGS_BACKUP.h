/*
 * SETTINGS_BACKUP.h
 *
 * Backup of all settings and roles as one file, and the factory reset. Only for a master admin.
 *   GET  /api/v1/device/backup          the file. No passwords, tokens, keys or users
 *   POST /api/v1/device/backup          the same file: its settings are used. Secrets in the device stay
 *   POST /api/v1/device/factory-reset   {} gives a CONFIRM_CODE for one minute, then
 *                                       {"CONFIRM_CODE":"...","USER_PASSWORD":"..."} deletes everything and restarts
 */
#ifndef MAIN_SETTINGS_BACKUP_H_
#define MAIN_SETTINGS_BACKUP_H_

void SETTINGS_BACKUP_HTTP_REGISTER(void);

#endif /* MAIN_SETTINGS_BACKUP_H_ */
