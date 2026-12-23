// Shared by the tcp_server tests: a callback tally, a loopback client and a small log.
#ifndef TCP_TEST_UTIL_H
#define TCP_TEST_UTIL_H

#include <stdio.h>
#include <string.h>

#include "zod.h"

#include "../server/tcp_server.c"

#define LOOPBACK       "127.0.0.1"
#define WAIT_LIMIT_MS  3000u
#define WAIT_STEP_MS   5u
#define LOG_CAP        2048u
#define LOG_EVENTS     3u
#define LOG_MESSAGES   3u
#define MESSAGE_CAP    16u
#define EVENT_KINDS    8u
#define FILE_ID        1u
#define JUNK_CUT_BYTES 5u

static int g_checks;
static int g_failures;

#define CHECK(cond)                                                \
    do {                                                           \
        g_checks++;                                                \
        if (!(cond)) {                                             \
            g_failures++;                                          \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        }                                                          \
    } while (0)

// Written by server threads. Message order is only kept for one client at a time.
typedef struct tally {
    zod_atomic_u32  events[EVENT_KINDS];
    zod_atomic_u32  per_client[TCP_SERVER_MAX_CLIENTS];
    zod_atomic_u32  claimed;        // slot in types[], taken before the type is written
    zod_atomic_u32  message_count;  // published after the type is written
    zod_memtrack_msg_type types[MESSAGE_CAP];
} tally;

static tally      g_tally;
static tcp_server g_server;

// Adds one with release order, so a reader that sees the new count also sees earlier writes.
static inline void publish_one(zod_atomic_u32 *counter) {
    unsigned int old = zod_atomic_u32_load_relaxed(counter);

    while (!zod_atomic_u32_cas_acquire_release(counter, &old, old + 1u)) {
    }
}

static inline void tally_on_message(void *ctx, unsigned int client, zod_memtrack_msg_type type,
                                    const zod_memtrack_msg *msg) {
    tally       *seen = (tally *)ctx;
    unsigned int at   = zod_atomic_u32_fetch_add_relaxed(&seen->claimed, 1);

    (void)msg;
    if (client < TCP_SERVER_MAX_CLIENTS) {
        zod_atomic_u32_fetch_add_relaxed(&seen->per_client[client], 1);
    }
    if (at < MESSAGE_CAP) {
        seen->types[at] = type;
    }
    publish_one(&seen->message_count);
}

static inline void tally_on_client(void *ctx, unsigned int client, tcp_client_event event) {
    tally *seen = (tally *)ctx;

    (void)client;
    zod_atomic_u32_fetch_add_relaxed(&seen->events[event], 1);
}

static inline unsigned int seen_events(tcp_client_event event) {
    return zod_atomic_u32_load_acquire(&g_tally.events[event]);
}

static inline unsigned int seen_messages(void) {
    return zod_atomic_u32_load_acquire(&g_tally.message_count);
}

static inline unsigned int seen_from(unsigned int client) {
    return zod_atomic_u32_load_acquire(&g_tally.per_client[client]);
}

static inline int wait_for(zod_atomic_u32 *value, unsigned int want) {
    unsigned int waited_ms;

    for (waited_ms = 0; waited_ms < WAIT_LIMIT_MS; waited_ms += WAIT_STEP_MS) {
        if (zod_atomic_u32_load_acquire(value) >= want) {
            return 1;
        }
        zod_thread_sleep_ms(WAIT_STEP_MS);
    }

    return zod_atomic_u32_load_acquire(value) >= want;
}

static inline int wait_event(tcp_client_event event, unsigned int want) {
    return wait_for(&g_tally.events[event], want);
}

static inline int wait_messages(unsigned int want) { return wait_for(&g_tally.message_count, want); }

static inline tcp_server_config test_config(void) {
    tcp_server_config config = tcp_server_config_default();

    memset(&g_tally, 0, sizeof(g_tally));
    config.port       = 0;
    config.on_message = tally_on_message;
    config.on_client  = tally_on_client;
    config.ctx        = &g_tally;

    return config;
}

static inline int start_with(tcp_server *server, const tcp_server_config *config) {
    return tcp_server_init(server, config) == TCP_SERVER_OK &&
           tcp_server_start(server) == TCP_SERVER_OK;
}

static inline int start_server(void) {
    tcp_server_config config = test_config();

    return start_with(&g_server, &config);
}

static inline int client_open(zod_net_socket *client) {
    zod_net_policy policy = zod_net_policy_tcp_live();

    memset(client, 0, sizeof(*client));

    return zod_net_connect(client, &policy, LOOPBACK, tcp_server_port(&g_server)) == ZOD_NET_OK;
}

static inline int client_send(zod_net_socket *client, const void *bytes, size_t len) {
    const unsigned char *at   = (const unsigned char *)bytes;
    size_t               sent = 0;
    size_t               step = 0;

    while (sent < len) {
        zod_net_result result = zod_net_send(client, at + sent, len - sent, &step);

        if (result != ZOD_NET_OK && result != ZOD_NET_AGAIN) {
            return 0;
        }
        sent += step;
        step = 0;
        if (result == ZOD_NET_AGAIN) {
            zod_thread_yield();
        }
    }

    return 1;
}

static inline void write_events(zod_memtrack_writer *writer) {
    zod_mem_event event = { 0 };
    unsigned int  index;

    event.op   = ZOD_MEM_EVENT_ALLOC;
    event.size = 32u;
    event.file = FILE_ID;
    event.line = 7u;
    for (index = 0; index < LOG_EVENTS; index++) {
        event.time_ns = 1000u + index;
        event.ptr     = 0x1000u + index;
        zod_memtrack_write_events(writer, &event, 1);
    }
    zod_memtrack_flush(writer);
}

// HELLO, FILE_NAME, one EVENT batch: LOG_MESSAGES messages.
static inline size_t build_log(unsigned char *out, size_t cap) {
    static unsigned char       scratch[ZOD_MEMTRACK_STREAM_SCRATCH];
    zod_bytes_writer         bytes  = zod_bytes_writer_of(out, cap);
    zod_memtrack_writer_policy policy =
        zod_memtrack_writer_stream(zod_memtrack_sink_to_ram(&bytes));
    zod_memtrack_writer writer;

    zod_memtrack_writer_init(&writer, &policy, scratch, sizeof(scratch));
    zod_memtrack_write_hello(&writer, 1000u, 0u);
    zod_memtrack_write_file_name(&writer, FILE_ID, "a.c");
    write_events(&writer);

    return bytes.len;
}

static inline int client_send_log(zod_net_socket *client, size_t drop_tail_bytes) {
    unsigned char log[LOG_CAP];
    size_t        len = build_log(log, sizeof(log));

    return client_send(client, log, len - drop_tail_bytes);
}

static inline void client_close(zod_net_socket *client) { zod_net_close(client); }

static inline void stop_server(void) { tcp_server_stop(&g_server); }

#endif
