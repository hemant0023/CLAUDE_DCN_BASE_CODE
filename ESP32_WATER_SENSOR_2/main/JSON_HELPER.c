/*
 * JSON_HELPER.c
 *
 *  Created on: 12-Aug-2026
 *      Author: Acer
 */
 #include <stdint.h>

#include "stdbool.h"
#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <string.h>
#include "unistd.h"
#include <math.h>
#include <inttypes.h>

#include "cJSON.h"

static bool JSON_GetBool(
    cJSON *obj,
    const char *name,
    bool default_value)
{
    cJSON *item = cJSON_GetObjectItem(obj, name);

    if (item == NULL)
        return default_value;

    if (cJSON_IsBool(item))
        return cJSON_IsTrue(item);

    if (cJSON_IsNumber(item))
        return item->valueint != 0;

    if (cJSON_IsString(item))
    {
        if (strcasecmp(item->valuestring, "true") == 0)
            return true;

        if (strcasecmp(item->valuestring, "false") == 0)
            return false;

        if (strcmp(item->valuestring, "1") == 0)
            return true;

        if (strcmp(item->valuestring, "0") == 0)
            return false;
    }

    return default_value;
}

static uint32_t JSON_GetUInt32(
    cJSON *obj,
    const char *name,
    uint32_t default_value)
{
    cJSON *item = cJSON_GetObjectItem(obj, name);

    if (item == NULL)
        return default_value;

    if (cJSON_IsNumber(item))
    {
        if (item->valuedouble < 0)
            return default_value;

        return (uint32_t)item->valuedouble;
    }

    if (cJSON_IsString(item))
    {
        char *endptr = NULL;

        unsigned long value =
            strtoul(item->valuestring, &endptr, 10);

        if (endptr != item->valuestring &&
            *endptr == '\0')
        {
            return (uint32_t)value;
        }
    }

    return default_value;
}

static bool JSON_GetString(
    cJSON *obj,
    const char *name,
    char *destination,
    size_t destination_size,
    const char *default_value)
{
    if (destination == NULL || destination_size == 0)
        return false;

    destination[0] = '\0';

    cJSON *item = cJSON_GetObjectItem(obj, name);

    if (item && cJSON_IsString(item))
    {
        snprintf(destination,
                 destination_size,
                 "%s",
                 item->valuestring);

        return true;
    }

    if (default_value)
    {
        snprintf(destination,
                 destination_size,
                 "%s",
                 default_value);
    }

    return false;
}

