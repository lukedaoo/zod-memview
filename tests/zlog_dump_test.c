#include <stdio.h>
#include <string.h>

#define main zlog_viewer_main
#include "../zlog-viewer.c"
#undef main

#define LOG_CAP        4096u
#define OUT_CAP        4096u
#define TICKS_BASE_NS  1000u
#define UTC_BASE_NS    0u
#define FILE_ID        1u
#define AREA_POLICY_ID 17u
#define UNNAMED_POLICY 99u
#define THREAD_ID      0u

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
static unsigned char g_scratch[ZOD_MEMLOG_STREAM_SCRATCH];
static char          g_text[OUT_CAP];

static void write_event(zod_memlog_writer *writer, unsigned long long policy) {
    zod_mem_event event = { 0 };

    event.time_ns       = TICKS_BASE_NS + 5u;
    event.op            = ZOD_MEM_EVENT_ALLOC;
    event.ptr           = 0x1000u;
    event.size          = 32u;
    event.file          = FILE_ID;
    event.line          = 7u;
    event.policy        = policy;

    zod_memlog_write_events(writer, &event, 1);
}

// hello, a file, a thread, a tag, two named policies, then one event per policy id.
static void build_log_and_dump(void) {
    static unsigned char        storage[ZOD_MEMLOG_READER_BUF_SIZE];
    zod_bytes_writer            out    = zod_bytes_writer_of(g_log, sizeof(g_log));
    zod_memlog_writer_policy    policy = zod_memlog_writer_stream(zod_memlog_sink_to_ram(&out));
    zod_memlog_writer           writer;
    zod_bytes_reader            in;
    zod_memlog_transport_source source;
    zod_memlog_reader           reader;
    FILE                       *file = tmpfile();
    size_t                      got;

    zod_memlog_writer_init(&writer, &policy, g_scratch, sizeof(g_scratch));
    zod_memlog_write_hello(&writer, TICKS_BASE_NS, UTC_BASE_NS);
    zod_memlog_write_file_name(&writer, FILE_ID, "mesh.c");
    zod_memlog_write_thread(&writer, THREAD_ID, "main");
    zod_memlog_write_tag(&writer, 0, "GENERAL");
    zod_memlog_write_policy(&writer, ZOD_POLICY_GENERAL, ZOD_POLICY_KIND_GENERAL, "general");
    zod_memlog_write_policy(&writer, AREA_POLICY_ID, ZOD_POLICY_KIND_AREA, "audio");
    write_event(&writer, ZOD_POLICY_GENERAL);
    write_event(&writer, AREA_POLICY_ID);
    write_event(&writer, UNNAMED_POLICY);
    zod_memlog_flush(&writer);

    in     = zod_bytes_reader_of(g_log, out.len);
    source = zod_memlog_source_from_ram(&in);
    zod_memlog_reader_init(&reader, &source, storage, sizeof(storage));

    CHECK(dump_log(&reader, file) == EXIT_OK);
    rewind(file);
    got         = fread(g_text, 1, sizeof(g_text) - 1, file);
    g_text[got] = '\0';
    fclose(file);
}

static void test_file_names_list_as_file(void) {
    CHECK(strstr(g_text, "FILE    id=1 \"mesh.c\"\n") != NULL);
    CHECK(strstr(g_text, "STRING") == NULL);
}

static void test_policies_list_with_kind_and_name(void) {
    CHECK(strstr(g_text, "POLICY  id=0 kind=general \"general\"\n") != NULL);
    CHECK(strstr(g_text, "POLICY  id=17 kind=area \"audio\"\n") != NULL);
}

static void test_events_show_the_policy_name(void) {
    CHECK(strstr(g_text, "mesh.c:7 tag=GENERAL policy=general\n") != NULL);
    CHECK(strstr(g_text, "mesh.c:7 tag=GENERAL policy=audio\n") != NULL);
}

static void test_an_unnamed_policy_shows_its_id(void) {
    CHECK(strstr(g_text, "mesh.c:7 tag=GENERAL policy=#99\n") != NULL);
}

int main(void) {
    build_log_and_dump();

    test_file_names_list_as_file();
    test_policies_list_with_kind_and_name();
    test_events_show_the_policy_name();
    test_an_unnamed_policy_shows_its_id();

    printf("%d checks, %d failures\n", g_checks, g_failures);

    return g_failures != 0;
}
