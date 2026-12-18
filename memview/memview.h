#ifndef MEMVIEW_H
#define MEMVIEW_H

#include "../server/tcp_server.h"

typedef enum memview_result {
    MEMVIEW_OK,
    MEMVIEW_ERR_OPEN,     // the log cannot be opened
    MEMVIEW_ERR_WRITE,    // the output cannot be written
    MEMVIEW_ERR_DAMAGED,  // the log has bad bytes (the output says where)
    MEMVIEW_ERR_IO,       // reading the log failed
    MEMVIEW_ERR_CONFIG,   // server.config.zcf is broken (the message says where)
    MEMVIEW_ERR_SERVER,   // the server cannot start or stop
} memview_result;

memview_result memview_dump(const char *log_path, const char *out_path);

typedef struct memview_server_hooks {
    tcp_message_fn on_message;  // required
    tcp_client_fn  on_client;   // optional
    void          *ctx;         // passed to both. Borrowed
} memview_server_hooks;

typedef struct memview_server memview_server;

memview_result memview_server_start(const char *config_path, const memview_server_hooks *hooks,
                                    memview_server **out_server);
memview_result memview_server_stop(memview_server *server);
unsigned short memview_server_port(const memview_server *server);

#endif
