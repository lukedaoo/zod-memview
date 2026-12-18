// Example client: tracks its own allocations and sends them to example-server.
//
//   example-client                          config: client.config.zcf
//   example-client --config <file> --name <name>
//
// Start the server first, then up to max_clients of these (give each its own --name).
// What it sends is bounded: events wait in a ring, one batch goes out per interval, and what
// does not fit in the ring is dropped and counted. Stop with Ctrl-C.
//
// Built with memtrack on (see build.c). The client uses corelib only.
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../memview/memview_config.h"
#include "zod.h"

#define DEFAULT_CONFIG_PATH "client.config.zcf"
#define DEFAULT_NAME        "client"
#define DEFAULT_HOST        "127.0.0.1"
#define DEFAULT_PORT        7792u
#define DEFAULT_INTERVAL_MS 5000u
#define CLIENT_USAGE        "usage: example-client [--config <file>] [--name <name>]\n"
#define HOST_CAP            64u
#define BATCH_EVENTS        128u
#define BATCH_BYTES         4096u
#define STEP_SLEEP_MS       50u
#define KEEP_EVERY          10u
#define BLOCK_BASE          32u
#define BLOCK_STEP          16u
#define BLOCK_KINDS         8u
#define MAX_SENT_TRIES      2000u
#define MS_PER_SECOND       1000ull
#define NS_PER_MS           1000000ull

enum {
    ARGS_NONE       = 1,
    ARG_FIRST_FLAG  = 1,
    ARGS_PER_OPTION = 2,
    PORT_MAX    = 65535,
    INTERVAL_MIN_MS = 10,
    INTERVAL_MAX_MS = 3600000,
    EVENTS_MAX      = 65536,
    MIN_SIZE_MAX    = 1048576,
    SAMPLE_MAX      = 1000,
    RUN_SECONDS_MAX = 86400,
};

typedef struct client_config {
    char         host[HOST_CAP];
    unsigned int port;
    unsigned int interval_ms;
    unsigned int max_events;
    unsigned int min_size;
    unsigned int sample_every;
    unsigned int run_seconds;
} client_config;

typedef struct client_options {
    const char *config_path;
    const char *name;
} client_options;

typedef enum client_parse { CLIENT_PARSE_RUN, CLIENT_PARSE_HELP, CLIENT_PARSE_BAD } client_parse;

static client_config client_config_default(void) {
    client_config config = { DEFAULT_HOST,   DEFAULT_PORT, DEFAULT_INTERVAL_MS,
                             ZOD_MEMTRACK_RING_EVENTS, 0u, 1u, 0u };

    return config;
}

static int is_power_of_two(unsigned int value) { return value != 0 && (value & (value - 1u)) == 0; }

static int read_host(const zod_config *cfg, client_config *config) {
    const char *host = zod_config_find(cfg, "client.host");

    if (host == NULL) {
        return 1;
    }
    if (*host == '\0' || strlen(host) >= sizeof(config->host)) {
        fprintf(stderr, "memview: client.host must be 1 to %u characters\n", HOST_CAP - 1u);

        return 0;
    }
    strcpy(config->host, host);

    return 1;
}

// A number key left out keeps the default. Returns 0 when a value is bad.
static int read_number(const zod_config *cfg, const char *key, unsigned long min, unsigned long max,
                       unsigned int *field) {
    unsigned long         number = 0;
    memview_config_number state  = memview_config_get_number(cfg, key, min, max, &number);

    if (state == MEMVIEW_NUMBER_OK) {
        *field = (unsigned int)number;
    }

    return state != MEMVIEW_NUMBER_BAD;
}

static int read_values(const zod_config *cfg, client_config *config) {
    return read_host(cfg, config) &&
           read_number(cfg, "client.port", 1, PORT_MAX, &config->port) &&
           read_number(cfg, "client.interval_ms", INTERVAL_MIN_MS, INTERVAL_MAX_MS,
                       &config->interval_ms) &&
           read_number(cfg, "client.max_events", 1, EVENTS_MAX, &config->max_events) &&
           read_number(cfg, "client.min_size", 0, MIN_SIZE_MAX, &config->min_size) &&
           read_number(cfg, "client.sample_every", 1, SAMPLE_MAX, &config->sample_every) &&
           read_number(cfg, "client.run_seconds", 0, RUN_SECONDS_MAX, &config->run_seconds);
}

