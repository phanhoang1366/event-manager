#ifndef SESSION_H
#define SESSION_H

#include <stdio.h>
#include <time.h>
#include <netinet/in.h>

#include "database.h"

typedef struct {
    Database *db;

    /* Application streams, one FILE* pair per connection or the console */

    FILE *in;
    FILE *out;

    /* Authentication */

    UserId currentUser;

    /* Connection information, socketFd stays -1 for the local console */

    int socketFd;

    char address[INET6_ADDRSTRLEN];

    uint16_t port;

    time_t connectedAt;

    /* Session state */

    bool active;
} Session;

/* Lifecycle */

void initLocalSession(
    Session *session,
    Database *db
);

/* Takes ownership of socketFd, even when initialization fails */

Result initSocketSession(
    Session *session,
    Database *db,
    int socketFd,
    const struct sockaddr_storage *address
);

void closeSession(
    Session *session
);

/* Authentication */

Result login(
    Session *session,
    const char *username,
    const char *password
);

void logout(
    Session *session
);

bool isLoggedIn(
    const Session *session
);

/* Main session loop */

void runSession(
    Session *session
);

#endif
