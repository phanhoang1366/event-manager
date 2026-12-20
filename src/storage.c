#include "storage.h"
#include "database_internal.h"
#include "config.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static Result writeHeader(FILE *file, const Database *db);

static Result readHeader(FILE *file, DatabaseHeader *header);

static Result saveTables(FILE *file, const Database *db);

static Result loadTables(FILE *file, Database *db, const DatabaseHeader *header);

static Result saveUsers(FILE *file, const UserDb *db);

static Result saveEvents(FILE *file, const EventDb *db);

static Result saveFriendships(FILE *file, const FriendshipDb *db);

static Result saveParticipations(FILE *file, const ParticipationDb *db);

static Result loadUsers(FILE *file, UserDb *db, uint32_t count);

static Result loadEvents(FILE *file, EventDb *db, uint32_t count);

static Result loadFriendships(FILE *file, FriendshipDb *db, uint32_t count);

static Result loadParticipations(FILE *file, ParticipationDb *db, uint32_t count);

Result saveDatabase(Database *db, const char *path) {
    pthread_mutex_lock(&db->mutex);

    Result result = RESULT_OK;

    // Write to a temporary file first so a failed save never destroys the old one

    if (db->dirty) {
        FILE *file = fopen(DB_TEMP_PATH, "wb");

        if (!file) {
            result = RESULT_IO_ERROR;
        } else {
            bool ok = writeHeader(file, db) == RESULT_OK &&
                      saveTables(file, db) == RESULT_OK &&
                      fclose(file) == 0;

            if (ok && rename(DB_TEMP_PATH, path) == 0) {
                db->dirty = false;
            } else {
                remove(DB_TEMP_PATH);
                result = RESULT_IO_ERROR;
            }
        }
    }

    pthread_mutex_unlock(&db->mutex);
    return result;
}

Result loadDatabase(Database *db, const char *path) {
    pthread_mutex_lock(&db->mutex);

    FILE *file = fopen(path, "rb");
    Result result = RESULT_OK;

    if (!file) {
        // Only a missing file means a fresh start, anything else could hide a
        // good database that the next save would overwrite

        result = errno == ENOENT ? RESULT_NOT_FOUND : RESULT_IO_ERROR;

        pthread_mutex_unlock(&db->mutex);
        return result;
    }

    DatabaseHeader header;

    if (readHeader(file, &header) != RESULT_OK) {
        result = RESULT_CORRUPT_DATABASE;
    } else {
        result = reserveUsers(&db->users, header.userCount);

        if (result == RESULT_OK)
            result = reserveEvents(&db->events, header.eventCount);

        if (result == RESULT_OK)
            result = reserveFriendships(&db->friendships, header.friendshipCount);

        if (result == RESULT_OK)
            result = reserveParticipations(&db->participations, header.participationCount);

        if (result == RESULT_OK)
            result = loadTables(file, db, &header);
    }

    if (result == RESULT_OK)
        result = validateDatabaseUnlocked(db);

    fclose(file);

    if (result != RESULT_OK) {
        // Leave the freshly initialized database untouched, never overwrite a
        // possibly good file with an empty one after a bad load

        free(db->users.items);
        free(db->events.items);
        free(db->friendships.items);
        free(db->participations.items);

        db->users.items = NULL;
        db->events.items = NULL;
        db->friendships.items = NULL;
        db->participations.items = NULL;

        db->users.count = 0;
        db->events.count = 0;
        db->friendships.count = 0;
        db->participations.count = 0;

        db->users.capacity = 0;
        db->events.capacity = 0;
        db->friendships.capacity = 0;
        db->participations.capacity = 0;

        db->users.nextId = 1;
        db->events.nextId = 1;
    }

    pthread_mutex_unlock(&db->mutex);
    return result;
}

