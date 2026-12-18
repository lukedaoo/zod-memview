#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "memview.h"
#include "server/tcp_server.h"

#define PORT_LIMIT      65535ul
#define CONFIG_AREA_CAP 16384u
#define CONFIG_TEXT_CAP 8192u
#define NUMBER_BASE     10

struct memview_server {
    tcp_server tcp;
};

static memview_server g_server;

static int read_number(const char *text, unsigned long min, unsigned long max, unsigned long *out) {
    char         *end;
    unsigned long number = strtoul(text, &end, NUMBER_BASE);

    if (*text == '\0' || *end != '\0' || number < min || number > max) {
        return 0;
    }
    *out = number;

    return 1;
}

static memview_result bad_config(const char *problem, const char *key) {
    fprintf(stderr, "memview: %s%s%s\n", problem, key != NULL ? " " : "", key != NULL ? key : "");

    return MEMVIEW_ERR_CONFIG;
}

static memview_result take_values(const zod_config *cfg, tcp_server_config *config) {
    tcp_server_config draft = *config;
    const char       *text;
    unsigned long     number;

    for (size_t index = 0; index < zod_dynamic_array_num(&cfg->keys); index++) {
        const char *key = cfg->keys.data[index];

        if (strcmp(key, "server.port") != 0 && strcmp(key, "server.max_clients") != 0) {
            return bad_config("unknown key", key);
        }
    }

    text = zod_config_find(cfg, "server.port");
    if (text != NULL && !read_number(text, 0, PORT_LIMIT, &number)) {
        return bad_config("port must be 0 to 65535", NULL);
    }
    if (text != NULL) {
        draft.port = (unsigned short)number;
    }

    text = zod_config_find(cfg, "server.max_clients");
    if (text != NULL && !read_number(text, 1, TCP_SERVER_MAX_CLIENTS, &number)) {
        return bad_config("max_clients must be 1 to the server limit", NULL);
    }
    if (text != NULL) {
        draft.max_clients = (unsigned int)number;
    }
    *config = draft;

    return MEMVIEW_OK;
}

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

static memview_result load_config(const char *path, tcp_server_config *config) {
    static char     text[CONFIG_TEXT_CAP];
    zod_mem_area   *area;
    zod_config      cfg;
    unsigned int    line = 0;
    size_t          len  = 0;
    memview_result  result;
    zod_file_result read_result;

    if (path == NULL) {
        return MEMVIEW_OK;
    }
    fprintf(stderr, "memview: loading %s\n", path);
    read_result = read_text(path, text, sizeof(text), &len);
    if (read_result == ZOD_FILE_ERR_OPEN) {
        fprintf(stderr, "memview: cannot open the file, using the defaults\n");

        return MEMVIEW_OK;
    }
    if (read_result != ZOD_FILE_OK) {
        return bad_config("cannot read the file", NULL);
    }

    area = zod_mem_area_create(CONFIG_AREA_CAP);
    if (area == NULL) {
        return bad_config("out of memory", NULL);
    }
    zod_config_init(&cfg, area);

    if (zod_config_add_text(&cfg, ZOD_CONFIG_FILE_ZCF, text, len, NULL, &line) !=
        ZOD_CONFIG_FILE_OK) {
        fprintf(stderr, "memview: syntax error at line %u\n", line);
        result = MEMVIEW_ERR_CONFIG;
    } else {
        result = take_values(&cfg, config);
    }
    zod_mem_area_destroy(area);

    return result;
}

memview_result memview_server_start(const char *config_path, const memview_server_hooks *hooks,
                                    memview_server **out_server) {
    tcp_server_config config = tcp_server_config_default();
    memview_result    loaded;

    *out_server = NULL;
    if (hooks == NULL || hooks->on_message == NULL) {
        return MEMVIEW_ERR_SERVER;
    }
    if (tcp_server_state_of(&g_server.tcp) != TCP_SERVER_STOPPED) {
        return MEMVIEW_ERR_SERVER;
    }
    loaded = load_config(config_path, &config);
    if (loaded != MEMVIEW_OK) {
        return loaded;
    }

    config.on_message = hooks->on_message;
    config.on_client  = hooks->on_client;
    config.ctx        = hooks->ctx;
    if (tcp_server_init(&g_server.tcp, &config) != TCP_SERVER_OK ||
        tcp_server_start(&g_server.tcp) != TCP_SERVER_OK) {
        return MEMVIEW_ERR_SERVER;
    }
    *out_server = &g_server;

    return MEMVIEW_OK;
}

memview_result memview_server_stop(memview_server *server) {
    if (server == NULL) {
        return MEMVIEW_ERR_SERVER;
    }

    return tcp_server_stop(&server->tcp) == TCP_SERVER_OK ? MEMVIEW_OK : MEMVIEW_ERR_SERVER;
}

unsigned short memview_server_port(const memview_server *server) {
    return tcp_server_port(&server->tcp);
}
