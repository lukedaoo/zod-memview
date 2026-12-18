// Reads a ZCF config file into a zod_config, with the checks every memview program needs.
// Uses corelib only. Problems print one line on stderr, starting with "memview:".
//
//   zod_config cfg;
//   memview_config_open("server.config.zcf", &cfg);     // NULL or a missing file: empty config
//   memview_config_get_number(&cfg, "server.port", 0, 65535, &port);
//   memview_config_close(&cfg);
#ifndef MEMVIEW_CONFIG_H
#define MEMVIEW_CONFIG_H

#include <stddef.h>

#include "zod.h"

typedef enum memview_config_result {
    MEMVIEW_CONFIG_OK,
    MEMVIEW_CONFIG_BAD,
} memview_config_result;

typedef enum memview_config_number {
    MEMVIEW_NUMBER_UNSET,  // the key is not in the file: keep the default
    MEMVIEW_NUMBER_OK,
    MEMVIEW_NUMBER_BAD,  // not a number, or out of range
} memview_config_number;

memview_config_result memview_config_open(const char *path, zod_config *cfg);
void                  memview_config_close(zod_config *cfg);

memview_config_result memview_config_check_keys(const zod_config *cfg, const char *const *known,
                                                size_t known_count);

memview_config_number memview_config_get_number(const zod_config *cfg, const char *key,
                                                unsigned long min, unsigned long max,
                                                unsigned long *out);

#endif
