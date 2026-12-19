#ifndef STORAGE_H
#define STORAGE_H

#include <stdio.h>

#include "database.h"

/* Binary file header */

typedef struct {
    char magic[4];

    uint32_t version;

    uint32_t userCount;
    uint32_t eventCount;
    uint32_t friendshipCount;
    uint32_t participationCount;

    UserId nextUserId;
    EventId nextEventId;
} DatabaseHeader;

/* Public storage operations */

Result saveDatabase(
    Database *db,
    const char *path
);

Result loadDatabase(
    Database *db,
    const char *path
);

#endif
