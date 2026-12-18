#include <stdio.h>
#include <string.h>

#include "../memview/memview_dump.c"

#define EXAMPLE_LOG   "misc/dummy/example.zlog"
#define OUT_PATH      "build/memview_dump_test.out.txt"
#define JUNK_PATH     "build/memview_dump_test.junk.zlog"
#define MISSING_PATH  "build/does-not-exist.zlog"
#define BAD_OUT_PATH  "build/no-such-dir/out.txt"
#define EXAMPLE_EVENT_LINES 380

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

static int count_lines_starting(const char *path, const char *prefix) {
    char line[1024];
    int  count = 0;
    FILE *file = fopen(path, "r");

    if (file == NULL) {
        return -1;
    }
    while (fgets(line, sizeof(line), file) != NULL) {
        count += strncmp(line, prefix, strlen(prefix)) == 0;
    }
    fclose(file);

    return count;
}

static void write_junk_file(void) {
    FILE *file = fopen(JUNK_PATH, "wb");

    fputs("this is not a zlog file, just text", file);
    fclose(file);
}

static void test_dump_of_the_example_log_writes_every_event(void) {
    CHECK(memview_dump(EXAMPLE_LOG, OUT_PATH) == MEMVIEW_OK);
    CHECK(count_lines_starting(OUT_PATH, "HELLO") == 1);
    CHECK(count_lines_starting(OUT_PATH, "FILE ") == 1);
    CHECK(count_lines_starting(OUT_PATH, "POLICY") == 1);
    CHECK(count_lines_starting(OUT_PATH, "  +") == EXAMPLE_EVENT_LINES);
}

static void test_a_missing_log_cannot_be_opened(void) {
    CHECK(memview_dump(MISSING_PATH, OUT_PATH) == MEMVIEW_ERR_OPEN);
}

static void test_an_unwritable_out_path_is_a_write_error(void) {
    CHECK(memview_dump(EXAMPLE_LOG, BAD_OUT_PATH) == MEMVIEW_ERR_WRITE);
}

static void test_a_junk_file_is_damaged_and_the_error_is_in_the_output(void) {
    write_junk_file();

    CHECK(memview_dump(JUNK_PATH, OUT_PATH) == MEMVIEW_ERR_DAMAGED);
    CHECK(count_lines_starting(OUT_PATH, "ERROR   damaged log at message 1") == 1);
}

int main(void) {
    test_dump_of_the_example_log_writes_every_event();
    test_a_missing_log_cannot_be_opened();
    test_an_unwritable_out_path_is_a_write_error();
    test_a_junk_file_is_damaged_and_the_error_is_in_the_output();

    printf("%d checks, %d failures\n", g_checks, g_failures);

    return g_failures != 0;
}
