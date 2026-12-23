// tcp_server: what a client's bytes turn into.
#include "tcp_test_util.h"

static void send_with_socket_writer(zod_net_socket *client) {
    static unsigned char       scratch[ZOD_MEMTRACK_STREAM_SCRATCH];
    static unsigned char       staging[ZOD_MEMTRACK_STREAM_SCRATCH];
    zod_memtrack_socket_cfg    cfg = { ZOD_MEMTRACK_SOCKET_TCP, client, NULL, staging,
                                       sizeof(staging) };
    zod_memtrack_socket        state;
    zod_memtrack_writer_policy policy;
    zod_memtrack_writer        writer;

    zod_memtrack_socket_init(&state, &cfg);
    policy = zod_memtrack_writer_stream(zod_memtrack_sink_to_socket(&state));
    zod_memtrack_writer_init(&writer, &policy, scratch, sizeof(scratch));
    zod_memtrack_write_hello(&writer, 1000u, 0u);
    zod_memtrack_write_file_name(&writer, FILE_ID, "a.c");
    write_events(&writer);
}

static void test_messages_arrive_in_order(void) {
    zod_net_socket client;

    start_server();
    client_open(&client);
    send_with_socket_writer(&client);

    CHECK(wait_messages(LOG_MESSAGES));
    CHECK(g_tally.types[0] == ZOD_MEMTRACK_MSG_HELLO);
    CHECK(g_tally.types[1] == ZOD_MEMTRACK_MSG_FILE_NAME);
    CHECK(g_tally.types[2] == ZOD_MEMTRACK_MSG_EVENT);
    client_close(&client);
    stop_server();
}

static void test_a_log_in_one_send_arrives_whole(void) {
    zod_net_socket client;

    start_server();
    client_open(&client);
    client_send_log(&client, 0);

    CHECK(wait_messages(LOG_MESSAGES));
    CHECK(seen_messages() == LOG_MESSAGES);
    client_close(&client);
    stop_server();
}

static void test_a_log_sent_in_single_bytes_arrives_whole(void) {
    unsigned char  log[LOG_CAP];
    size_t         len = build_log(log, sizeof(log));
    zod_net_socket client;

    start_server();
    client_open(&client);
    for (size_t at = 0; at < len; at++) {
        client_send(&client, log + at, 1);
    }

    CHECK(wait_messages(LOG_MESSAGES));
    CHECK(seen_messages() == LOG_MESSAGES);
    client_close(&client);
    stop_server();
}

static void test_close_after_a_whole_log_fires_closed(void) {
    zod_net_socket client;

    start_server();
    client_open(&client);
    client_send_log(&client, 0);
    wait_messages(LOG_MESSAGES);
    client_close(&client);

    CHECK(wait_event(TCP_CLIENT_CLOSED, 1));
    CHECK(seen_events(TCP_CLIENT_CUT) == 0);
    CHECK(seen_events(TCP_CLIENT_DAMAGED) == 0);
    stop_server();
}

static void test_close_before_any_byte_fires_closed(void) {
    zod_net_socket client;

    start_server();
    client_open(&client);
    wait_event(TCP_CLIENT_CONNECTED, 1);
    client_close(&client);

    CHECK(wait_event(TCP_CLIENT_CLOSED, 1));
    CHECK(seen_messages() == 0);
    stop_server();
}

static void test_close_inside_a_message_fires_cut(void) {
    zod_net_socket client;

    start_server();
    client_open(&client);
    client_send_log(&client, JUNK_CUT_BYTES);
    client_close(&client);

    CHECK(wait_event(TCP_CLIENT_CUT, 1));
    CHECK(seen_events(TCP_CLIENT_CLOSED) == 0);
    stop_server();
}

static void test_a_cut_log_delivers_the_messages_before_the_cut(void) {
    zod_net_socket client;

    start_server();
    client_open(&client);
    client_send_log(&client, JUNK_CUT_BYTES);
    client_close(&client);
    wait_event(TCP_CLIENT_CUT, 1);

    CHECK(seen_messages() == LOG_MESSAGES - 1u);
    stop_server();
}

