#include "tcp_server.h"

#include <stdio.h>
#include <string.h>

tcp_server_config tcp_server_config_default(void) {
    tcp_server_config config;

    memset(&config, 0, sizeof(config));
    config.port        = TCP_SERVER_DEFAULT_PORT;
    config.max_clients = TCP_SERVER_MAX_CLIENTS;

    return config;
}

tcp_server_state tcp_server_state_of(const tcp_server *server) {
    return (tcp_server_state)zod_atomic_u32_load_acquire(&server->state);
}

unsigned short tcp_server_port(const tcp_server *server) { return server->bound_port; }

unsigned int tcp_server_client_count(const tcp_server *server) {
    return zod_atomic_u32_load_acquire(&server->client_count);
}

static int stop_wanted(const tcp_server *server) {
    return zod_atomic_u32_load_acquire(&server->stop_requested) != 0;
}

static void fire(const tcp_server *server, unsigned int client, tcp_client_event event) {
    if (server->config.on_client != NULL) {
        server->config.on_client(server->config.ctx, client, event);
    }
}

static tcp_client_event event_for(zod_memlog_result result) {
    if (result == ZOD_MEMLOG_END) {
        return TCP_CLIENT_CLOSED;
    }
    if (result == ZOD_MEMLOG_ERR_FORMAT) {
        return TCP_CLIENT_DAMAGED;
    }

    return TCP_CLIENT_CUT;
}

// Reads until the stream ends, breaks or the server stops. Returns how it ended.
static tcp_client_event read_stream(tcp_client_slot *slot) {
    tcp_server     *server = slot->server;
    zod_memlog_type type;
    zod_memlog_msg  msg;

    while (!stop_wanted(server)) {
        zod_memlog_result result = zod_memlog_next(&slot->reader, &type, &msg);

        if (result == ZOD_MEMLOG_AGAIN) {
            continue;
        }
        if (result != ZOD_MEMLOG_OK) {
            return event_for(result);
        }
        server->config.on_message(server->config.ctx, slot->index, type, &msg);
    }

    return TCP_CLIENT_CLOSED;
}

// The slot is marked done before the last callback, so a client that connects right after
// seeing that event finds the slot free once the accept thread has joined this thread.
static int client_main(void *arg) {
    tcp_client_slot *slot   = (tcp_client_slot *)arg;
    tcp_server      *server = slot->server;
    tcp_client_event last;

    fire(server, slot->index, TCP_CLIENT_CONNECTED);
    last = read_stream(slot);

    zod_net_close(&slot->socket);
    zod_atomic_u32_store_release(&slot->state, TCP_SLOT_DONE);
    zod_atomic_u32_fetch_add_relaxed(&server->client_count, TCP_SERVER_ATOMIC_MINUS1);
    fire(server, slot->index, last);

    return 0;
}

static void reap_done(tcp_server *server) {
    unsigned int index;

    for (index = 0; index < TCP_SERVER_MAX_CLIENTS; index++) {
        tcp_client_slot *slot = &server->slots[index];

        if (zod_atomic_u32_load_acquire(&slot->state) != TCP_SLOT_DONE) {
            continue;
        }
        zod_thread_join(&slot->thread, NULL);
        zod_atomic_u32_store_release(&slot->state, TCP_SLOT_FREE);
    }
}

static tcp_client_slot *free_slot(tcp_server *server) {
    unsigned int index;

    for (index = 0; index < server->config.max_clients; index++) {
        if (zod_atomic_u32_load_acquire(&server->slots[index].state) == TCP_SLOT_FREE) {
            return &server->slots[index];
        }
    }

    return NULL;
}

static tcp_server_result slot_open(tcp_client_slot *slot, zod_net_socket *accepted) {
    zod_memlog_socket_cfg       cfg;
    zod_memlog_transport_source source;
    zod_thread_cfg              thread_cfg;

    memset(&cfg, 0, sizeof(cfg));
    memset(&thread_cfg, 0, sizeof(thread_cfg));

    // A socket handle is a plain value (descriptor and policy): the copy is the same socket.
    slot->socket = *accepted;
    memset(accepted, 0, sizeof(*accepted));

    cfg.kind   = ZOD_MEMLOG_SOCKET_TCP;
    cfg.socket = &slot->socket;
    zod_memlog_socket_init(&slot->transport, &cfg);
    source = zod_memlog_source_from_socket(&slot->transport);
    zod_memlog_reader_init(&slot->reader, &source, slot->buffer, sizeof(slot->buffer));

    snprintf(slot->thread_name, sizeof(slot->thread_name), TCP_SERVER_THREAD_NAME, slot->index);
    thread_cfg.fn   = client_main;
    thread_cfg.arg  = slot;
    thread_cfg.name = slot->thread_name;

    zod_atomic_u32_store_release(&slot->state, TCP_SLOT_RUNNING);
    zod_atomic_u32_fetch_add_relaxed(&slot->server->client_count, 1);
    if (zod_thread_create(&slot->thread, &thread_cfg) == ZOD_THREAD_OK) {
        return TCP_SERVER_OK;
    }

    zod_atomic_u32_fetch_add_relaxed(&slot->server->client_count, TCP_SERVER_ATOMIC_MINUS1);
    zod_atomic_u32_store_release(&slot->state, TCP_SLOT_FREE);
    zod_net_close(&slot->socket);

    return TCP_SERVER_ERR_THREAD;
}

