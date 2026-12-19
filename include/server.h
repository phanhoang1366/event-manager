#ifndef SERVER_H
#define SERVER_H

#include <pthread.h>
#include <sys/socket.h>

#include "session.h"

typedef struct Server Server;

/* Per-client thread state */

typedef struct {
    Server *server;

    pthread_t thread;

    int socketFd;

    struct sockaddr_storage address;

    bool occupied;
    bool finished;
} Client;

/* Shared server state */

typedef struct Server {
    Database *db;

    int listenFd;

    uint16_t port;

    Client clients[MAX_CLIENTS];

    size_t clientCount;

    pthread_mutex_t mutex;

    bool stopping;
} Server;

/* Lifecycle */

Result initServer(
    Server *server,
    Database *db,
    uint16_t port
);

Result runServer(
    Server *server
);

void stopServer(
    Server *server
);

void freeServer(
    Server *server
);

/* Client management */

Result acceptClient(
    Server *server
);

void reapFinishedClients(
    Server *server
);

/* pthread entry point */

void *clientThread(
    void *arg
);

/* Async-signal-safe handler for SIGINT/SIGTERM, install via sigaction() */

void serverHandleStopSignal(
    int signal
);

#endif
