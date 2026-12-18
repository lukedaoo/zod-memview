// example-client: reading client.config.zcf.
#include <stdio.h>
#include <string.h>

#define main example_client_main
#include "../tools/example-client.c"
#undef main
#include "../memview/memview_config.c"

#define CONFIG_PATH  "build/example_client_test.zcf"
#define MISSING_PATH "build/no-such-dir/client.config.zcf"
#define TEXT_CAP     128u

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

static int load(const char *text, client_config *config) {
    FILE *file = fopen(CONFIG_PATH, "w");

    fputs(text, file);
    fclose(file);
    *config = client_config_default();

    return client_load_config(CONFIG_PATH, config);
}

static int load_with(const char *key, const char *value, client_config *config) {
    char text[TEXT_CAP];

    snprintf(text, sizeof(text), "client { %s %s }\n", key, value);

    return load(text, config);
}

static void test_no_path_gives_the_defaults(void) {
    client_config config = client_config_default();

    CHECK(client_load_config(NULL, &config));
    CHECK(strcmp(config.host, DEFAULT_HOST) == 0);
    CHECK(config.port == DEFAULT_PORT);
    CHECK(config.interval_ms == DEFAULT_INTERVAL_MS);
    CHECK(config.max_events == ZOD_MEMTRACK_RING_EVENTS);
    CHECK(config.min_size == 0 && config.sample_every == 1u && config.run_seconds == 0);
}

static void test_a_missing_file_gives_the_defaults(void) {
    client_config config = client_config_default();

    CHECK(client_load_config(MISSING_PATH, &config));
    CHECK(config.interval_ms == DEFAULT_INTERVAL_MS);
}

static void test_an_empty_file_gives_the_defaults(void) {
    client_config config;

    CHECK(load("", &config));
    CHECK(config.port == DEFAULT_PORT);
}

static void test_every_key_is_read(void) {
    client_config config;

    CHECK(load("client {\n host example.org\n port 9000\n interval_ms 250\n max_events 64\n"
               " min_size 16\n sample_every 4\n run_seconds 30\n}\n",
               &config));
    CHECK(strcmp(config.host, "example.org") == 0);
    CHECK(config.port == 9000u);
    CHECK(config.interval_ms == 250u);
    CHECK(config.max_events == 64u);
    CHECK(config.min_size == 16u);
    CHECK(config.sample_every == 4u);
    CHECK(config.run_seconds == 30u);
}

static void test_a_key_left_out_keeps_its_default(void) {
    client_config config;

    CHECK(load_with("port", "9000", &config));
    CHECK(config.interval_ms == DEFAULT_INTERVAL_MS);
}

static void test_the_shipped_config_file_loads(void) {
    client_config config = client_config_default();

    CHECK(client_load_config(DEFAULT_CONFIG_PATH, &config));
}

static void test_a_port_of_zero_is_refused(void) {
    client_config config;

    CHECK(!load_with("port", "0", &config));
}

static void test_a_port_over_65535_is_refused(void) {
    client_config config;

    CHECK(!load_with("port", "65536", &config));
}

static void test_the_interval_has_a_floor(void) {
    client_config config;

    CHECK(!load_with("interval_ms", "9", &config));
    CHECK(load_with("interval_ms", "10", &config));
}

static void test_the_interval_has_a_ceiling(void) {
    client_config config;

    CHECK(load_with("interval_ms", "3600000", &config));
    CHECK(!load_with("interval_ms", "3600001", &config));
}

static void test_max_events_must_be_a_power_of_two(void) {
    client_config config;

    CHECK(load_with("max_events", "1", &config));
    CHECK(load_with("max_events", "1024", &config));
    CHECK(!load_with("max_events", "100", &config));
    CHECK(!load_with("max_events", "0", &config));
}

static void test_sample_every_cannot_be_zero(void) {
    client_config config;

    CHECK(!load_with("sample_every", "0", &config));
}

static void test_a_word_for_a_number_is_refused(void) {
    client_config config;

    CHECK(!load_with("port", "abc", &config));
}

static void test_an_empty_host_is_refused(void) {
    client_config config;

    CHECK(!load_with("host", "\"\"", &config));
}

static void test_a_host_that_is_too_long_is_refused(void) {
    client_config config;
    char          host[HOST_CAP + 1u];  // the ZCF parser itself refuses text over 64 characters

    memset(host, 'h', HOST_CAP);
    host[HOST_CAP] = '\0';
    CHECK(!load_with("host", host, &config));
}

static void test_an_unknown_key_is_refused(void) {
    client_config config;

    CHECK(!load_with("colour", "blue", &config));
}

static void test_an_unknown_group_is_refused(void) {
    client_config config;

    CHECK(!load("server { port 1 }\n", &config));
}

static void test_a_syntax_error_is_refused(void) {
    client_config config;

    CHECK(!load("client {\n port 9000\n", &config));
}

static void test_a_failed_load_leaves_the_config_alone(void) {
    client_config config;

    CHECK(!load("client { port 9000\n interval_ms 1 }\n", &config));
    CHECK(config.port == DEFAULT_PORT);
    CHECK(config.interval_ms == DEFAULT_INTERVAL_MS);
}

int main(void) {
    test_no_path_gives_the_defaults();
    test_a_missing_file_gives_the_defaults();
    test_an_empty_file_gives_the_defaults();
    test_every_key_is_read();
    test_a_key_left_out_keeps_its_default();
    test_the_shipped_config_file_loads();
    test_a_port_of_zero_is_refused();
    test_a_port_over_65535_is_refused();
    test_the_interval_has_a_floor();
    test_the_interval_has_a_ceiling();
    test_max_events_must_be_a_power_of_two();
    test_sample_every_cannot_be_zero();
    test_a_word_for_a_number_is_refused();
    test_an_empty_host_is_refused();
    test_a_host_that_is_too_long_is_refused();
    test_an_unknown_key_is_refused();
    test_an_unknown_group_is_refused();
    test_a_syntax_error_is_refused();
    test_a_failed_load_leaves_the_config_alone();

    printf("%d checks, %d failures\n", g_checks, g_failures);

    return g_failures ? 1 : 0;
}
