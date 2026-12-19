#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "config.h"
#include "database.h"
#include "logger.h"
#include "server.h"
#include "session.h"
#include "storage.h"
#include "ui.h"
#include "utils.h"

int main(int argc, char **argv) {
    bool local = argc > 1 && strcmp(argv[1], "--local") == 0;

    // A dead socket must surface as a stream error, not kill the process

    signal(SIGPIPE, SIG_IGN);

    struct sigaction action;

    memset(&action, 0, sizeof(action));
    action.sa_handler = serverHandleStopSignal;
    sigemptyset(&action.sa_mask);

    sigaction(SIGINT, &action, NULL);
    sigaction(SIGTERM, &action, NULL);

    mkdir("data", 0755);

    Database db;

    if (initDatabase(&db) != RESULT_OK) {
        fprintf(stderr, "Database initialization failed.\n");
        return EXIT_FAILURE;
    }

    if (initLogger(LOG_PATH) != RESULT_OK)
        fprintf(stderr, "Warning: logging disabled, cannot open %s.\n", LOG_PATH);

    Result result = loadDatabase(&db, DB_PATH);

    if (result == RESULT_OK) {
        DatabaseStats stats;

        getDatabaseStats(&db, &stats);

        printf("Loaded %zu users and %zu events from %s.\n",
               stats.userCount, stats.eventCount, DB_PATH);

        logMessage(LOG_INFO, INVALID_ID, "Loaded database: %zu users, %zu events",
                   stats.userCount, stats.eventCount);
    } else if (result == RESULT_NOT_FOUND) {
        printf("Starting with an empty database.\n");
    } else {
        fprintf(stderr, "Cannot load database: %s.\n", resultString(result));
        fprintf(stderr, "Refusing to start rather than overwrite the existing file.\n");

        shutdownLogger();
        freeDatabase(&db);
        return EXIT_FAILURE;
    }

    if (local) {
        Session session;

        initLocalSession(&session, &db);
        runSession(&session);
        closeSession(&session);

        saveDatabase(&db, DB_PATH);
    } else {
        Server server;

        if (initServer(&server, &db, SERVER_PORT) != RESULT_OK) {
            fprintf(stderr, "Server initialization failed.\n");

            shutdownLogger();
            freeDatabase(&db);
            return EXIT_FAILURE;
        }

        printf("Event Management Server listening on port %u. Press Ctrl+C to stop.\n",
               (unsigned)SERVER_PORT);

        logMessage(LOG_INFO, INVALID_ID, "Server started on port %u", (unsigned)SERVER_PORT);

        runServer(&server);

        stopServer(&server);
        freeServer(&server);

        saveDatabase(&db, DB_PATH);
        logMessage(LOG_INFO, INVALID_ID, "Server stopped");
    }

    shutdownLogger();
    freeDatabase(&db);

    return EXIT_SUCCESS;
}