// Reads into a draft, so a bad file leaves config alone.
static int client_load_config(const char *path, client_config *config) {
    static const char *const known[] = { "client.host",        "client.port",
                                         "client.interval_ms", "client.max_events",
                                         "client.min_size",    "client.sample_every",
                                         "client.run_seconds" };
    client_config            draft   = *config;
    zod_config               cfg;
    int                      good = 0;

    if (memview_config_open(path, &cfg) == MEMVIEW_CONFIG_OK &&
        memview_config_check_keys(&cfg, known, sizeof(known) / sizeof(known[0])) ==
            MEMVIEW_CONFIG_OK &&
        read_values(&cfg, &draft)) {
        good = 1;
    }
    if (good && !is_power_of_two(draft.max_events)) {
        fprintf(stderr, "memview: client.max_events must be a power of two\n");
        good = 0;
    }
    if (good) {
        *config = draft;
    }
    memview_config_close(&cfg);

    return good;
}

static int is_help(const char *word) {
    return strcmp(word, "--help") == 0 || strcmp(word, "-h") == 0;
}

static client_parse client_parse_args(int argc, const char *const *argv, client_options *options) {
    zod_arg      arg;
    unsigned int count;

    options->config_path = DEFAULT_CONFIG_PATH;
    options->name        = DEFAULT_NAME;
    if (zod_arg_parse_from_argv(&arg, argc, argv) != ZOD_ARG_OK) {
        return CLIENT_PARSE_BAD;
    }

    count = zod_arg_count(&arg);
    if (count == ARGS_NONE + 1 && is_help(zod_arg_at(&arg, ARG_FIRST_FLAG))) {
        return CLIENT_PARSE_HELP;
    }
    for (unsigned int at = ARG_FIRST_FLAG; at < count; at += ARGS_PER_OPTION) {
        const char *flag = zod_arg_at(&arg, at);

        if (at + 1 >= count) {
            return CLIENT_PARSE_BAD;
        }
        if (strcmp(flag, "--config") == 0) {
            options->config_path = zod_arg_at(&arg, at + 1);
        } else if (strcmp(flag, "--name") == 0) {
            options->name = zod_arg_at(&arg, at + 1);
        } else {
            return CLIENT_PARSE_BAD;
        }
    }

    return CLIENT_PARSE_RUN;
}

static volatile sig_atomic_t g_interrupted;

static void on_interrupt(int signal_number) {
    (void)signal_number;
    g_interrupted = 1;
}

// A few allocations a step. One block in KEEP_EVERY is leaked, so there is something to see.
static void work_step(unsigned int step) {
    const zod_mem_policy *heap  = zod_mem_default_policy_get();
    unsigned int          size  = BLOCK_BASE + (step % BLOCK_KINDS) * BLOCK_STEP;
    void                 *block = zod_mem_alloc(heap, size, ZOD_MEM_TAG_GENERAL);

    if (step % KEEP_EVERY != 0) {
        zod_mem_free_sized(heap, block, size);
    }
}

// Pumps once per interval: nothing is sent in between.
static void run_loop(const client_config *config) {
    unsigned long long start_ns    = zod_time_ticks_ns();
    unsigned long long interval_ns = config->interval_ms * NS_PER_MS;
    unsigned long long end_ns      = start_ns + config->run_seconds * MS_PER_SECOND * NS_PER_MS;
    unsigned long long next_ns     = start_ns + interval_ns;

    for (unsigned int step = 0; !g_interrupted; step++) {
        unsigned long long now_ns = zod_time_ticks_ns();

        if (config->run_seconds != 0 && now_ns >= end_ns) {
            break;
        }
        if (now_ns >= next_ns) {
            zod_memtrack_pump(now_ns);
            next_ns += interval_ns;
        }
        work_step(step);
        zod_thread_sleep_ms(STEP_SLEEP_MS);
    }
}

