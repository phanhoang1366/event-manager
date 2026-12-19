#include "logger.h"

#include <pthread.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <time.h>

typedef struct {
    time_t timestamp;

    LogLevel level;
    UserId userId;

    char message[LOG_MESSAGE_SIZE];
} LogEntry;

typedef struct {
    LogEntry entries[LOG_QUEUE_SIZE];

    size_t head;
    size_t tail;
    size_t count;

    pthread_mutex_t mutex;

    pthread_cond_t notEmpty;
    pthread_cond_t notFull;

    pthread_t thread;

    FILE *file;

    bool shutdown;
} Logger;

static Logger logger = {
    .mutex = PTHREAD_MUTEX_INITIALIZER,
    .notEmpty = PTHREAD_COND_INITIALIZER,
    .notFull = PTHREAD_COND_INITIALIZER
};

static void *loggerThread(void *arg);

Result initLogger(const char *path) {
    logger.file = fopen(path, "a");

    if (!logger.file)
        return RESULT_IO_ERROR;

    // Block stop signals while creating the logger thread so it inherits the
    // block, then restore the main thread's mask so it keeps receiving them

    sigset_t signals, oldMask;

    sigemptyset(&signals);
    sigaddset(&signals, SIGINT);
    sigaddset(&signals, SIGTERM);

    pthread_sigmask(SIG_BLOCK, &signals, &oldMask);

    if (pthread_create(&logger.thread, NULL, loggerThread, NULL) != 0) {
        pthread_sigmask(SIG_SETMASK, &oldMask, NULL);
        fclose(logger.file);
        logger.file = NULL;
        return RESULT_SYSTEM_ERROR;
    }

    pthread_sigmask(SIG_SETMASK, &oldMask, NULL);
    return RESULT_OK;
}

bool logMessage(LogLevel level, UserId userId, const char *format, ...) {
    if (!logger.file)
        return false;

    LogEntry entry = {
        .timestamp = time(NULL),
        .level = level,
        .userId = userId
    };

    va_list args;

    va_start(args, format);
    vsnprintf(entry.message, sizeof(entry.message), format, args);
    va_end(args);

    pthread_mutex_lock(&logger.mutex);

    while (logger.count == LOG_QUEUE_SIZE && !logger.shutdown)
        pthread_cond_wait(&logger.notFull, &logger.mutex);

    bool queued = false;

    if (!logger.shutdown) {
        logger.entries[logger.tail] = entry;
        logger.tail = (logger.tail + 1) % LOG_QUEUE_SIZE;
        logger.count++;

        pthread_cond_signal(&logger.notEmpty);
        queued = true;
    }

    pthread_mutex_unlock(&logger.mutex);
    return queued;
}

void shutdownLogger(void) {
    if (!logger.file)
        return;

    pthread_mutex_lock(&logger.mutex);

    logger.shutdown = true;

    pthread_cond_broadcast(&logger.notEmpty);
    pthread_cond_broadcast(&logger.notFull);

    pthread_mutex_unlock(&logger.mutex);

    pthread_join(logger.thread, NULL);

    fclose(logger.file);
    logger.file = NULL;
}

static void *loggerThread(void *arg) {
    (void)arg;

    static const char *levels[] = { "INFO", "WARNING", "ERROR", "DEBUG" };

    while (1) {
        pthread_mutex_lock(&logger.mutex);

        while (logger.count == 0 && !logger.shutdown)
            pthread_cond_wait(&logger.notEmpty, &logger.mutex);

        // Drain remaining entries before exiting

        if (logger.shutdown && logger.count == 0) {
            pthread_mutex_unlock(&logger.mutex);
            break;
        }

        LogEntry entry = logger.entries[logger.head];

        logger.head = (logger.head + 1) % LOG_QUEUE_SIZE;
        logger.count--;

        pthread_cond_signal(&logger.notFull);
        pthread_mutex_unlock(&logger.mutex);

        struct tm breakdown;
        char timestamp[32];

        localtime_r(&entry.timestamp, &breakdown);
        strftime(timestamp, sizeof(timestamp), "%Y-%m-%d %H:%M:%S", &breakdown);

        if (fprintf(logger.file, "[%s] [%s] [UID:%u] %s\n", timestamp,
                    levels[entry.level], (unsigned)entry.userId, entry.message) < 0 ||
            fflush(logger.file) == EOF) {
            perror("logger");
        }
    }

    return NULL;
}
