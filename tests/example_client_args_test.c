// example-client: command line.
#include <stdio.h>
#include <string.h>

#define main example_client_main
#include "../tools/example-client.c"
#undef main
#include "../memview/memview_config.c"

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

static client_parse parse(int argc, const char *const *argv, client_options *options) {
    memset(options, 0, sizeof(*options));

    return client_parse_args(argc, argv, options);
}

static void test_no_arguments_use_the_defaults(void) {
    const char    *argv[] = { "example-client" };
    client_options options;

    CHECK(parse(ARGC(argv), argv, &options) == CLIENT_PARSE_RUN);
    CHECK(strcmp(options.config_path, DEFAULT_CONFIG_PATH) == 0);
    CHECK(strcmp(options.name, DEFAULT_NAME) == 0);
}

static void test_config_keeps_the_path(void) {
    const char    *argv[] = { "example-client", "--config", "other.zcf" };
    client_options options;

    CHECK(parse(ARGC(argv), argv, &options) == CLIENT_PARSE_RUN);
    CHECK(strcmp(options.config_path, "other.zcf") == 0);
    CHECK(strcmp(options.name, DEFAULT_NAME) == 0);
}

static void test_name_keeps_the_name(void) {
    const char    *argv[] = { "example-client", "--name", "a" };
    client_options options;

    CHECK(parse(ARGC(argv), argv, &options) == CLIENT_PARSE_RUN);
    CHECK(strcmp(options.name, "a") == 0);
    CHECK(strcmp(options.config_path, DEFAULT_CONFIG_PATH) == 0);
}

static void test_both_options_work_in_either_order(void) {
    const char    *first[]  = { "example-client", "--config", "x.zcf", "--name", "b" };
    const char    *second[] = { "example-client", "--name", "b", "--config", "x.zcf" };
    client_options options;

    CHECK(parse(ARGC(first), first, &options) == CLIENT_PARSE_RUN);
    CHECK(strcmp(options.config_path, "x.zcf") == 0 && strcmp(options.name, "b") == 0);
    CHECK(parse(ARGC(second), second, &options) == CLIENT_PARSE_RUN);
    CHECK(strcmp(options.config_path, "x.zcf") == 0 && strcmp(options.name, "b") == 0);
}

static void test_config_without_a_path_is_refused(void) {
    const char    *argv[] = { "example-client", "--config" };
    client_options options;

    CHECK(parse(ARGC(argv), argv, &options) == CLIENT_PARSE_BAD);
}

static void test_name_without_a_value_is_refused(void) {
    const char    *argv[] = { "example-client", "--config", "x.zcf", "--name" };
    client_options options;

    CHECK(parse(ARGC(argv), argv, &options) == CLIENT_PARSE_BAD);
}

static void test_a_bare_word_is_refused(void) {
    const char    *argv[] = { "example-client", "x.zcf" };
    client_options options;

    CHECK(parse(ARGC(argv), argv, &options) == CLIENT_PARSE_BAD);
}

static void test_an_unknown_flag_is_refused(void) {
    const char    *argv[] = { "example-client", "--port", "1" };
    client_options options;

    CHECK(parse(ARGC(argv), argv, &options) == CLIENT_PARSE_BAD);
}

static void test_help_is_help(void) {
    const char    *long_form[]  = { "example-client", "--help" };
    const char    *short_form[] = { "example-client", "-h" };
    client_options options;

    CHECK(parse(ARGC(long_form), long_form, &options) == CLIENT_PARSE_HELP);
    CHECK(parse(ARGC(short_form), short_form, &options) == CLIENT_PARSE_HELP);
}

int main(void) {
    test_no_arguments_use_the_defaults();
    test_config_keeps_the_path();
    test_name_keeps_the_name();
    test_both_options_work_in_either_order();
    test_config_without_a_path_is_refused();
    test_name_without_a_value_is_refused();
    test_a_bare_word_is_refused();
    test_an_unknown_flag_is_refused();
    test_help_is_help();

    printf("%d checks, %d failures\n", g_checks, g_failures);

    return g_failures ? 1 : 0;
}
