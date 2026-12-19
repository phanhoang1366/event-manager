#ifndef LOGGER_H
#define LOGGER_H

#include "types.h"

typedef enum {
    LOG_INFO = 0,
    LOG_WARNING,
    LOG_ERROR,
    LOG_DEBUG
} LogLevel;

/* Start logging service */

Result initLogger(
    const char *path
);

/* Submit a formatted message, blocks while the queue is full */

bool logMessage(
    LogLevel level,
    UserId userId,
    const char *format,
    ...
);

/* Drain queue and join logging thread */

void shutdownLogger(void);

#endif
