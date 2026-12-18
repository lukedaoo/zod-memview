#include <stdio.h>
#include <string.h>

#define main zlog_viewer_main
#include "../tools/zlog-viewer.c"
#undef main
#include "../memview/memview_dump.c"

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

static viewer_parse parse(int argc, const char *const *argv, viewer_options *options) {
    memset(options, 0, sizeof(*options));

    return viewer_parse_args(argc, argv, options);
}

static void test_a_path_alone_prints_to_the_console(void) {
    const char    *argv[] = { "zlog-viewer", "a.zlog" };
    viewer_options options;

    CHECK(parse(ARGC(argv), argv, &options) == VIEWER_PARSE_RUN);
    CHECK(strcmp(options.log_path, "a.zlog") == 0);
    CHECK(options.out_path == NULL);
}

static void test_out_keeps_the_out_path(void) {
    const char    *argv[] = { "zlog-viewer", "a.zlog", "--out", "o.txt" };
    viewer_options options;

    CHECK(parse(ARGC(argv), argv, &options) == VIEWER_PARSE_RUN);
    CHECK(strcmp(options.out_path, "o.txt") == 0);
}

static void test_out_equal_to_the_input_is_refused(void) {
    const char    *argv[] = { "zlog-viewer", "a.zlog", "--out", "a.zlog" };
    viewer_options options;

    CHECK(parse(ARGC(argv), argv, &options) == VIEWER_PARSE_BAD);
}

static void test_no_arguments_is_refused(void) {
    const char    *argv[] = { "zlog-viewer" };
    viewer_options options;

    CHECK(parse(ARGC(argv), argv, &options) == VIEWER_PARSE_BAD);
}

static void test_out_without_a_file_is_refused(void) {
    const char    *argv[] = { "zlog-viewer", "a.zlog", "--out" };
    viewer_options options;

    CHECK(parse(ARGC(argv), argv, &options) == VIEWER_PARSE_BAD);
}

static void test_an_unknown_option_is_refused(void) {
    const char    *argv[] = { "zlog-viewer", "a.zlog", "--to", "o.txt" };
    viewer_options options;

    CHECK(parse(ARGC(argv), argv, &options) == VIEWER_PARSE_BAD);
}

static void test_a_second_path_is_refused(void) {
    const char    *argv[] = { "zlog-viewer", "a.zlog", "b.zlog" };
    viewer_options options;

    CHECK(parse(ARGC(argv), argv, &options) == VIEWER_PARSE_BAD);
}

static void test_help_flags_ask_for_help(void) {
    const char    *long_flag[]  = { "zlog-viewer", "--help" };
    const char    *short_flag[] = { "zlog-viewer", "-h" };
    viewer_options options;

    CHECK(parse(ARGC(long_flag), long_flag, &options) == VIEWER_PARSE_HELP);
    CHECK(parse(ARGC(short_flag), short_flag, &options) == VIEWER_PARSE_HELP);
}

static void test_results_map_to_exit_codes(void) {
    CHECK(viewer_exit_code(MEMVIEW_OK) == EXIT_OK);
    CHECK(viewer_exit_code(MEMVIEW_ERR_OPEN) == EXIT_USAGE);
    CHECK(viewer_exit_code(MEMVIEW_ERR_WRITE) == EXIT_USAGE);
    CHECK(viewer_exit_code(MEMVIEW_ERR_IO) == EXIT_USAGE);
    CHECK(viewer_exit_code(MEMVIEW_ERR_DAMAGED) == EXIT_DAMAGED);
}

int main(void) {
    test_a_path_alone_prints_to_the_console();
    test_out_keeps_the_out_path();
    test_out_equal_to_the_input_is_refused();
    test_no_arguments_is_refused();
    test_out_without_a_file_is_refused();
    test_an_unknown_option_is_refused();
    test_a_second_path_is_refused();
    test_help_flags_ask_for_help();
    test_results_map_to_exit_codes();

    printf("%d checks, %d failures\n", g_checks, g_failures);

    return g_failures != 0;
}