static void test_junk_bytes_fire_damaged(void) {
    static const char junk[] = "this is not a zlog stream, just some text";
    zod_net_socket    client;

    start_server();
    client_open(&client);
    client_send(&client, junk, sizeof(junk));

    CHECK(wait_event(TCP_CLIENT_DAMAGED, 1));
    CHECK(seen_messages() == 0);
    client_close(&client);
    stop_server();
}

static void test_a_damaged_client_is_dropped_from_the_count(void) {
    static const char junk[] = "this is not a zlog stream, just some text";
    zod_net_socket    client;

    start_server();
    client_open(&client);
    client_send(&client, junk, sizeof(junk));
    wait_event(TCP_CLIENT_DAMAGED, 1);
    zod_thread_sleep_ms(WAIT_STEP_MS * 20u);

    CHECK(tcp_server_client_count(&g_server) == 0);
    client_close(&client);
    stop_server();
}

static void test_the_server_serves_a_client_after_a_damaged_one(void) {
    static const char junk[] = "this is not a zlog stream, just some text";
    zod_net_socket    bad;
    zod_net_socket    good;

    start_server();
    client_open(&bad);
    client_send(&bad, junk, sizeof(junk));
    wait_event(TCP_CLIENT_DAMAGED, 1);

    client_open(&good);
    client_send_log(&good, 0);
    CHECK(wait_messages(LOG_MESSAGES));
    client_close(&bad);
    client_close(&good);
    stop_server();
}

static void test_two_clients_get_their_own_client_id(void) {
    zod_net_socket first;
    zod_net_socket second;

    start_server();
    client_open(&first);
    wait_event(TCP_CLIENT_CONNECTED, 1);
    client_open(&second);
    wait_event(TCP_CLIENT_CONNECTED, 2);
    client_send_log(&first, 0);
    client_send_log(&second, 0);

    CHECK(wait_for(&g_tally.per_client[0], LOG_MESSAGES));
    CHECK(wait_for(&g_tally.per_client[1], LOG_MESSAGES));
    CHECK(seen_from(0) == LOG_MESSAGES);
    CHECK(seen_from(1) == LOG_MESSAGES);
    client_close(&first);
    client_close(&second);
    stop_server();
}

static void test_a_client_that_reconnects_starts_a_new_stream(void) {
    zod_net_socket first;
    zod_net_socket second;

    start_server();
    client_open(&first);
    client_send_log(&first, 0);
    wait_messages(LOG_MESSAGES);
    client_close(&first);
    wait_event(TCP_CLIENT_CLOSED, 1);

    client_open(&second);
    client_send_log(&second, 0);

    CHECK(wait_messages(LOG_MESSAGES * 2u));
    CHECK(seen_events(TCP_CLIENT_DAMAGED) == 0);
    client_close(&second);
    stop_server();
}

static void test_no_message_arrives_after_stop(void) {
    zod_net_socket client;
    unsigned int   before;

    start_server();
    client_open(&client);
    client_send_log(&client, 0);
    wait_messages(LOG_MESSAGES);
    stop_server();
    before = seen_messages();

    client_send_log(&client, 0);
    zod_thread_sleep_ms(WAIT_STEP_MS * 20u);
    CHECK(seen_messages() == before);
    client_close(&client);
}

int main(void) {
    test_messages_arrive_in_order();
    test_a_log_in_one_send_arrives_whole();
    test_a_log_sent_in_single_bytes_arrives_whole();
    test_close_after_a_whole_log_fires_closed();
    test_close_before_any_byte_fires_closed();
    test_close_inside_a_message_fires_cut();
    test_a_cut_log_delivers_the_messages_before_the_cut();
    test_junk_bytes_fire_damaged();
    test_a_damaged_client_is_dropped_from_the_count();
    test_the_server_serves_a_client_after_a_damaged_one();
    test_two_clients_get_their_own_client_id();
    test_a_client_that_reconnects_starts_a_new_stream();
    test_no_message_arrives_after_stop();

    printf("%d checks, %d failures\n", g_checks, g_failures);

    return g_failures ? 1 : 0;
}
