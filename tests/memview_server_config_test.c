// memview_server: reading server.config.zcf.
#include "../memview/memview_config.c"
#include "../memview/memview_server.c"

#include <stdio.h>
#include <string.h>

#include "../server/tcp_server.c"

#define CONFIG_PATH   "build/memview_server_test.zcf"
#define MISSING_PATH  "build/no-such-dir/server.config.zcf"
#define OUT_CAP       8192u
#define CUSTOM_PORT   8123u
#define TWO_CLIENTS   2u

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

static void write_config(const char *text) {
    FILE *file = fopen(CONFIG_PATH, "w");

    fputs(text, file);
    fclose(file);
}

static memview_result load(const char *text, tcp_server_config *config) {
    write_config(text);
    *config = tcp_server_config_default();

    return load_config(CONFIG_PATH, config);
}

static void test_no_config_path_gives_the_defaults(void) {
    tcp_server_config config = tcp_server_config_default();

    CHECK(load_config(NULL, &config) == MEMVIEW_OK);
    CHECK(config.port == TCP_SERVER_DEFAULT_PORT);
    CHECK(config.max_clients == TCP_SERVER_MAX_CLIENTS);
}

static void test_a_missing_config_file_gives_the_defaults(void) {
    tcp_server_config config = tcp_server_config_default();

    CHECK(load_config(MISSING_PATH, &config) == MEMVIEW_OK);
    CHECK(config.port == TCP_SERVER_DEFAULT_PORT);
}

static void test_an_empty_config_file_gives_the_defaults(void) {
    tcp_server_config config;

    CHECK(load("", &config) == MEMVIEW_OK);
    CHECK(config.port == TCP_SERVER_DEFAULT_PORT);
}

static void test_port_and_max_clients_are_read(void) {
    tcp_server_config config;

    CHECK(load("server {\n  port 8123\n  max_clients 2\n}\n", &config) == MEMVIEW_OK);
    CHECK(config.port == CUSTOM_PORT);
    CHECK(config.max_clients == TWO_CLIENTS);
}

static void test_port_zero_is_allowed(void) {
    tcp_server_config config;

    CHECK(load("server { port 0 }\n", &config) == MEMVIEW_OK);
    CHECK(config.port == 0);
}

static void test_a_key_left_out_keeps_its_default(void) {
    tcp_server_config config;

    CHECK(load("server { port 8123 }\n", &config) == MEMVIEW_OK);
    CHECK(config.max_clients == TCP_SERVER_MAX_CLIENTS);
}

static void test_zero_max_clients_is_a_config_error(void) {
    tcp_server_config config;

    CHECK(load("server { max_clients 0 }\n", &config) == MEMVIEW_ERR_CONFIG);
}

static void test_max_clients_over_the_limit_is_a_config_error(void) {
    tcp_server_config config;
    char              text[64];

    snprintf(text, sizeof(text), "server { max_clients %u }\n", TCP_SERVER_MAX_CLIENTS + 1u);
    CHECK(load(text, &config) == MEMVIEW_ERR_CONFIG);
}

static void test_a_port_over_65535_is_a_config_error(void) {
    tcp_server_config config;

    CHECK(load("server { port 70000 }\n", &config) == MEMVIEW_ERR_CONFIG);
}

static void test_a_word_for_a_number_is_a_config_error(void) {
    tcp_server_config config;

    CHECK(load("server { port abc }\n", &config) == MEMVIEW_ERR_CONFIG);
}

static void test_an_unknown_key_is_a_config_error(void) {
    tcp_server_config config;

    CHECK(load("server { colour blue }\n", &config) == MEMVIEW_ERR_CONFIG);
}

static void test_a_key_outside_a_group_is_a_config_error(void) {
    tcp_server_config config;

    CHECK(load("port 8123\n", &config) == MEMVIEW_ERR_CONFIG);
}

static void test_an_unknown_group_is_a_config_error(void) {
    tcp_server_config config;

    CHECK(load("client { port 1 }\n", &config) == MEMVIEW_ERR_CONFIG);
}

static void test_a_syntax_error_is_a_config_error(void) {
    tcp_server_config config;

    CHECK(load("server {\n  port 8123\n", &config) == MEMVIEW_ERR_CONFIG);
}

static void test_a_failed_load_leaves_the_config_alone(void) {
    tcp_server_config config;

    load("server { port 8123\n  max_clients 9 }\n", &config);
    CHECK(config.port == TCP_SERVER_DEFAULT_PORT);
    CHECK(config.max_clients == TCP_SERVER_MAX_CLIENTS);
}

int main(void) {
    test_no_config_path_gives_the_defaults();
    test_a_missing_config_file_gives_the_defaults();
    test_an_empty_config_file_gives_the_defaults();
    test_port_and_max_clients_are_read();
    test_port_zero_is_allowed();
    test_a_key_left_out_keeps_its_default();
    test_zero_max_clients_is_a_config_error();
    test_max_clients_over_the_limit_is_a_config_error();
    test_a_port_over_65535_is_a_config_error();
    test_a_word_for_a_number_is_a_config_error();
    test_an_unknown_key_is_a_config_error();
    test_a_key_outside_a_group_is_a_config_error();
    test_an_unknown_group_is_a_config_error();
    test_a_syntax_error_is_a_config_error();
    test_a_failed_load_leaves_the_config_alone();

    printf("%d checks, %d failures\n", g_checks, g_failures);

    return g_failures ? 1 : 0;
}
