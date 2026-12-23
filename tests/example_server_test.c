// example-server: client messages and events become text on a stream.
#define main example_server_main
#include "../tools/example-server.c"
#undef main

#include "../memview/memview_config.c"
#include "../memview/memview_server.c"
#include "../server/tcp_server.c"

#include <stdio.h>
#include <string.h>

#define LOG_CAP       2048u
#define OUT_CAP       8192u
#define FILE_ID       1u
#define ABSENT_CLIENT TCP_SERVER_NO_SLOT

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

typedef enum log_kind {
    LOG_WITH_FILE_NAME,
    LOG_WITHOUT_FILE_NAME,
} log_kind;

static memview_server_hooks g_config;
static FILE             *g_out;
static char              g_text[OUT_CAP];

static void begin(void) {
    g_out = tmpfile();
    memset(&g_config, 0, sizeof(g_config));
    example_server_hooks(&g_config, g_out);
}

static const char *text_so_far(void) {
    size_t got;

    fflush(g_out);
    rewind(g_out);
    got         = fread(g_text, 1, sizeof(g_text) - 1, g_out);
    g_text[got] = '\0';
    fseek(g_out, 0, SEEK_END);

    return g_text;
}

static size_t build_log(unsigned char *out, size_t cap, log_kind kind) {
    static unsigned char       scratch[ZOD_MEMTRACK_STREAM_SCRATCH];
    zod_bytes_writer         bytes  = zod_bytes_writer_of(out, cap);
    zod_memtrack_writer_policy policy =
        zod_memtrack_writer_stream(zod_memtrack_sink_to_ram(&bytes));
    zod_memtrack_writer      writer;
    zod_mem_event            event = { 0 };

    zod_memtrack_writer_init(&writer, &policy, scratch, sizeof(scratch));
    zod_memtrack_write_hello(&writer, 1000u, 0u);
    if (kind == LOG_WITH_FILE_NAME) {
        zod_memtrack_write_file_name(&writer, FILE_ID, "a.c");
    }
    event.time_ns = 1005u;
    event.op      = ZOD_MEM_EVENT_ALLOC;
    event.ptr     = 0x1000u;
    event.size    = 32u;
    event.file    = FILE_ID;
    event.line    = 7u;
    zod_memtrack_write_events(&writer, &event, 1);
    zod_memtrack_flush(&writer);

    return bytes.len;
}

// What the server does for one client: every message of the log goes to on_message.
static void feed(unsigned int client, log_kind kind) {
    static unsigned char          storage[ZOD_MEMTRACK_READER_BUF_SIZE];
    unsigned char               log[LOG_CAP];
    size_t                      len    = build_log(log, sizeof(log), kind);
    zod_bytes_reader            in     = zod_bytes_reader_of(log, len);
    zod_memtrack_transport_source source = zod_memtrack_source_from_ram(&in);
    zod_memtrack_reader           reader;
    zod_memtrack_msg_type         type;
    zod_memtrack_msg              msg;

    zod_memtrack_reader_init(&reader, &source, storage, sizeof(storage));
    while (zod_memtrack_next(&reader, &type, &msg) == ZOD_MEMTRACK_OK) {
        g_config.on_message(g_config.ctx, client, type, &msg);
    }
}

static void tell(unsigned int client, tcp_client_event event) {
    g_config.on_client(g_config.ctx, client, event);
}

static size_t count_of(const char *haystack, const char *needle) {
    size_t count = 0;

    for (const char *at = strstr(haystack, needle); at; at = strstr(at + 1, needle)) {
        count++;
    }

    return count;
}

static void test_config_sets_both_callbacks_and_a_context(void) {
    begin();
    CHECK(g_config.on_message != NULL);
    CHECK(g_config.on_client != NULL);
    CHECK(g_config.ctx != NULL);
}

static void test_a_message_prints_as_text(void) {
    begin();
    feed(0, LOG_WITH_FILE_NAME);

    CHECK(strstr(text_so_far(), "FILE    id=1 \"a.c\"\n") != NULL);
    CHECK(strstr(text_so_far(), "a.c:7") != NULL);
}

static void test_the_first_message_prints_a_client_header(void) {
    begin();
    feed(0, LOG_WITH_FILE_NAME);

    CHECK(strncmp(text_so_far(), "# client 0\n", 11) == 0);
}

