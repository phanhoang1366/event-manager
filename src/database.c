#include "database.h"
#include "database_internal.h"

#include <stdlib.h>
#include <string.h>

Result initDatabase(Database *db) {
    *db = (Database){0};

    db->users.nextId = 1;
    db->events.nextId = 1;

    if (pthread_mutex_init(&db->mutex, NULL) != 0)
        return RESULT_SYSTEM_ERROR;

    return RESULT_OK;
}

void freeDatabase(Database *db) {
    free(db->users.items);
    free(db->events.items);
    free(db->friendships.items);
    free(db->participations.items);

    pthread_mutex_destroy(&db->mutex);
}

Result reserveUsers(UserDb *db, size_t capacity) {
    if (capacity <= db->capacity)
        return RESULT_OK;

    size_t larger = db->capacity > 0 ? db->capacity * 2 : INITIAL_CAPACITY;

    if (larger < capacity)
        larger = capacity;

    User *items = realloc(db->items, larger * sizeof(User));

    if (!items)
        return RESULT_OUT_OF_MEMORY;

    db->items = items;
    db->capacity = larger;
    return RESULT_OK;
}

Result reserveEvents(EventDb *db, size_t capacity) {
    if (capacity <= db->capacity)
        return RESULT_OK;

    size_t larger = db->capacity > 0 ? db->capacity * 2 : INITIAL_CAPACITY;

    if (larger < capacity)
        larger = capacity;

    Event *items = realloc(db->items, larger * sizeof(Event));

    if (!items)
        return RESULT_OUT_OF_MEMORY;

    db->items = items;
    db->capacity = larger;
    return RESULT_OK;
}

Result reserveFriendships(FriendshipDb *db, size_t capacity) {
    if (capacity <= db->capacity)
        return RESULT_OK;

    size_t larger = db->capacity > 0 ? db->capacity * 2 : INITIAL_CAPACITY;

    if (larger < capacity)
        larger = capacity;

    Friendship *items = realloc(db->items, larger * sizeof(Friendship));

    if (!items)
        return RESULT_OUT_OF_MEMORY;

    db->items = items;
    db->capacity = larger;
    return RESULT_OK;
}

Result reserveParticipations(ParticipationDb *db, size_t capacity) {
    if (capacity <= db->capacity)
        return RESULT_OK;

    size_t larger = db->capacity > 0 ? db->capacity * 2 : INITIAL_CAPACITY;

    if (larger < capacity)
        larger = capacity;

    Participation *items = realloc(db->items, larger * sizeof(Participation));

    if (!items)
        return RESULT_OUT_OF_MEMORY;

    db->items = items;
    db->capacity = larger;
    return RESULT_OK;
}

Result validateDatabase(Database *db) {
    pthread_mutex_lock(&db->mutex);

    Result result = validateDatabaseUnlocked(db);

    pthread_mutex_unlock(&db->mutex);
    return result;
}

Result getDatabaseStats(Database *db, DatabaseStats *stats) {
    pthread_mutex_lock(&db->mutex);

    stats->userCount = db->users.count;
    stats->eventCount = db->events.count;
    stats->friendshipCount = db->friendships.count;
    stats->participationCount = db->participations.count;

    pthread_mutex_unlock(&db->mutex);
    return RESULT_OK;
}

Result validateDatabaseUnlocked(Database *db) {
    for (size_t i = 0; i < db->users.count; i++) {
        User *user = &db->users.items[i];

        if (user->id == INVALID_ID || user->id >= db->users.nextId)
            return RESULT_CORRUPT_DATABASE;

        if (strnlen(user->username, USERNAME_MAX + 1) > USERNAME_MAX ||
            strnlen(user->password, PASSWORD_MAX + 1) > PASSWORD_MAX)
            return RESULT_CORRUPT_DATABASE;
    }

    for (size_t i = 0; i < db->users.count; i++) {
        for (size_t j = i + 1; j < db->users.count; j++) {
            if (strcmp(db->users.items[i].username, db->users.items[j].username) == 0)
                return RESULT_CORRUPT_DATABASE;
        }
    }

    for (size_t i = 0; i < db->events.count; i++) {
        Event *event = &db->events.items[i];

        if (event->id == INVALID_ID || event->id >= db->events.nextId)
            return RESULT_CORRUPT_DATABASE;

        if (event->visibility != EVENT_PUBLIC && event->visibility != EVENT_PRIVATE)
            return RESULT_CORRUPT_DATABASE;

        if (strnlen(event->name, EVENT_NAME_MAX + 1) > EVENT_NAME_MAX ||
            strnlen(event->place, PLACE_MAX + 1) > PLACE_MAX ||
            strnlen(event->description, DESCRIPTION_MAX + 1) > DESCRIPTION_MAX)
            return RESULT_CORRUPT_DATABASE;

        if (!findUserById(&db->users, event->ownerId))
            return RESULT_CORRUPT_DATABASE;
    }

    for (size_t i = 0; i < db->friendships.count; i++) {
        Friendship *friendship = &db->friendships.items[i];

        if (friendship->senderId == friendship->receiverId)
            return RESULT_CORRUPT_DATABASE;

        if (!findUserById(&db->users, friendship->senderId) ||
            !findUserById(&db->users, friendship->receiverId))
            return RESULT_CORRUPT_DATABASE;

        if (friendship->status != STATUS_PENDING && friendship->status != STATUS_ACCEPTED &&
            friendship->status != STATUS_REJECTED)
            return RESULT_CORRUPT_DATABASE;

        for (size_t j = i + 1; j < db->friendships.count; j++) {
            Friendship *other = &db->friendships.items[j];

            bool samePair = (friendship->senderId == other->senderId && friendship->receiverId == other->receiverId) ||
                            (friendship->senderId == other->receiverId && friendship->receiverId == other->senderId);

            if (samePair)
                return RESULT_CORRUPT_DATABASE;
        }
    }

    for (size_t i = 0; i < db->participations.count; i++) {
        Participation *participation = &db->participations.items[i];

        if (!findEventById(&db->events, participation->eventId) ||
            !findUserById(&db->users, participation->userId))
            return RESULT_CORRUPT_DATABASE;

        if (participation->inviterId != INVALID_ID &&
            !findUserById(&db->users, participation->inviterId))
            return RESULT_CORRUPT_DATABASE;

        if (participation->origin != VIA_INVITATION && participation->origin != VIA_REQUEST)
            return RESULT_CORRUPT_DATABASE;

        if (participation->origin == VIA_REQUEST && participation->inviterId != INVALID_ID)
            return RESULT_CORRUPT_DATABASE;

        if (participation->status != STATUS_PENDING && participation->status != STATUS_ACCEPTED &&
            participation->status != STATUS_REJECTED)
            return RESULT_CORRUPT_DATABASE;

        for (size_t j = i + 1; j < db->participations.count; j++) {
            Participation *other = &db->participations.items[j];

            if (participation->eventId == other->eventId && participation->userId == other->userId)
                return RESULT_CORRUPT_DATABASE;
        }
    }

    return RESULT_OK;
}
