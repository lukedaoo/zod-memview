// tcp_server: init, start, stop, and the client limit.
#include "tcp_test_util.h"

static tcp_server g_second;

static void test_init_null_server_is_refused(void) {
    tcp_server_config config = test_config();

    CHECK(tcp_server_init(NULL, &config) == TCP_SERVER_ERR_ARG);
}

static void test_init_null_config_is_refused(void) {
    CHECK(tcp_server_init(&g_server, NULL) == TCP_SERVER_ERR_ARG);
}

static void test_init_without_a_message_callback_is_refused(void) {
    tcp_server_config config = test_config();

    config.on_message        = NULL;
    CHECK(tcp_server_init(&g_server, &config) == TCP_SERVER_ERR_ARG);
}

static void test_init_zero_clients_is_refused(void) {
    tcp_server_config config = test_config();

    config.max_clients       = 0;
    CHECK(tcp_server_init(&g_server, &config) == TCP_SERVER_ERR_ARG);
}

static void test_init_too_many_clients_is_refused(void) {
    tcp_server_config config = test_config();

    config.max_clients       = TCP_SERVER_MAX_CLIENTS + 1u;
    CHECK(tcp_server_init(&g_server, &config) == TCP_SERVER_ERR_ARG);
}

static void test_default_config_allows_the_compile_time_limit(void) {
    tcp_server_config config = tcp_server_config_default();

    CHECK(config.max_clients == TCP_SERVER_MAX_CLIENTS);
}

static void test_a_new_server_is_stopped(void) {
    tcp_server_config config = test_config();

    tcp_server_init(&g_server, &config);
    CHECK(tcp_server_state_of(&g_server) == TCP_SERVER_STOPPED);
}

static void test_start_before_init_is_refused(void) {
    static tcp_server blank;

    memset(&blank, 0, sizeof(blank));
    CHECK(tcp_server_start(&blank) == TCP_SERVER_ERR_STATE);
}

static void test_start_listens_on_a_free_port(void) {
    CHECK(start_server());
    CHECK(tcp_server_state_of(&g_server) == TCP_SERVER_LISTENING);
    CHECK(tcp_server_port(&g_server) != 0);
    stop_server();
}

static void test_start_twice_is_refused(void) {
    start_server();
    CHECK(tcp_server_start(&g_server) == TCP_SERVER_ERR_STATE);
    stop_server();
}

static void test_stop_returns_to_stopped(void) {
    start_server();
    CHECK(tcp_server_stop(&g_server) == TCP_SERVER_OK);
    CHECK(tcp_server_state_of(&g_server) == TCP_SERVER_STOPPED);
}

static void test_stop_twice_is_harmless(void) {
    start_server();
    tcp_server_stop(&g_server);
    CHECK(tcp_server_stop(&g_server) == TCP_SERVER_OK);
}

static void test_a_stopped_server_starts_again(void) {
    start_server();
    tcp_server_stop(&g_server);
    CHECK(tcp_server_start(&g_server) == TCP_SERVER_OK);
    stop_server();
}

static void test_a_busy_port_is_a_bind_error(void) {
    tcp_server_config config = test_config();

    start_server();
    config.port = tcp_server_port(&g_server);
    tcp_server_init(&g_second, &config);
    CHECK(tcp_server_start(&g_second) == TCP_SERVER_ERR_BIND);
    CHECK(tcp_server_state_of(&g_second) == TCP_SERVER_STOPPED);
    stop_server();
}

static void test_stop_with_a_client_connected_joins(void) {
    zod_net_socket client;

    start_server();
    client_open(&client);
    wait_event(TCP_CLIENT_CONNECTED, 1);

    CHECK(tcp_server_stop(&g_server) == TCP_SERVER_OK);
    CHECK(tcp_server_state_of(&g_server) == TCP_SERVER_STOPPED);
    client_close(&client);
}

static void test_connect_fires_connected(void) {
    zod_net_socket client;

    start_server();
    client_open(&client);
    CHECK(wait_event(TCP_CLIENT_CONNECTED, 1));
    client_close(&client);
    stop_server();
}

