// TCP server for memlog streams: one thread per client, each message goes to a callback.
//
//   tcp_server_config config = tcp_server_config_default();
//   config.port       = 7792;
//   config.on_message = on_message;
//   config.on_client  = on_client;               // optional
//   tcp_server_init(&server, &config);           // copies config. ctx is borrowed
//   tcp_server_start(&server);
//   ...
//   tcp_server_stop(&server);                    // joins every thread
//
// Callbacks:
//  - msg, and every pointer inside it, is valid only during the call: copy what you keep.
//  - Calls for one client are serialized and in stream order.
//  - Calls for different clients run in parallel on different threads.
//  - REFUSED comes from the accept thread with client TCP_SERVER_NO_SLOT.
//
// The server listens on every interface (corelib binds INADDR_ANY).
// A tcp_server is about 200 KiB: keep it static or on the heap.
#ifndef TCP_SERVER_H
#define TCP_SERVER_H

#include "zod.h"

#define TCP_SERVER_MAX_CLIENTS   3u
#define TCP_SERVER_NO_SLOT       0xFFFFFFFFu
#define TCP_SERVER_DEFAULT_PORT  7792u
#define TCP_SERVER_THREAD_NAME   "tcp_client_%u"
#define TCP_SERVER_ACCEPT_NAME   "tcp_accept"
#define TCP_SERVER_NAME_CAP      16u
#define TCP_SERVER_ATOMIC_MINUS1 0xFFFFFFFFu

typedef enum tcp_server_result {
    TCP_SERVER_OK = 0,
    TCP_SERVER_ERR_ARG,
    TCP_SERVER_ERR_STATE,
    TCP_SERVER_ERR_BIND,
    TCP_SERVER_ERR_THREAD,
} tcp_server_result;

typedef enum tcp_server_state {
    TCP_SERVER_STOPPED,
    TCP_SERVER_LISTENING,
    TCP_SERVER_STOPPING,
} tcp_server_state;

typedef enum tcp_client_event {
    TCP_CLIENT_CONNECTED,
    TCP_CLIENT_CLOSED,   // the client closed after a whole message, or the server stopped
    TCP_CLIENT_CUT,      // the stream ended inside a message, or a read failed
    TCP_CLIENT_DAMAGED,  // bytes that are not a memlog stream
    TCP_CLIENT_REFUSED,  // no free slot
    TCP_CLIENT_EVENT_COUNT,
} tcp_client_event;

typedef void (*tcp_message_fn)(void *ctx, unsigned int client, zod_memlog_type type,
                               const zod_memlog_msg *msg);
typedef void (*tcp_client_fn)(void *ctx, unsigned int client, tcp_client_event event);

typedef struct tcp_server_config {
    unsigned short port;         // 0: pick a free one, read it with tcp_server_port
    unsigned int   max_clients;  // 1 to TCP_SERVER_MAX_CLIENTS
    tcp_message_fn on_message;   // required
    tcp_client_fn  on_client;    // optional
    void          *ctx;          // passed to both callbacks. Borrowed
} tcp_server_config;

typedef enum tcp_slot_state {
    TCP_SLOT_FREE,
    TCP_SLOT_RUNNING,
    TCP_SLOT_DONE,  // the thread has finished its work, waiting to be joined
} tcp_slot_state;

struct tcp_server;

typedef struct tcp_client_slot {
    struct tcp_server *server;
    unsigned int       index;
    zod_atomic_u32     state;  // tcp_slot_state
    char               thread_name[TCP_SERVER_NAME_CAP];
    zod_thread         thread;
    zod_net_socket     socket;
    zod_memlog_socket  transport;
    zod_memlog_reader  reader;
    unsigned char      buffer[ZOD_MEMLOG_READER_BUF_SIZE];
} tcp_client_slot;

typedef struct tcp_server {
    unsigned int      initialized;
    tcp_server_config config;
    unsigned short    bound_port;
    zod_atomic_u32    state;  // tcp_server_state
    zod_atomic_u32    stop_requested;
    zod_atomic_u32    client_count;
    zod_net_socket    listener;
    zod_net_socket    pending;
    zod_thread        accept_thread;
    tcp_client_slot   slots[TCP_SERVER_MAX_CLIENTS];
} tcp_server;

#ifdef __cplusplus
extern "C" {
#endif

tcp_server_config tcp_server_config_default(void);
tcp_server_result tcp_server_init(tcp_server *server, const tcp_server_config *config);
tcp_server_result tcp_server_start(tcp_server *server);
tcp_server_result tcp_server_stop(tcp_server *server);
tcp_server_state  tcp_server_state_of(const tcp_server *server);
unsigned short    tcp_server_port(const tcp_server *server);
unsigned int      tcp_server_client_count(const tcp_server *server);

#ifdef __cplusplus
}
#endif

static inline const char *tcp_client_event_name(tcp_client_event event) {
    static const char *const names[TCP_CLIENT_EVENT_COUNT] = { "CONNECTED", "CLOSED", "CUT",
                                                               "DAMAGED", "REFUSED" };

    return event < TCP_CLIENT_EVENT_COUNT ? names[event] : "UNKNOWN";
}

#endif
