#ifndef DATABASE_H
#define DATABASE_H

#include <pthread.h>

#include "types.h"

typedef struct {
    size_t count;
    size_t capacity;

    UserId nextId;

    User *items;
} UserDb;

typedef struct {
    size_t count;
    size_t capacity;

    EventId nextId;

    Event *items;
} EventDb;

typedef struct {
    size_t count;
    size_t capacity;

    Friendship *items;
} FriendshipDb;

typedef struct {
    size_t count;
    size_t capacity;

    Participation *items;
} ParticipationDb;

typedef struct {
    UserDb users;
    EventDb events;
    FriendshipDb friendships;
    ParticipationDb participations;

    /* Runtime state, never serialized */

    pthread_mutex_t mutex;

    bool dirty;
} Database;

Result initDatabase(Database *db);

void freeDatabase(Database *db);

Result validateDatabase(Database *db);

typedef struct {
    size_t userCount;
    size_t eventCount;
    size_t friendshipCount;
    size_t participationCount;
} DatabaseStats;

Result getDatabaseStats(Database *db, DatabaseStats *stats);

#endif
