#ifndef TCP_SERVER_H
#define TCP_SERVER_H

typedef struct tcp_server {
} tcp_server;

typedef struct tcp_server_config {
} tcp_server_config;

int tcp_server_init(tcp_server *server, const tcp_server_config *config);
int tcp_server_start(tcp_server *server);
int tcp_server_stop(tcp_server *server);

#ifdef TCP_SERVER_IMPLEMENATION

int tcp_server_init(tcp_server *server, const tcp_server_config *config) {

}

#endif

#endif