static void test_one_client_prints_its_header_once(void) {
    begin();
    feed(0, LOG_WITH_FILE_NAME);

    CHECK(count_of(text_so_far(), "# client 0\n") == 1);
}

static void test_a_second_client_gets_its_own_header(void) {
    begin();
    feed(0, LOG_WITH_FILE_NAME);
    feed(1, LOG_WITH_FILE_NAME);

    CHECK(count_of(text_so_far(), "# client 0\n") == 1);
    CHECK(count_of(text_so_far(), "# client 1\n") == 1);
}

static void test_switching_back_prints_the_header_again(void) {
    begin();
    feed(0, LOG_WITH_FILE_NAME);
    feed(1, LOG_WITH_FILE_NAME);
    feed(0, LOG_WITHOUT_FILE_NAME);

    CHECK(count_of(text_so_far(), "# client 0\n") == 2);
}

static void test_each_client_keeps_its_own_names(void) {
    begin();
    feed(0, LOG_WITH_FILE_NAME);
    feed(1, LOG_WITHOUT_FILE_NAME);

    CHECK(strstr(text_so_far(), "file#1:7") != NULL);
}

static void test_connected_prints_a_line(void) {
    begin();
    tell(0, TCP_CLIENT_CONNECTED);

    CHECK(strcmp(text_so_far(), "# client 0 CONNECTED\n") == 0);
}

static void test_closed_prints_a_line(void) {
    begin();
    tell(2, TCP_CLIENT_CLOSED);

    CHECK(strcmp(text_so_far(), "# client 2 CLOSED\n") == 0);
}

static void test_cut_prints_a_line(void) {
    begin();
    tell(1, TCP_CLIENT_CUT);

    CHECK(strcmp(text_so_far(), "# client 1 CUT\n") == 0);
}

static void test_damaged_prints_a_line(void) {
    begin();
    tell(1, TCP_CLIENT_DAMAGED);

    CHECK(strcmp(text_so_far(), "# client 1 DAMAGED\n") == 0);
}

static void test_refused_prints_a_line_for_a_client_with_no_slot(void) {
    begin();
    tell(ABSENT_CLIENT, TCP_CLIENT_REFUSED);

    CHECK(strcmp(text_so_far(), "# client 4294967295 REFUSED\n") == 0);
}

static void test_an_event_line_names_the_client_so_no_header_follows(void) {
    begin();
    tell(0, TCP_CLIENT_CONNECTED);
    feed(0, LOG_WITH_FILE_NAME);

    CHECK(count_of(text_so_far(), "# client 0\n") == 0);
}

static void test_connected_forgets_the_names_of_that_client(void) {
    begin();
    feed(0, LOG_WITH_FILE_NAME);
    tell(0, TCP_CLIENT_CONNECTED);
    feed(0, LOG_WITHOUT_FILE_NAME);

    CHECK(strstr(text_so_far(), "file#1:7") != NULL);
}

static void test_a_message_from_a_client_with_no_slot_is_ignored(void) {
    begin();
    feed(ABSENT_CLIENT, LOG_WITH_FILE_NAME);

    CHECK(strcmp(text_so_far(), "") == 0);
}

static void test_config_again_starts_clean(void) {
    begin();
    feed(0, LOG_WITH_FILE_NAME);
    begin();
    feed(0, LOG_WITHOUT_FILE_NAME);

    CHECK(strstr(text_so_far(), "file#1:7") != NULL);
    CHECK(strncmp(text_so_far(), "# client 0\n", 11) == 0);
}

int main(void) {
    test_config_sets_both_callbacks_and_a_context();
    test_a_message_prints_as_text();
    test_the_first_message_prints_a_client_header();
    test_one_client_prints_its_header_once();
    test_a_second_client_gets_its_own_header();
    test_switching_back_prints_the_header_again();
    test_each_client_keeps_its_own_names();
    test_connected_prints_a_line();
    test_closed_prints_a_line();
    test_cut_prints_a_line();
    test_damaged_prints_a_line();
    test_refused_prints_a_line_for_a_client_with_no_slot();
    test_an_event_line_names_the_client_so_no_header_follows();
    test_connected_forgets_the_names_of_that_client();
    test_a_message_from_a_client_with_no_slot_is_ignored();
    test_config_again_starts_clean();

    printf("%d checks, %d failures\n", g_checks, g_failures);

    return g_failures ? 1 : 0;
}
