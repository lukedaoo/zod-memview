// example-client against a real example-server loop: what it sends, and how much.
// Needs memtrack on, see build.c (TRACK_FLAGS).
#include <stdio.h>
#include <string.h>

#define main example_client_main
#include "../tools/example-client.c"
#undef main
#include "../memview/memview_config.c"
#include "../memview/memview_server.c"
#include "../server/tcp_server.c"

#define SERVER_CONFIG   "build/example_client_run_test.zcf"
#define INTERVAL_MS     400u
#define SHORT_MS        250u
#define RUN_SECONDS     1u
#define SMALL_RING      8u
#define MAX_SHORT_RUNS  6u
#define PUMPS_PER_RUN   4u
#define EARLIEST_MS     300u
#define WAIT_LIMIT_MS   3000u
#define WAIT_STEP_MS    5u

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

// One client at a time, so each field has one writer thread.
typedef struct seen {
    zod_atomic_u32 connected;
    zod_atomic_u32 closed;
    zod_atomic_u32 cut;
    zod_atomic_u32 event_batches;
    zod_atomic_u32 events;
    zod_atomic_u32 biggest_batch;
    zod_atomic_u32 dropped;
    zod_atomic_u32 first_batch_ms;  // since the run started
} seen;

static seen               g_seen;
static zod_atomic_u64     g_start_ns;

static void on_message(void *ctx, unsigned int client, zod_memtrack_msg_type type,
                       const zod_memtrack_msg *msg) {
    seen        *counts = (seen *)ctx;
    unsigned int count;

    (void)client;
    if (type == ZOD_MEMTRACK_MSG_DROP) {
        zod_atomic_u32_fetch_add_relaxed(&counts->dropped, (unsigned int)msg->drop.count);
    }
    if (type != ZOD_MEMTRACK_MSG_EVENT) {
        return;
    }
    count = msg->rbatch.count;
    if (zod_atomic_u32_fetch_add_relaxed(&counts->event_batches, 1) == 0) {
        zod_atomic_u32_store_release(&counts->first_batch_ms,
                                     (unsigned int)((zod_time_ticks_ns() - zod_atomic_u64_load_acquire(&g_start_ns)) / NS_PER_MS));
    }
    zod_atomic_u32_fetch_add_relaxed(&counts->events, count);
    if (count > zod_atomic_u32_load_relaxed(&counts->biggest_batch)) {
        zod_atomic_u32_store_release(&counts->biggest_batch, count);
    }
}

static void on_client(void *ctx, unsigned int client, tcp_client_event event) {
    seen *counts = (seen *)ctx;

    (void)client;
    if (event == TCP_CLIENT_CONNECTED) {
        zod_atomic_u32_fetch_add_relaxed(&counts->connected, 1);
    }
    if (event == TCP_CLIENT_CLOSED) {
        zod_atomic_u32_fetch_add_relaxed(&counts->closed, 1);
    }
    if (event == TCP_CLIENT_CUT) {
        zod_atomic_u32_fetch_add_relaxed(&counts->cut, 1);
    }
}

static unsigned int get(zod_atomic_u32 *value) {
    return zod_atomic_u32_load_acquire(value);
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

static memview_server *start_server(void) {
    memview_server_hooks hooks  = { on_message, on_client, &g_seen };
    memview_server      *server = NULL;
    FILE                *file   = fopen(SERVER_CONFIG, "w");

    fputs("server { port 0 }\n", file);
    fclose(file);
    memset(&g_seen, 0, sizeof(g_seen));
    memview_server_start(SERVER_CONFIG, &hooks, &server);

    return server;
}

// Every run uses SMALL_RING: a thread keeps the ring it got at the first start, so one process
// cannot change it between runs.
static client_config config_for(const memview_server *server, unsigned int interval_ms) {
    client_config config = client_config_default();

    config.port        = memview_server_port(server);
    config.interval_ms = interval_ms;
    config.max_events  = SMALL_RING;
    config.run_seconds = RUN_SECONDS;

    return config;
}

// Runs a client for RUN_SECONDS against a fresh server and waits for it to hang up.
static int run_against_server(unsigned int interval_ms) {
    memview_server *server = start_server();
    client_config   config = config_for(server, interval_ms);
    int             result;

    zod_atomic_u64_store_release(&g_start_ns, zod_time_ticks_ns());
    result     = run_client(&config, "test");
    wait_for(&g_seen.closed, 1);
    memview_server_stop(server);

    return result;
}

static void test_a_run_connects_and_closes_clean(void) {
    CHECK(run_against_server(SHORT_MS) == EXIT_SUCCESS);
    CHECK(get(&g_seen.connected) == 1u);
    CHECK(get(&g_seen.closed) == 1u);
    CHECK(get(&g_seen.cut) == 0);
}

static void test_the_server_receives_events(void) {
    run_against_server(SHORT_MS);

    CHECK(get(&g_seen.events) > 0);
}

static void test_nothing_is_sent_before_the_first_interval(void) {
    run_against_server(INTERVAL_MS);

    CHECK(get(&g_seen.event_batches) > 0);
    CHECK(get(&g_seen.first_batch_ms) >= EARLIEST_MS);
}

static void test_batches_follow_the_interval_not_the_work(void) {
    run_against_server(SHORT_MS);

    CHECK(get(&g_seen.event_batches) <= MAX_SHORT_RUNS);
}

static void test_no_batch_is_bigger_than_a_live_batch(void) {
    run_against_server(INTERVAL_MS);

    CHECK(get(&g_seen.biggest_batch) > 0);
    CHECK(get(&g_seen.biggest_batch) <= ZOD_MEMTRACK_STREAM_EVENTS);
}

static void test_events_stay_within_the_cap(void) {
    run_against_server(INTERVAL_MS);

    CHECK(get(&g_seen.events) <= SMALL_RING * PUMPS_PER_RUN);
}

static void test_a_full_ring_reports_a_drop(void) {
    run_against_server(INTERVAL_MS);

    CHECK(get(&g_seen.dropped) > 0);
}

static void test_no_server_is_a_failure(void) {
    memview_server *server = start_server();
    client_config   config = config_for(server, SHORT_MS);

    memview_server_stop(server);
    CHECK(run_client(&config, "test") == EXIT_FAILURE);
}

static void test_a_second_run_works_after_the_first(void) {
    run_against_server(SHORT_MS);
    run_against_server(SHORT_MS);

    CHECK(get(&g_seen.events) > 0);
    CHECK(get(&g_seen.closed) == 1u);
}

int main(void) {
    test_a_run_connects_and_closes_clean();
    test_the_server_receives_events();
    test_nothing_is_sent_before_the_first_interval();
    test_batches_follow_the_interval_not_the_work();
    test_no_batch_is_bigger_than_a_live_batch();
    test_events_stay_within_the_cap();
    test_a_full_ring_reports_a_drop();
    test_no_server_is_a_failure();
    test_a_second_run_works_after_the_first();

    printf("%d checks, %d failures\n", g_checks, g_failures);

    return g_failures ? 1 : 0;
}
