#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "memview.h"
#include "memview_config.h"
#include "../server/tcp_server.h"

#define PORT_LIMIT 65535ul

struct memview_server {
    tcp_server tcp;
};

static memview_server g_server;

// Reads into a draft, so a bad file leaves config alone.
static memview_result load_config(const char *path, tcp_server_config *config) {
    static const char *const known[] = { "server.port", "server.max_clients" };
    tcp_server_config        draft   = *config;
    zod_config               cfg;
    unsigned long            number;
    memview_result           result = MEMVIEW_ERR_CONFIG;

    if (memview_config_open(path, &cfg) == MEMVIEW_CONFIG_BAD ||
        memview_config_check_keys(&cfg, known, sizeof(known) / sizeof(known[0])) ==
            MEMVIEW_CONFIG_BAD) {
        memview_config_close(&cfg);

        return MEMVIEW_ERR_CONFIG;
    }

    memview_config_number port_state =
        memview_config_get_number(&cfg, "server.port", 0, PORT_LIMIT, &number);
    if (port_state == MEMVIEW_NUMBER_OK) {
        draft.port = (unsigned short)number;
    }
    memview_config_number clients_state = memview_config_get_number(
        &cfg, "server.max_clients", 1, TCP_SERVER_MAX_CLIENTS, &number);
    if (clients_state == MEMVIEW_NUMBER_OK) {
        draft.max_clients = (unsigned int)number;
    }

    if (port_state != MEMVIEW_NUMBER_BAD && clients_state != MEMVIEW_NUMBER_BAD) {
        *config = draft;
        result  = MEMVIEW_OK;
    }
    memview_config_close(&cfg);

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
