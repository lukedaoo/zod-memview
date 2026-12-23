// Example client: tracks its own allocations and sends them to example-server.
//
//   example-client                          config: client.config.zcf
//   example-client --config <file> --name <name>
//
// Start the server first, then up to max_clients of these (give each its own --name).
// What it sends is bounded: events wait in a ring, they are sent once per interval in batches of
// up to ZOD_MEMTRACK_STREAM_EVENTS, and what does not fit in the ring is dropped and counted.
// host is an IPv4 address, "localhost" or a name. Stop with Ctrl-C.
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
#define STEP_SLEEP_MS       50u
#define KEEP_EVERY          10u
#define BLOCK_BASE          32u
#define BLOCK_STEP          16u
#define BLOCK_KINDS         8u
#define MS_PER_SECOND       1000ull
#define NS_PER_MS           1000000ull

enum {
    ARGS_NONE       = 1,
    ARG_FIRST_FLAG  = 1,
    ARGS_PER_OPTION = 2,
    PORT_MAX        = 65535,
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
    client_config config = {
        DEFAULT_HOST, DEFAULT_PORT, DEFAULT_INTERVAL_MS, ZOD_MEMTRACK_RING_EVENTS, 0u, 1u, 0u
    };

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
    return read_host(cfg, config) && read_number(cfg, "client.port", 1, PORT_MAX, &config->port) &&
           read_number(cfg, "client.interval_ms", INTERVAL_MIN_MS, INTERVAL_MAX_MS,
                       &config->interval_ms) &&
           read_number(cfg, "client.max_events", 1, EVENTS_MAX, &config->max_events) &&
           read_number(cfg, "client.min_size", 0, MIN_SIZE_MAX, &config->min_size) &&
           read_number(cfg, "client.sample_every", 1, SAMPLE_MAX, &config->sample_every) &&
           read_number(cfg, "client.run_seconds", 0, RUN_SECONDS_MAX, &config->run_seconds);
}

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

static void work_step(unsigned int step) {
    const zod_mem_policy *heap  = zod_mem_default_policy_get();
    unsigned int          size  = BLOCK_BASE + (step % BLOCK_KINDS) * BLOCK_STEP;
    void                 *block = zod_mem_alloc(heap, size, ZOD_MEM_TAG_GENERAL);

    if (step % KEEP_EVERY != 0) {
        zod_mem_free_sized(heap, block, size);
    }
}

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

static zod_memtrack_result connect_wait(zod_memtrack_net_target *net) {
    zod_memtrack_result result = zod_memtrack_net_open(net);

    while (result == ZOD_MEMTRACK_AGAIN) {
        zod_thread_sleep_ms(1);
        result = zod_memtrack_net_poll(net);
    }

    return result;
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

static const char *connect_problem(zod_memtrack_result result) {
    if (result == ZOD_MEMTRACK_ERR_ARG) {
        return "bad host or port: check client.host and client.port";
    }
    if (result == ZOD_MEMTRACK_ERR_IO) {
        return "cannot connect. Start example-server first.";
    }

    return start_problem(result);
}

static int run_client(const client_config *config, const char *name) {
    static zod_memtrack_net_target net;
    zod_memtrack_cfg               cfg = { 0 };
    zod_memtrack_stats             stats;
    zod_memtrack_result            result;

    cfg.ring_events  = config->max_events;
    cfg.min_size     = config->min_size;
    cfg.sample_every = config->sample_every;

    result           = zod_memtrack_start(&cfg);
    if (result != ZOD_MEMTRACK_OK) {
        fprintf(stderr, "%s\n", start_problem(result));

        return EXIT_FAILURE;
    }

    result = zod_memtrack_builder_net(&net, config->host, (unsigned short)config->port);
    if (result == ZOD_MEMTRACK_OK) {
        net.out.mode   = ZOD_MEMTRACK_MODE_LIVE;
        net.out.format = ZOD_MEMTRACK_FORMAT_PACKED;
        result         = connect_wait(&net);
    }
    if (result != ZOD_MEMTRACK_OK) {
        fprintf(stderr, "%s (%s:%u)\n", connect_problem(result), config->host, config->port);
        zod_memtrack_stop();

        return EXIT_FAILURE;
    }
    zod_memtrack_thread_name(name);
    fprintf(stderr, "sending to %s:%u every %u ms, Ctrl-C to stop\n", config->host, config->port,
            config->interval_ms);

    run_loop(config);
    zod_memtrack_stop();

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