static Result writeHeader(FILE *file, const Database *db) {
    DatabaseHeader header = {
        .version = DB_VERSION,
        .userCount = (uint32_t)db->users.count,
        .eventCount = (uint32_t)db->events.count,
        .friendshipCount = (uint32_t)db->friendships.count,
        .participationCount = (uint32_t)db->participations.count,
        .nextUserId = db->users.nextId,
        .nextEventId = db->events.nextId
    };

    memset(header.magic, 0, sizeof(header.magic));
    memcpy(header.magic, DB_MAGIC, strlen(DB_MAGIC));

    if (fwrite(&header, sizeof(header), 1, file) != 1) {
        perror("fwrite header");
        return RESULT_IO_ERROR;
    }

    return RESULT_OK;
}

static Result readHeader(FILE *file, DatabaseHeader *header) {
    if (fread(header, sizeof(*header), 1, file) != 1) {
        perror("fread header");
        return RESULT_IO_ERROR;
    }

    if (memcmp(header->magic, DB_MAGIC, strlen(DB_MAGIC)) != 0 || header->version != DB_VERSION)
        return RESULT_CORRUPT_DATABASE;

    return RESULT_OK;
}

static Result saveTables(FILE *file, const Database *db) {
    bool ok = saveUsers(file, &db->users) == RESULT_OK &&
              saveEvents(file, &db->events) == RESULT_OK &&
              saveFriendships(file, &db->friendships) == RESULT_OK &&
              saveParticipations(file, &db->participations) == RESULT_OK;

    return ok ? RESULT_OK : RESULT_IO_ERROR;
}

static Result loadTables(FILE *file, Database *db, const DatabaseHeader *header) {
    Result result = loadUsers(file, &db->users, header->userCount);

    if (result == RESULT_OK)
        result = loadEvents(file, &db->events, header->eventCount);

    if (result == RESULT_OK)
        result = loadFriendships(file, &db->friendships, header->friendshipCount);

    if (result == RESULT_OK)
        result = loadParticipations(file, &db->participations, header->participationCount);

    if (result == RESULT_OK) {
        db->users.nextId = header->nextUserId;
        db->events.nextId = header->nextEventId;
    }

    return result;
}

static Result saveUsers(FILE *file, const UserDb *db) {
    size_t written = fwrite(db->items, sizeof(User), db->count, file);

    if (written != db->count) {
        perror("fwrite users");
        return RESULT_IO_ERROR;
    }

    return RESULT_OK;
}

static Result saveEvents(FILE *file, const EventDb *db) {
    size_t written = fwrite(db->items, sizeof(Event), db->count, file);

    if (written != db->count) {
        perror("fwrite events");
        return RESULT_IO_ERROR;
    }

    return RESULT_OK;
}

static Result saveFriendships(FILE *file, const FriendshipDb *db) {
    size_t written = fwrite(db->items, sizeof(Friendship), db->count, file);

    if (written != db->count) {
        perror("fwrite friendships");
        return RESULT_IO_ERROR;
    }

    return RESULT_OK;
}

static Result saveParticipations(FILE *file, const ParticipationDb *db) {
    size_t written = fwrite(db->items, sizeof(Participation), db->count, file);

    if (written != db->count) {
        perror("fwrite participations");
        return RESULT_IO_ERROR;
    }

    return RESULT_OK;
}

static Result loadUsers(FILE *file, UserDb *db, uint32_t count) {
    if (fread(db->items, sizeof(User), count, file) != count) {
        perror("fread users");
        return RESULT_IO_ERROR;
    }

    db->count = count;
    return RESULT_OK;
}

static Result loadEvents(FILE *file, EventDb *db, uint32_t count) {
    if (fread(db->items, sizeof(Event), count, file) != count) {
        perror("fread events");
        return RESULT_IO_ERROR;
    }

    db->count = count;
    return RESULT_OK;
}

static Result loadFriendships(FILE *file, FriendshipDb *db, uint32_t count) {
    if (fread(db->items, sizeof(Friendship), count, file) != count) {
        perror("fread friendships");
        return RESULT_IO_ERROR;
    }

    db->count = count;
    return RESULT_OK;
}

static Result loadParticipations(FILE *file, ParticipationDb *db, uint32_t count) {
    if (fread(db->items, sizeof(Participation), count, file) != count) {
        perror("fread participations");
        return RESULT_IO_ERROR;
    }

    db->count = count;
    return RESULT_OK;
}