static void test_client_count_follows_connect_and_close(void) {
    zod_net_socket client;

    start_server();
    CHECK(tcp_server_client_count(&g_server) == 0);
    client_open(&client);
    wait_event(TCP_CLIENT_CONNECTED, 1);
    CHECK(tcp_server_client_count(&g_server) == 1);

    client_close(&client);
    wait_event(TCP_CLIENT_CLOSED, 1);
    zod_thread_sleep_ms(WAIT_STEP_MS * 20u);
    CHECK(tcp_server_client_count(&g_server) == 0);
    stop_server();
}

static void connect_all(zod_net_socket *clients, unsigned int count) {
    unsigned int index;

    for (index = 0; index < count; index++) {
        client_open(&clients[index]);
        wait_event(TCP_CLIENT_CONNECTED, index + 1u);
    }
}

static void test_a_client_over_the_limit_is_refused(void) {
    zod_net_socket clients[TCP_SERVER_MAX_CLIENTS + 1u];

    start_server();
    connect_all(clients, TCP_SERVER_MAX_CLIENTS);
    client_open(&clients[TCP_SERVER_MAX_CLIENTS]);

    CHECK(wait_event(TCP_CLIENT_REFUSED, 1));
    CHECK(seen_events(TCP_CLIENT_CONNECTED) == TCP_SERVER_MAX_CLIENTS);
    CHECK(tcp_server_client_count(&g_server) == TCP_SERVER_MAX_CLIENTS);
    stop_server();
    for (unsigned int index = 0; index <= TCP_SERVER_MAX_CLIENTS; index++) {
        client_close(&clients[index]);
    }
}

static void test_config_can_lower_the_client_limit(void) {
    tcp_server_config config = test_config();
    zod_net_socket    clients[2];

    config.max_clients = 1;
    start_with(&g_server, &config);
    connect_all(clients, 1);
    client_open(&clients[1]);

    CHECK(wait_event(TCP_CLIENT_REFUSED, 1));
    stop_server();
    client_close(&clients[0]);
    client_close(&clients[1]);
}

static void test_a_freed_slot_takes_a_new_client(void) {
    zod_net_socket clients[TCP_SERVER_MAX_CLIENTS];
    zod_net_socket late;

    start_server();
    connect_all(clients, TCP_SERVER_MAX_CLIENTS);
    client_close(&clients[0]);
    wait_event(TCP_CLIENT_CLOSED, 1);

    client_open(&late);
    CHECK(wait_event(TCP_CLIENT_CONNECTED, TCP_SERVER_MAX_CLIENTS + 1u));
    CHECK(seen_events(TCP_CLIENT_REFUSED) == 0);
    stop_server();
    client_close(&late);
    for (unsigned int index = 1; index < TCP_SERVER_MAX_CLIENTS; index++) {
        client_close(&clients[index]);
    }
}

static void test_event_names_are_upper_case_words(void) {
    CHECK(strcmp(tcp_client_event_name(TCP_CLIENT_CONNECTED), "CONNECTED") == 0);
    CHECK(strcmp(tcp_client_event_name(TCP_CLIENT_CLOSED), "CLOSED") == 0);
    CHECK(strcmp(tcp_client_event_name(TCP_CLIENT_CUT), "CUT") == 0);
    CHECK(strcmp(tcp_client_event_name(TCP_CLIENT_DAMAGED), "DAMAGED") == 0);
    CHECK(strcmp(tcp_client_event_name(TCP_CLIENT_REFUSED), "REFUSED") == 0);
}

int main(void) {
    test_init_null_server_is_refused();
    test_init_null_config_is_refused();
    test_init_without_a_message_callback_is_refused();
    test_init_zero_clients_is_refused();
    test_init_too_many_clients_is_refused();
    test_default_config_allows_the_compile_time_limit();
    test_a_new_server_is_stopped();
    test_start_before_init_is_refused();
    test_start_listens_on_a_free_port();
    test_start_twice_is_refused();
    test_stop_returns_to_stopped();
    test_stop_twice_is_harmless();
    test_a_stopped_server_starts_again();
    test_a_busy_port_is_a_bind_error();
    test_stop_with_a_client_connected_joins();
    test_connect_fires_connected();
    test_client_count_follows_connect_and_close();
    test_a_client_over_the_limit_is_refused();
    test_config_can_lower_the_client_limit();
    test_a_freed_slot_takes_a_new_client();
    test_event_names_are_upper_case_words();

    printf("%d checks, %d failures\n", g_checks, g_failures);

    return g_failures ? 1 : 0;
}
