#include <stdio.h>
#include <string.h>

#define ZLOG_TEXT_IMPLEMENTATION
#include "../lib/zlog_text.h"

#define LOG_CAP        4096u
#define OUT_CAP        8192u
#define TICKS_BASE_NS  1000u
#define UTC_BASE_NS    0u
#define FILE_ID        1u
#define AREA_POLICY_ID 17u
#define UNNAMED_POLICY 99u
#define THREAD_ID      0u
#define CUT_BYTES      30u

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

static unsigned char g_log[LOG_CAP];
static size_t        g_log_len;
static unsigned char g_scratch[ZOD_MEMTRACK_STREAM_SCRATCH];
static char          g_text[OUT_CAP];

static void write_event(zod_memtrack_writer *writer, unsigned long long policy) {
    zod_mem_event event = { 0 };

    event.time_ns       = TICKS_BASE_NS + 5u;
    event.op            = ZOD_MEM_EVENT_ALLOC;
    event.ptr           = 0x1000u;
    event.size          = 32u;
    event.file          = FILE_ID;
    event.line          = 7u;
    event.policy        = policy;

    zod_memtrack_write_events(writer, &event, 1);
}

// hello, a file, a thread, a tag, two named policies, then one event per policy id.
static void build_log(void) {
    zod_bytes_writer           out    = zod_bytes_writer_of(g_log, sizeof(g_log));
    zod_memtrack_writer_policy policy = zod_memtrack_writer_stream(zod_memtrack_sink_to_ram(&out));
    zod_memtrack_writer        writer;

    zod_memtrack_writer_init(&writer, &policy, g_scratch, sizeof(g_scratch));
    zod_memtrack_write_hello(&writer, TICKS_BASE_NS, UTC_BASE_NS);
    zod_memtrack_write_file_name(&writer, FILE_ID, "mesh.c");
    zod_memtrack_write_thread(&writer, THREAD_ID, "main");
    zod_memtrack_write_tag(&writer, 0, "GENERAL");
    zod_memtrack_write_policy(&writer, ZOD_POLICY_GENERAL, ZOD_POLICY_KIND_GENERAL, "general");
    zod_memtrack_write_policy(&writer, AREA_POLICY_ID, ZOD_POLICY_KIND_AREA, "audio");
    write_event(&writer, ZOD_POLICY_GENERAL);
    write_event(&writer, AREA_POLICY_ID);
    write_event(&writer, UNNAMED_POLICY);
    zod_memtrack_flush(&writer);

    g_log_len = out.len;
}

static zlog_text_result dump(zlog_text *state, const unsigned char *bytes, size_t len) {
    static unsigned char          storage[ZOD_MEMTRACK_READER_BUF_SIZE];
    zod_bytes_reader              in     = zod_bytes_reader_of(bytes, len);
    zod_memtrack_transport_source source = zod_memtrack_source_from_ram(&in);
    zod_memtrack_reader           reader;
    FILE                         *file = tmpfile();
    size_t                        got;
    zlog_text_result              result;

    zod_memtrack_reader_init(&reader, &source, storage, sizeof(storage));
    zlog_text_init(state, file);
    result = zlog_text_dump(state, &reader);

    rewind(file);
    got         = fread(g_text, 1, sizeof(g_text) - 1, file);
    g_text[got] = '\0';
    fclose(file);

    return result;
}

static void test_dump_of_a_good_log_is_ok(void) {
    zlog_text state;

    CHECK(dump(&state, g_log, g_log_len) == ZLOG_TEXT_OK);
}

static void test_file_names_list_as_file(void) {
    zlog_text state;

    dump(&state, g_log, g_log_len);
    CHECK(strstr(g_text, "FILE    id=1 \"mesh.c\"\n") != NULL);
    CHECK(strstr(g_text, "STRING") == NULL);
}

static void test_policies_list_with_kind_and_name(void) {
    zlog_text state;

    dump(&state, g_log, g_log_len);
    CHECK(strstr(g_text, "POLICY  id=0 kind=general \"general\"\n") != NULL);
    CHECK(strstr(g_text, "POLICY  id=17 kind=area \"audio\"\n") != NULL);
}

static void test_events_show_the_policy_name(void) {
    zlog_text state;

    dump(&state, g_log, g_log_len);
    CHECK(strstr(g_text, "mesh.c:7 tag=GENERAL policy=general\n") != NULL);
    CHECK(strstr(g_text, "mesh.c:7 tag=GENERAL policy=audio\n") != NULL);
}

static void test_an_unnamed_policy_shows_its_id(void) {
    zlog_text state;

    dump(&state, g_log, g_log_len);
    CHECK(strstr(g_text, "mesh.c:7 tag=GENERAL policy=#99\n") != NULL);
}

static void test_bad_magic_is_damaged(void) {
    static const unsigned char junk[] = "not a zlog file at all, just text";
    zlog_text                  state;

    CHECK(dump(&state, junk, sizeof(junk)) == ZLOG_TEXT_DAMAGED);
    CHECK(strstr(g_text, "ERROR   damaged log at message 1") != NULL);
    CHECK(zlog_text_damage_at(&state) == 1);
}

static void test_a_cut_log_says_truncated_and_is_ok(void) {
    zlog_text state;

    CHECK(dump(&state, g_log, g_log_len - CUT_BYTES) == ZLOG_TEXT_OK);
    CHECK(strstr(g_text, "# truncated: log ends inside a message\n") != NULL);
}

static void test_an_empty_log_is_ok_and_prints_nothing(void) {
    zlog_text state;

    CHECK(dump(&state, g_log, 0) == ZLOG_TEXT_OK);
    CHECK(g_text[0] == '\0');
}

// A second client has its own names: it must not see the first client's file.
static void test_each_state_keeps_its_own_names(void) {
    static zlog_text first;
    static zlog_text second;
    zod_memtrack_msg message = { 0 };
    FILE            *file    = tmpfile();
    size_t           got;

    zlog_text_init(&first, file);
    zlog_text_init(&second, file);

    message.text.id     = FILE_ID;
    message.text.text   = "mesh.c";
    message.text.length = 6;
    zlog_text_message(&first, ZOD_MEMTRACK_MSG_FILE_NAME, &message);
    rewind(file);
    got         = fread(g_text, 1, sizeof(g_text) - 1, file);
    g_text[got] = '\0';
    fclose(file);

    CHECK(strstr(g_text, "FILE    id=1 \"mesh.c\"\n") != NULL);
    CHECK(strcmp(zlog_text_file(&first, FILE_ID).text, "mesh.c") == 0);
    CHECK(strcmp(zlog_text_file(&second, FILE_ID).text, "file#1") == 0);
}

int main(void) {
    build_log();

    test_dump_of_a_good_log_is_ok();
    test_file_names_list_as_file();
    test_policies_list_with_kind_and_name();
    test_events_show_the_policy_name();
    test_an_unnamed_policy_shows_its_id();
    test_bad_magic_is_damaged();
    test_a_cut_log_says_truncated_and_is_ok();
    test_an_empty_log_is_ok_and_prints_nothing();
    test_each_state_keeps_its_own_names();

    printf("%d checks, %d failures\n", g_checks, g_failures);

    return g_failures != 0;
}