static void take_client(tcp_server *server) {
    tcp_client_slot *slot;

    reap_done(server);
    slot = free_slot(server);
    if (slot != NULL && slot_open(slot, &server->pending) == TCP_SERVER_OK) {
        return;
    }

    zod_net_close(&server->pending);
    fire(server, TCP_SERVER_NO_SLOT, TCP_CLIENT_REFUSED);
}

static int accept_main(void *arg) {
    tcp_server *server = (tcp_server *)arg;

    while (!stop_wanted(server)) {
        zod_net_result result =
            zod_net_accept(&server->listener, &server->pending, ZOD_NET_POLL_NS);

        if (result == ZOD_NET_OK) {
            take_client(server);
        }
    }

    return 0;
}

tcp_server_result tcp_server_init(tcp_server *server, const tcp_server_config *config) {
    if (server == NULL || config == NULL || config->on_message == NULL) {
        return TCP_SERVER_ERR_ARG;
    }
    if (config->max_clients == 0 || config->max_clients > TCP_SERVER_MAX_CLIENTS) {
        return TCP_SERVER_ERR_ARG;
    }
    if (server->initialized && tcp_server_state_of(server) != TCP_SERVER_STOPPED) {
        return TCP_SERVER_ERR_STATE;
    }

    memset(server, 0, sizeof(*server));
    server->config      = *config;
    server->initialized = 1;
    for (unsigned int index = 0; index < TCP_SERVER_MAX_CLIENTS; index++) {
        server->slots[index].server = server;
        server->slots[index].index  = index;
    }

    return TCP_SERVER_OK;
}

tcp_server_result tcp_server_start(tcp_server *server) {
    zod_net_policy policy = zod_net_policy_tcp_server();
    zod_thread_cfg thread_cfg;

    if (server == NULL) {
        return TCP_SERVER_ERR_ARG;
    }
    if (!server->initialized || tcp_server_state_of(server) != TCP_SERVER_STOPPED) {
        return TCP_SERVER_ERR_STATE;
    }
    if (zod_net_listen(&server->listener, &policy, server->config.port) != ZOD_NET_OK) {
        return TCP_SERVER_ERR_BIND;
    }
    zod_net_port(&server->listener, &server->bound_port);

    memset(&thread_cfg, 0, sizeof(thread_cfg));
    thread_cfg.fn   = accept_main;
    thread_cfg.arg  = server;
    thread_cfg.name = TCP_SERVER_ACCEPT_NAME;

    zod_atomic_u32_store_release(&server->stop_requested, 0);
    zod_atomic_u32_store_release(&server->state, TCP_SERVER_LISTENING);
    if (zod_thread_create(&server->accept_thread, &thread_cfg) != ZOD_THREAD_OK) {
        zod_atomic_u32_store_release(&server->state, TCP_SERVER_STOPPED);
        zod_net_close(&server->listener);

        return TCP_SERVER_ERR_THREAD;
    }

    return TCP_SERVER_OK;
}

// Order matters: join every thread before closing the listener, a socket must not be closed
// under a thread that is waiting on it.
tcp_server_result tcp_server_stop(tcp_server *server) {
    if (server == NULL) {
        return TCP_SERVER_ERR_ARG;
    }
    if (tcp_server_state_of(server) != TCP_SERVER_LISTENING) {
        return TCP_SERVER_OK;
    }

    zod_atomic_u32_store_release(&server->state, TCP_SERVER_STOPPING);
    zod_atomic_u32_store_release(&server->stop_requested, 1);
    zod_thread_join(&server->accept_thread, NULL);

    for (unsigned int index = 0; index < TCP_SERVER_MAX_CLIENTS; index++) {
        tcp_client_slot *slot = &server->slots[index];

        if (zod_atomic_u32_load_acquire(&slot->state) == TCP_SLOT_FREE) {
            continue;
        }
        zod_thread_join(&slot->thread, NULL);
        zod_atomic_u32_store_release(&slot->state, TCP_SLOT_FREE);
    }

    zod_net_close(&server->listener);
    zod_atomic_u32_store_release(&server->state, TCP_SERVER_STOPPED);

    return TCP_SERVER_OK;
}
