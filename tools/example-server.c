// Example server: prints every client's messages as text.
//
//   example-server                    config: server.config.zcf
//   example-server --config <file>
//
// Stop with Ctrl-C. Shows how a program plugs its own callbacks into memview_server.
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>

#define ZLOG_TEXT_IMPLEMENTATION
#include "../lib/zlog_text.h"
#include "../memview/memview.h"

#define DEFAULT_CONFIG_PATH "server.config.zcf"
#define SERVER_USAGE        "usage: example-server [--config <file>]\n"
#define WAIT_STEP_MS        100u

enum {
    ARGS_NONE        = 1,
    ARGS_WITH_CONFIG = 3,
    ARG_FLAG_OR_HELP = 1,
    ARG_CONFIG_PATH  = 2,
};

typedef struct print_state {
    FILE          *out;
    zod_atomic_u32 lock;
    unsigned int   last_client;
    zlog_text      texts[TCP_SERVER_MAX_CLIENTS];
} print_state;

static print_state g_state;

static void lock(void) {
    while (zod_atomic_u32_exchange_acquire_release(&g_state.lock, 1) == 1) {
        zod_thread_yield();
    }
}

static void unlock(void) { zod_atomic_u32_store_release(&g_state.lock, 0); }

static void reset_client(unsigned int client) {
    zlog_text_init(&g_state.texts[client], g_state.out);
}

static void on_message(void *ctx, unsigned int client, zod_memtrack_msg_type type,
                       const zod_memtrack_msg *msg) {
    (void)ctx;
    if (client >= TCP_SERVER_MAX_CLIENTS) {
        return;
    }

    lock();
    if (client != g_state.last_client) {
        fprintf(g_state.out, "# client %u\n", client);
        g_state.last_client = client;
    }
    zlog_text_message(&g_state.texts[client], type, msg);
    fflush(g_state.out);
    unlock();
}

static void on_client(void *ctx, unsigned int client, tcp_client_event event) {
    (void)ctx;

    lock();
    if (event == TCP_CLIENT_CONNECTED && client < TCP_SERVER_MAX_CLIENTS) {
        reset_client(client);
    }
    fprintf(g_state.out, "# client %u %s\n", client, tcp_client_event_name(event));
    g_state.last_client = client;
    fflush(g_state.out);
    unlock();
}

void example_server_hooks(memview_server_hooks *hooks, FILE *out) {
    lock();
    g_state.out         = out;
    g_state.last_client = TCP_SERVER_NO_SLOT;
    for (unsigned int client = 0; client < TCP_SERVER_MAX_CLIENTS; client++) {
        reset_client(client);
    }
    unlock();

    hooks->on_message = on_message;
    hooks->on_client  = on_client;
    hooks->ctx        = &g_state;
}

typedef enum server_parse { SERVER_PARSE_RUN, SERVER_PARSE_HELP, SERVER_PARSE_BAD } server_parse;

typedef struct server_options {
    const char *config_path;
} server_options;

static server_parse example_server_parse_args(int argc, const char *const *argv,
                                              server_options *options) {
    zod_arg      arg;
    unsigned int count;
    const char  *flag;

    options->config_path = DEFAULT_CONFIG_PATH;
    if (zod_arg_parse_from_argv(&arg, argc, argv) != ZOD_ARG_OK) {
        return SERVER_PARSE_BAD;
    }

    count = zod_arg_count(&arg);
    if (count == ARGS_NONE) {
        return SERVER_PARSE_RUN;
    }
    flag = zod_arg_at(&arg, ARG_FLAG_OR_HELP);
    if (count == ARGS_NONE + 1 && (strcmp(flag, "--help") == 0 || strcmp(flag, "-h") == 0)) {
        return SERVER_PARSE_HELP;
    }
    if (count != ARGS_WITH_CONFIG || strcmp(flag, "--config") != 0) {
        return SERVER_PARSE_BAD;
    }
    options->config_path = zod_arg_at(&arg, ARG_CONFIG_PATH);

    return SERVER_PARSE_RUN;
}

static volatile sig_atomic_t g_interrupted;

static void on_interrupt(int signal_number) {
    (void)signal_number;
    g_interrupted = 1;
}

int main(int argc, char **argv) {
    memview_server_hooks hooks = { 0 };
    server_options       options;
    memview_server      *server;

    switch (example_server_parse_args(argc, (const char *const *)argv, &options)) {
        case SERVER_PARSE_RUN:
            break;
        case SERVER_PARSE_HELP:
            fputs(SERVER_USAGE, stdout);
            return EXIT_SUCCESS;
        case SERVER_PARSE_BAD:
            fputs(SERVER_USAGE, stderr);
            return EXIT_FAILURE;
    }

    example_server_hooks(&hooks, stdout);
    if (memview_server_start(options.config_path, &hooks, &server) != MEMVIEW_OK) {
        return EXIT_FAILURE;
    }

    signal(SIGINT, on_interrupt);
    fprintf(stderr, "listening on port %u (all interfaces), Ctrl-C to stop\n",
            memview_server_port(server));
    while (!g_interrupted) {
        zod_thread_sleep_ms(WAIT_STEP_MS);
    }

    memview_server_stop(server);

    return EXIT_SUCCESS;
}
