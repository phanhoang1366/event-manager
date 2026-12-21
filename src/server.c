#include "server.h"
#include "config.h"
#include "logger.h"
#include "session.h"

#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <signal.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#define SOCKADDR_IN struct sockaddr_in
#define SOCKADDR struct sockaddr
#define INVALID_SOCKET -1

// Set by the signal handler in main.c, read by runServer()

static volatile sig_atomic_t stopSignal;

void serverHandleStopSignal(int signalNumber) {
    (void)signalNumber;
    stopSignal = 1;
}

Result initServer(Server *server, Database *db, uint16_t port) {
    *server = (Server){0};

    server->db = db;
    server->port = port;

    if (pthread_mutex_init(&server->mutex, NULL) != 0)
        return RESULT_SYSTEM_ERROR;

    int listenFd = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);

    if (listenFd == INVALID_SOCKET) {
        perror("socket");
        pthread_mutex_destroy(&server->mutex);
        return RESULT_SYSTEM_ERROR;
    }

    int option = 1;

    setsockopt(listenFd, SOL_SOCKET, SO_REUSEADDR, &option, sizeof(option));

    SOCKADDR_IN address = {0};

    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_ANY);
    address.sin_port = htons(port);

    if (bind(listenFd, (SOCKADDR *)&address, sizeof(address)) != 0) {
        perror("bind");
        close(listenFd);
        pthread_mutex_destroy(&server->mutex);
        return RESULT_SYSTEM_ERROR;
    }

    if (listen(listenFd, SERVER_BACKLOG) != 0) {
        perror("listen");
        close(listenFd);
        pthread_mutex_destroy(&server->mutex);
        return RESULT_SYSTEM_ERROR;
    }

    server->listenFd = listenFd;
    return RESULT_OK;
}

Result runServer(Server *server) {
    stopSignal = 0;

    while (!server->stopping && !stopSignal) {
        reapFinishedClients(server);

        // Poll with a timeout so a stop signal is noticed even while idle

        struct pollfd descriptor = { .fd = server->listenFd, .events = POLLIN };

        if (poll(&descriptor, 1, 500) > 0)
            acceptClient(server);
    }

    return RESULT_OK;
}

void stopServer(Server *server) {
    pthread_mutex_lock(&server->mutex);

    server->stopping = true;

    // Wakes client threads blocked on read so their sessions can end

    for (size_t i = 0; i < MAX_CLIENTS; i++) {
        if (server->clients[i].occupied)
            shutdown(server->clients[i].socketFd, SHUT_RDWR);
    }

    pthread_mutex_unlock(&server->mutex);
}

void freeServer(Server *server) {
    for (size_t i = 0; i < MAX_CLIENTS; i++) {
        Client *client = &server->clients[i];

        if (client->occupied) {
            pthread_join(client->thread, NULL);
            client->occupied = false;
        }
    }

    close(server->listenFd);
    pthread_mutex_destroy(&server->mutex);
}

static void enableKeepAlive(int fd) {
    int option = 1;

    if (setsockopt(fd, SOL_SOCKET, SO_KEEPALIVE, &option, sizeof(option)) != 0) {
        perror("setsockopt SO_KEEPALIVE");
        return;
    }

#ifdef TCP_KEEPIDLE
    int idle = TCP_KEEPALIVE_IDLE, 
        interval = TCP_KEEPALIVE_INTERVAL, 
        count = TCP_KEEPALIVE_COUNT;

    setsockopt(fd, IPPROTO_TCP, TCP_KEEPIDLE, &idle, sizeof(idle));
    setsockopt(fd, IPPROTO_TCP, TCP_KEEPINTVL, &interval, sizeof(interval));
    setsockopt(fd, IPPROTO_TCP, TCP_KEEPCNT, &count, sizeof(count));
#endif
}

Result acceptClient(Server *server) {
    struct sockaddr_storage address;
    socklen_t length = sizeof(address);

    int clientFd = accept(server->listenFd, (SOCKADDR *)&address, &length);

    if (clientFd == INVALID_SOCKET) {
        if (errno != EINTR && errno != ECONNABORTED)
            perror("accept");
        return RESULT_SYSTEM_ERROR;
    }

    enableKeepAlive(clientFd);

    pthread_mutex_lock(&server->mutex);

    Client *client = NULL;

    for (size_t i = 0; i < MAX_CLIENTS && !client; i++) {
        if (!server->clients[i].occupied)
            client = &server->clients[i];
    }

    if (!client) {
        pthread_mutex_unlock(&server->mutex);

        const char *busy = "Server is full, try again later.\n";

        send(clientFd, busy, strlen(busy), 0);
        close(clientFd);
        return RESULT_OK;
    }

    client->server = server;
    client->socketFd = clientFd;
    client->address = address;
    client->occupied = true;
    client->finished = false;
    server->clientCount++;

    int rc = pthread_create(&client->thread, NULL, clientThread, client);

    if (rc != 0) {
        client->occupied = false;
        server->clientCount--;
        close(clientFd);
    }

    pthread_mutex_unlock(&server->mutex);

    if (rc != 0) {
        perror("pthread_create");
        return RESULT_SYSTEM_ERROR;
    }

    return RESULT_OK;
}

void reapFinishedClients(Server *server) {
    pthread_mutex_lock(&server->mutex);

    for (size_t i = 0; i < MAX_CLIENTS; i++) {
        Client *client = &server->clients[i];

        if (client->occupied && client->finished) {
            pthread_join(client->thread, NULL);
            client->occupied = false;
            server->clientCount--;
        }
    }

    pthread_mutex_unlock(&server->mutex);
}

void *clientThread(void *arg) {
    Client *client = arg;
    Server *server = client->server;

    // Stop signals belong to the main thread, where they interrupt accept()

    sigset_t signals;

    sigemptyset(&signals);
    sigaddset(&signals, SIGINT);
    sigaddset(&signals, SIGTERM);

    pthread_sigmask(SIG_BLOCK, &signals, NULL);

    Session session;

    Result result = initSocketSession(&session, server->db, client->socketFd, &client->address);

    if (result == RESULT_OK) {
        logMessage(LOG_INFO, INVALID_ID, "Client %s:%u connected",
                   session.address, (unsigned)session.port);

        runSession(&session);
        closeSession(&session);

        logMessage(LOG_INFO, INVALID_ID, "Client %s disconnected", session.address);
    } else {
        logMessage(LOG_ERROR, INVALID_ID, "Client session setup failed");
    }

    pthread_mutex_lock(&server->mutex);
    client->finished = true;
    pthread_mutex_unlock(&server->mutex);

    return NULL;
}
