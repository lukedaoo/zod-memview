#include "memview_config.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CONFIG_AREA_CAP 16384u
#define CONFIG_TEXT_CAP 8192u
#define NUMBER_BASE     10

static zod_file_result read_text(const char *path, char *text, size_t cap, size_t *out_len) {
    zod_file           file   = { .storage = { 0 } };
    unsigned long long size   = 0;
    zod_file_result    result = zod_file_open(&file, path, ZOD_FILE_READ);

    if (result != ZOD_FILE_OK) {
        return result;
    }
    result = zod_file_size(&file, &size);
    if (result == ZOD_FILE_OK && size >= cap) {
        result = ZOD_FILE_ERR_ARG;
    }
    if (result == ZOD_FILE_OK) {
        result = zod_file_read(&file, text, (size_t)size, out_len);
    }
    zod_file_close(&file);

    return result;
}

static memview_config_result parse_file(const char *path, zod_config *cfg) {
    static char     text[CONFIG_TEXT_CAP];
    size_t          len  = 0;
    unsigned int    line = 0;
    zod_file_result read_result;

    fprintf(stderr, "memview: loading %s\n", path);
    read_result = read_text(path, text, sizeof(text), &len);
    if (read_result == ZOD_FILE_ERR_OPEN) {
        fprintf(stderr, "memview: cannot open the file, using the defaults\n");

        return MEMVIEW_CONFIG_OK;
    }
    if (read_result != ZOD_FILE_OK) {
        fprintf(stderr, "memview: cannot read the file\n");

        return MEMVIEW_CONFIG_BAD;
    }
    if (zod_config_add_text(cfg, ZOD_CONFIG_FILE_ZCF, text, len, NULL, &line) !=
        ZOD_CONFIG_FILE_OK) {
        fprintf(stderr, "memview: syntax error at line %u\n", line);

        return MEMVIEW_CONFIG_BAD;
    }

    return MEMVIEW_CONFIG_OK;
}

memview_config_result memview_config_open(const char *path, zod_config *cfg) {
    memset(cfg, 0, sizeof(*cfg));
    cfg->area = zod_mem_area_create(CONFIG_AREA_CAP);
    if (cfg->area == NULL) {
        fprintf(stderr, "memview: out of memory\n");

        return MEMVIEW_CONFIG_BAD;
    }
    zod_config_init(cfg, cfg->area);

    return path == NULL ? MEMVIEW_CONFIG_OK : parse_file(path, cfg);
}

void memview_config_close(zod_config *cfg) {
    if (cfg->area != NULL) {
        zod_mem_area_destroy(cfg->area);
        cfg->area = NULL;
    }
}

memview_config_result memview_config_check_keys(const zod_config *cfg, const char *const *known,
                                                size_t known_count) {
    for (size_t key_at = 0; key_at < zod_dynamic_array_num(&cfg->keys); key_at++) {
        const char *key   = cfg->keys.data[key_at];
        int         found = 0;

        for (size_t known_at = 0; known_at < known_count; known_at++) {
            found = found || strcmp(key, known[known_at]) == 0;
        }
        if (!found) {
            fprintf(stderr, "memview: unknown key %s\n", key);

            return MEMVIEW_CONFIG_BAD;
        }
    }

    return MEMVIEW_CONFIG_OK;
}

memview_config_number memview_config_get_number(const zod_config *cfg, const char *key,
                                                unsigned long min, unsigned long max,
                                                unsigned long *out) {
    const char   *text = zod_config_find(cfg, key);
    char         *end;
    unsigned long number;

    if (text == NULL) {
        return MEMVIEW_NUMBER_UNSET;
    }
    number = strtoul(text, &end, NUMBER_BASE);
    if (*text == '\0' || *end != '\0' || number < min || number > max) {
        fprintf(stderr, "memview: %s must be %lu to %lu\n", key, min, max);

        return MEMVIEW_NUMBER_BAD;
    }
    *out = number;

    return MEMVIEW_NUMBER_OK;
}
