#include "session.h"
#include "config.h"
#include "logger.h"
#include "storage.h"
#include "ui.h"
#include "user.h"
#include "utils.h"

#include <arpa/inet.h>
#include <string.h>
#include <unistd.h>

void initLocalSession(Session *session, Database *db) {
    *session = (Session){
        .db = db,
        .in = stdin,
        .out = stdout,
        .currentUser = INVALID_ID,
        .socketFd = -1,
        .address = "local",
        .connectedAt = time(NULL),
        .active = true
    };
}

static void formatAddress(const struct sockaddr_storage *storage, char *buffer, size_t size, uint16_t *port) {
    switch (storage->ss_family) {
    case AF_INET: {
        const struct sockaddr_in *address = (const struct sockaddr_in *)storage;

        inet_ntop(AF_INET, &address->sin_addr, buffer, size);
        *port = ntohs(address->sin_port);
        break;
    }

    case AF_INET6: {
        const struct sockaddr_in6 *address = (const struct sockaddr_in6 *)storage;

        inet_ntop(AF_INET6, &address->sin6_addr, buffer, size);
        *port = ntohs(address->sin6_port);
        break;
    }

    default:
        snprintf(buffer, size, "unknown");
        *port = 0;
        break;
    }
}

Result initSocketSession(Session *session, Database *db, int socketFd, const struct sockaddr_storage *address) {
    FILE *in = fdopen(socketFd, "r");

    if (!in) {
        close(socketFd);
        return RESULT_SYSTEM_ERROR;
    }

    // The write side gets its own descriptor via dup() so each FILE* closes cleanly

    FILE *out = fdopen(dup(socketFd), "w");

    if (!out) {
        fclose(in);
        return RESULT_SYSTEM_ERROR;
    }

    *session = (Session){
        .db = db,
        .in = in,
        .out = out,
        .currentUser = INVALID_ID,
        .socketFd = socketFd,
        .connectedAt = time(NULL),
        .active = true
    };

    formatAddress(address, session->address, sizeof(session->address), &session->port);
    return RESULT_OK;
}

void closeSession(Session *session) {
    if (session->socketFd != -1) {
        fclose(session->in);
        fclose(session->out);
    }

    session->active = false;
}

Result login(Session *session, const char *username, const char *password) {
    if (session->currentUser != INVALID_ID)
        return RESULT_ALREADY_LOGGED_IN;

    UserId id;

    Result result = authenticateUser(session->db, username, password, &id);

    if (result == RESULT_OK)
        session->currentUser = id;

    return result;
}

void logout(Session *session) {
    session->currentUser = INVALID_ID;
}

bool isLoggedIn(const Session *session) {
    return session->currentUser != INVALID_ID;
}

void runSession(Session *s) {
    char input[INPUT_BUFFER_SIZE];

    showWelcome(s);

    while (s->active) {
        showPrompt(s);

        if (fflush(s->out) == EOF)
            break;

        InputResult result = readLine(s->in, input, sizeof(input));

        if (result == INPUT_EOF || result == INPUT_ERROR)
            break;

        if (result == INPUT_TOO_LONG) {
            fprintf(s->out, "Input too long.\n");
            continue;
        }

        if (input[0] == '\0')
            continue;

        logMessage(LOG_DEBUG, s->currentUser, "Command from %s: %s", s->address, input);

        handleCommand(s, input);

        saveDatabase(s->db, DB_PATH);
    }

    logout(s);
}
