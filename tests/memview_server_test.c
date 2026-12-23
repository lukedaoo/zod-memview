// memview_server: start, stop, and a client's log reaching the hooks.
#include "../memview/memview_config.c"
#include "../memview/memview_server.c"

#include <stdio.h>
#include <string.h>

#include "../server/tcp_server.c"

#define CONFIG_PATH   "build/memview_server_test.zcf"
#define LOOPBACK      "127.0.0.1"
#define LOG_CAP       2048u
#define OUT_CAP       8192u
#define WAIT_LIMIT_MS 3000u
#define WAIT_STEP_MS  5u
#define FILE_ID       1u
#define LOG_MESSAGES   3u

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

typedef struct seen {
    zod_atomic_u32 messages;
    zod_atomic_u32 connected;
    zod_atomic_u32 closed;
} seen;

static seen g_seen;

static void count_message(void *ctx, unsigned int client, zod_memtrack_msg_type type,
                          const zod_memtrack_msg *msg) {
    (void)client;
    (void)type;
    (void)msg;
    zod_atomic_u32_fetch_add_relaxed(&((seen *)ctx)->messages, 1);
}

static void count_client(void *ctx, unsigned int client, tcp_client_event event) {
    seen *counts = (seen *)ctx;

    (void)client;
    if (event == TCP_CLIENT_CONNECTED) {
        zod_atomic_u32_fetch_add_relaxed(&counts->connected, 1);
    }
    if (event == TCP_CLIENT_CLOSED) {
        zod_atomic_u32_fetch_add_relaxed(&counts->closed, 1);
    }
}

static memview_server_hooks counting_hooks(void) {
    memview_server_hooks hooks = { count_message, count_client, &g_seen };

    memset(&g_seen, 0, sizeof(g_seen));

    return hooks;
}

static void write_config(const char *text) {
    FILE *file = fopen(CONFIG_PATH, "w");

    fputs(text, file);
    fclose(file);
}

static memview_server *start_on_free_port(void) {
    memview_server_hooks hooks  = counting_hooks();
    memview_server      *server = NULL;

    write_config("server { port 0 }\n");
    memview_server_start(CONFIG_PATH, &hooks, &server);

    return server;
}

static void test_start_listens_and_stop_closes(void) {
    memview_server *server = start_on_free_port();

    CHECK(server != NULL);
    CHECK(memview_server_port(server) != 0);
    CHECK(memview_server_stop(server) == MEMVIEW_OK);
}

static void test_start_with_a_broken_config_is_a_config_error(void) {
    memview_server_hooks hooks  = counting_hooks();
    memview_server      *server = NULL;

    write_config("server { port abc }\n");
    CHECK(memview_server_start(CONFIG_PATH, &hooks, &server) == MEMVIEW_ERR_CONFIG);
    CHECK(server == NULL);
}

static void test_start_twice_is_a_server_error(void) {
    memview_server_hooks hooks  = counting_hooks();
    memview_server      *first  = start_on_free_port();
    memview_server      *second = NULL;

    CHECK(memview_server_start(CONFIG_PATH, &hooks, &second) == MEMVIEW_ERR_SERVER);
    CHECK(second == NULL);
    memview_server_stop(first);
}

static void test_stop_of_nothing_is_a_server_error(void) {
    CHECK(memview_server_stop(NULL) == MEMVIEW_ERR_SERVER);
}

static void test_a_server_starts_again_after_stop(void) {
    memview_server *server = start_on_free_port();

    memview_server_stop(server);
    server = start_on_free_port();
    CHECK(server != NULL);
    memview_server_stop(server);
}

static void test_start_without_a_message_hook_is_a_server_error(void) {
    memview_server_hooks hooks  = { 0 };
    memview_server      *server = NULL;

    write_config("server { port 0 }\n");
    CHECK(memview_server_start(CONFIG_PATH, &hooks, &server) == MEMVIEW_ERR_SERVER);
    CHECK(server == NULL);
}

static void test_start_without_hooks_is_a_server_error(void) {
    memview_server *server = NULL;

    CHECK(memview_server_start(CONFIG_PATH, NULL, &server) == MEMVIEW_ERR_SERVER);
}

static size_t build_log(unsigned char *out, size_t cap) {
    static unsigned char       scratch[ZOD_MEMTRACK_STREAM_SCRATCH];
    zod_bytes_writer         bytes  = zod_bytes_writer_of(out, cap);
    zod_memtrack_writer_policy policy =
        zod_memtrack_writer_stream(zod_memtrack_sink_to_ram(&bytes));
    zod_memtrack_writer      writer;
    zod_mem_event            event = { 0 };

    zod_memtrack_writer_init(&writer, &policy, scratch, sizeof(scratch));
    zod_memtrack_write_hello(&writer, 1000u, 0u);
    zod_memtrack_write_file_name(&writer, FILE_ID, "a.c");
    event.time_ns = 1005u;
    event.op      = ZOD_MEM_EVENT_ALLOC;
    event.ptr     = 0x1000u;
    event.size    = 32u;
    event.file    = FILE_ID;
    event.line    = 7u;
    zod_memtrack_write_events(&writer, &event, 1);
    zod_memtrack_flush(&writer);

    return bytes.len;
}

static void send_log_and_close(unsigned short port) {
    unsigned char  log[LOG_CAP];
    size_t         len    = build_log(log, sizeof(log));
    zod_net_policy policy = zod_net_policy_tcp_live();
    zod_net_socket client;
    size_t         sent = 0;
    size_t         step = 0;

    memset(&client, 0, sizeof(client));
    zod_net_connect(&client, &policy, LOOPBACK, port);
    while (sent < len && zod_net_send(&client, log + sent, len - sent, &step) != ZOD_NET_ERR_IO) {
        sent += step;
        step = 0;
    }
    zod_net_close(&client);
}

static int wait_for(zod_atomic_u32 *value, unsigned int want) {
    for (unsigned int waited_ms = 0; waited_ms < WAIT_LIMIT_MS; waited_ms += WAIT_STEP_MS) {
        if (zod_atomic_u32_load_acquire(value) >= want) {
            return 1;
        }
        zod_thread_sleep_ms(WAIT_STEP_MS);
    }

    return zod_atomic_u32_load_acquire(value) >= want;
}

static void test_a_clients_log_reaches_the_hooks(void) {
    memview_server *server = start_on_free_port();

    send_log_and_close(memview_server_port(server));

    CHECK(wait_for(&g_seen.connected, 1));
    CHECK(wait_for(&g_seen.messages, LOG_MESSAGES));
    CHECK(wait_for(&g_seen.closed, 1));
    memview_server_stop(server);
}

int main(void) {
    test_start_listens_and_stop_closes();
    test_start_with_a_broken_config_is_a_config_error();
    test_start_twice_is_a_server_error();
    test_start_without_a_message_hook_is_a_server_error();
    test_start_without_hooks_is_a_server_error();
    test_stop_of_nothing_is_a_server_error();
    test_a_server_starts_again_after_stop();
    test_a_clients_log_reaches_the_hooks();

    printf("%d checks, %d failures\n", g_checks, g_failures);

    return g_failures ? 1 : 0;
}