static void wait_until_sent(const zod_memlog_socket *transport, zod_memlog_transport_sink *sink) {
    for (unsigned int tries = 0; tries < MAX_SENT_TRIES && zod_memlog_socket_pending(transport) > 0;
         tries++) {
        sink->flush(sink->ctx);
        zod_thread_sleep_ms(1);
    }
}

static const char *start_problem(zod_memtrack_result result) {
    if (result == ZOD_MEMTRACK_ERR_MODE) {
        return "memtrack unavailable: build with ZOD_MEM_MODE=profile or debug";
    }
    if (result == ZOD_MEMTRACK_ERR_ARG) {
        return "memtrack refused the config: check max_events, min_size and sample_every";
    }

    return "memtrack could not start";
}

static int run_client(const client_config *config, const char *name) {
    static unsigned char      scratch[ZOD_MEMLOG_PACKED_SCRATCH_SIZE(BATCH_EVENTS)];
    static unsigned char      staging[ZOD_MEMLOG_PACKED_SCRATCH_SIZE(BATCH_EVENTS)];
    zod_net_policy            net_policy = zod_net_policy_tcp_live();
    zod_net_socket            socket     = { .storage = { 0 } };
    zod_memlog_socket         transport;
    zod_memlog_socket_cfg     transport_cfg = { ZOD_MEMLOG_SOCKET_TCP, &socket, NULL, staging,
                                                sizeof(staging) };
    zod_memlog_transport_sink sink;
    zod_memlog_writer_policy  writer_policy;
    zod_memtrack_cfg          cfg = { 0 };
    zod_memtrack_stats        stats;
    zod_memtrack_result       started;

    if (zod_net_connect(&socket, &net_policy, config->host, (unsigned short)config->port) !=
        ZOD_NET_OK) {
        fprintf(stderr, "cannot connect to %s:%u. Start example-server first.\n", config->host,
                config->port);
        return EXIT_FAILURE;
    }
    zod_memlog_socket_init(&transport, &transport_cfg);

    // DROP: a full socket drops the batch and counts it, the app never waits.
    // Latency 0: every pump sends what it holds.
    sink                               = zod_memlog_sink_to_socket(&transport);
    writer_policy                      = zod_memlog_writer_stream(sink);
    writer_policy.event_format         = ZOD_MEMLOG_FORMAT_PACKED;
    writer_policy.flush.max_events     = BATCH_EVENTS;
    writer_policy.flush.max_bytes      = BATCH_BYTES;
    writer_policy.flush.max_latency_ns = 0;
    cfg.ring_events                    = config->max_events;
    cfg.min_size                       = config->min_size;
    cfg.sample_every                   = config->sample_every;
    cfg.log.policy                     = &writer_policy;
    cfg.log.scratch                    = scratch;
    cfg.log.scratch_cap                = sizeof(scratch);

    started = zod_memtrack_start(&cfg);
    if (started != ZOD_MEMTRACK_OK) {
        fprintf(stderr, "%s\n", start_problem(started));
        zod_net_close(&socket);

        return EXIT_FAILURE;
    }
    zod_memtrack_thread_name(name);
    fprintf(stderr, "sending to %s:%u every %u ms, Ctrl-C to stop\n", config->host, config->port,
            config->interval_ms);

    run_loop(config);
    zod_memtrack_stop();
    wait_until_sent(&transport, &sink);
    zod_net_close(&socket);

    stats = zod_memtrack_stats_get();
    fprintf(stderr, "events=%llu dropped=%llu\n", stats.events, stats.dropped);

    return EXIT_SUCCESS;
}

int main(int argc, char **argv) {
    client_config  config = client_config_default();
    client_options options;

    switch (client_parse_args(argc, (const char *const *)argv, &options)) {
        case CLIENT_PARSE_RUN:
            break;
        case CLIENT_PARSE_HELP:
            fputs(CLIENT_USAGE, stdout);
            return EXIT_SUCCESS;
        case CLIENT_PARSE_BAD:
            fputs(CLIENT_USAGE, stderr);
            return EXIT_FAILURE;
    }
    if (!client_load_config(options.config_path, &config)) {
        return EXIT_FAILURE;
    }

    signal(SIGINT, on_interrupt);

    return run_client(&config, options.name);
}
