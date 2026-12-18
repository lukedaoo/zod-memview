// example-server: command line.
#include <stdio.h>
#include <string.h>

#define main example_server_main
#include "../tools/example-server.c"
#undef main
#include "../memview/memview_config.c"
#include "../memview/memview_server.c"
#include "../server/tcp_server.c"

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

#define ARGC(list) ((int)(sizeof(list) / sizeof((list)[0])))

static server_parse parse(int argc, const char *const *argv, server_options *options) {
    memset(options, 0, sizeof(*options));

    return example_server_parse_args(argc, argv, options);
}

static void test_no_arguments_use_the_default_config(void) {
    const char    *argv[] = { "example-server" };
    server_options options;

    CHECK(parse(ARGC(argv), argv, &options) == SERVER_PARSE_RUN);
    CHECK(strcmp(options.config_path, "server.config.zcf") == 0);
}

static void test_config_keeps_the_path(void) {
    const char    *argv[] = { "example-server", "--config", "other.zcf" };
    server_options options;

    CHECK(parse(ARGC(argv), argv, &options) == SERVER_PARSE_RUN);
    CHECK(strcmp(options.config_path, "other.zcf") == 0);
}

static void test_config_without_a_path_is_refused(void) {
    const char    *argv[] = { "example-server", "--config" };
    server_options options;

    CHECK(parse(ARGC(argv), argv, &options) == SERVER_PARSE_BAD);
}

static void test_a_bare_path_is_refused(void) {
    const char    *argv[] = { "example-server", "other.zcf" };
    server_options options;

    CHECK(parse(ARGC(argv), argv, &options) == SERVER_PARSE_BAD);
}

static void test_an_unknown_flag_is_refused(void) {
    const char    *argv[] = { "example-server", "--port", "1" };
    server_options options;

    CHECK(parse(ARGC(argv), argv, &options) == SERVER_PARSE_BAD);
}

static void test_extra_arguments_are_refused(void) {
    const char    *argv[] = { "example-server", "--config", "a.zcf", "b.zcf" };
    server_options options;

    CHECK(parse(ARGC(argv), argv, &options) == SERVER_PARSE_BAD);
}

static void test_help_is_help(void) {
    const char    *argv[] = { "example-server", "--help" };
    server_options options;

    CHECK(parse(ARGC(argv), argv, &options) == SERVER_PARSE_HELP);
}

static void test_short_help_is_help(void) {
    const char    *argv[] = { "example-server", "-h" };
    server_options options;

    CHECK(parse(ARGC(argv), argv, &options) == SERVER_PARSE_HELP);
}

int main(void) {
    test_no_arguments_use_the_default_config();
    test_config_keeps_the_path();
    test_config_without_a_path_is_refused();
    test_a_bare_path_is_refused();
    test_an_unknown_flag_is_refused();
    test_extra_arguments_are_refused();
    test_help_is_help();
    test_short_help_is_help();

    printf("%d checks, %d failures\n", g_checks, g_failures);

    return g_failures ? 1 : 0;
}
