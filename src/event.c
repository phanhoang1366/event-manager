#include "event.h"
#include "database_internal.h"
#include "utils.h"

#include <stdlib.h>
#include <string.h>

Event *findEventById(EventDb *db, EventId id) {
    for (size_t i = 0; i < db->count; i++) {
        if (db->items[i].id == id)
            return &db->items[i];
    }

    return NULL;
}

bool canManageEvent(Database *db, UserId actorId, const Event *event) {
    (void)db;
    return event->ownerId == actorId;
}

bool canViewEvent(Database *db, UserId actorId, const Event *event) {
    // Private events stay hidden except to the owner and anyone with a
    // participation record, so invitations are discoverable but strangers are not

    if (event->visibility == EVENT_PUBLIC)
        return true;

    return event->ownerId == actorId ||
           findParticipation(&db->participations, actorId, event->id) != NULL;
}

static Result appendEventSnapshot(Event **items, size_t *count, const Event *event) {
    Event *grown = realloc(*items, (*count + 1) * sizeof(Event));

    if (!grown)
        return RESULT_OUT_OF_MEMORY;

    *items = grown;
    (*items)[(*count)++] = *event;
    return RESULT_OK;
}

Result createEvent(Database *db, UserId actorId, const EventData *data, EventId *outId) {
    if (!isValidEventData(data))
        return RESULT_INVALID_INPUT;

    pthread_mutex_lock(&db->mutex);

    Result result = RESULT_OK;

    // The account may have been deleted from another session in the meantime

    if (!findUserById(&db->users, actorId)) {
        result = RESULT_NOT_LOGGED_IN;
    } else if (db->events.nextId == INVALID_ID) {
        result = RESULT_ID_EXHAUSTED;
    } else if (reserveEvents(&db->events, db->events.count + 1) != RESULT_OK) {
        result = RESULT_OUT_OF_MEMORY;
    } else {
        Event *event = &db->events.items[db->events.count++];

        event->id = db->events.nextId++;
        event->ownerId = actorId;
        event->visibility = data->visibility;
        event->date = data->date;
        strcpy(event->name, data->name);
        strcpy(event->place, data->place);
        strcpy(event->description, data->description);

        *outId = event->id;
        db->dirty = true;
    }

    pthread_mutex_unlock(&db->mutex);
    return result;
}

Result getEventById(Database *db, UserId actorId, EventId eventId, Event *out) {
    pthread_mutex_lock(&db->mutex);

    Event *event = findEventById(&db->events, eventId);
    Result result = RESULT_NOT_FOUND;

    if (event) {
        if (canViewEvent(db, actorId, event)) {
            *out = *event;
            result = RESULT_OK;
        } else {
            result = RESULT_PERMISSION_DENIED;
        }
    }

    pthread_mutex_unlock(&db->mutex);
    return result;
}

Result updateEvent(Database *db, UserId actorId, EventId eventId, const EventData *data) {
    if (!isValidEventData(data))
        return RESULT_INVALID_INPUT;

    pthread_mutex_lock(&db->mutex);

    Event *event = findEventById(&db->events, eventId);
    Result result = RESULT_NOT_FOUND;

    if (event) {
        if (!canManageEvent(db, actorId, event)) {
            result = RESULT_PERMISSION_DENIED;
        } else {
            event->visibility = data->visibility;
            event->date = data->date;
            strcpy(event->name, data->name);
            strcpy(event->place, data->place);
            strcpy(event->description, data->description);

            db->dirty = true;
            result = RESULT_OK;
        }
    }

    pthread_mutex_unlock(&db->mutex);
    return result;
}

Result deleteEvent(Database *db, UserId actorId, EventId eventId) {
    pthread_mutex_lock(&db->mutex);

    Event *event = findEventById(&db->events, eventId);
    Result result = RESULT_NOT_FOUND;

    if (event) {
        if (!canManageEvent(db, actorId, event)) {
            result = RESULT_PERMISSION_DENIED;
        } else {
            deleteEventUnlocked(db, eventId);
            result = RESULT_OK;
        }
    }

    pthread_mutex_unlock(&db->mutex);
    return result;
}

Result listEvents(Database *db, UserId actorId, Event **out, size_t *count) {
    *out = NULL;
    *count = 0;

    pthread_mutex_lock(&db->mutex);

    Result result = RESULT_OK;

    for (size_t i = 0; i < db->events.count && result == RESULT_OK; i++) {
        Event *event = &db->events.items[i];

        bool visible = event->visibility == EVENT_PUBLIC ||
                       event->ownerId == actorId ||
                       isAttendingUnlocked(db, actorId, event->id);

        if (visible)
            result = appendEventSnapshot(out, count, event);
    }

    pthread_mutex_unlock(&db->mutex);

    if (result != RESULT_OK) {
        free(*out);
        *out = NULL;
        *count = 0;
    }

    return result;
}

Result listOwnedEvents(Database *db, UserId actorId, Event **out, size_t *count) {
    *out = NULL;
    *count = 0;

    pthread_mutex_lock(&db->mutex);

    Result result = RESULT_OK;

    for (size_t i = 0; i < db->events.count && result == RESULT_OK; i++) {
        Event *event = &db->events.items[i];

        if (event->ownerId == actorId)
            result = appendEventSnapshot(out, count, event);
    }

    pthread_mutex_unlock(&db->mutex);

    if (result != RESULT_OK) {
        free(*out);
        *out = NULL;
        *count = 0;
    }

    return result;
}

Result listJoinedEvents(Database *db, UserId actorId, Event **out, size_t *count) {
    *out = NULL;
    *count = 0;

    pthread_mutex_lock(&db->mutex);

    Result result = RESULT_OK;

    for (size_t i = 0; i < db->events.count && result == RESULT_OK; i++) {
        Event *event = &db->events.items[i];

        if (isAttendingUnlocked(db, actorId, event->id))
            result = appendEventSnapshot(out, count, event);
    }

    pthread_mutex_unlock(&db->mutex);

    if (result != RESULT_OK) {
        free(*out);
        *out = NULL;
        *count = 0;
    }

    return result;
}

Result deleteEventUnlocked(Database *db, EventId id) {
    Event *event = findEventById(&db->events, id);

    if (!event)
        return RESULT_NOT_FOUND;

    removeEventParticipations(&db->participations, id);

    size_t out = 0;

    for (size_t i = 0; i < db->events.count; i++) {
        if (db->events.items[i].id != id)
            db->events.items[out++] = db->events.items[i];
    }

    db->events.count = out;
    db->dirty = true;

    return RESULT_OK;
}
