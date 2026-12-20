#include "participation.h"
#include "database_internal.h"

#include <stdlib.h>
#include <string.h>

bool canInviteToEvent(Database *db, UserId senderId, UserId receiverId, const Event *event) {
    if (event->ownerId == senderId)
        return true;

    if (event->visibility == EVENT_PRIVATE)
        return false;

    return isAttendingUnlocked(db, senderId, event->id) &&
           areFriendsUnlocked(&db->friendships, senderId, receiverId);
}

static Result appendAttendee(UserInfo **items, size_t *count, const User *user) {
    UserInfo *grown = realloc(*items, (*count + 1) * sizeof(UserInfo));

    if (!grown)
        return RESULT_OUT_OF_MEMORY;

    *items = grown;
    copyUserInfo(user, &(*items)[(*count)++]);
    return RESULT_OK;
}

static Result appendParticipation(Participation **items, size_t *count, const Participation *participation) {
    Participation *grown = realloc(*items, (*count + 1) * sizeof(Participation));

    if (!grown)
        return RESULT_OUT_OF_MEMORY;

    *items = grown;
    (*items)[(*count)++] = *participation;
    return RESULT_OK;
}

Participation *findParticipation(ParticipationDb *db, UserId userId, EventId eventId) {
    for (size_t i = 0; i < db->count; i++) {
        Participation *participation = &db->items[i];

        if (participation->userId == userId && participation->eventId == eventId)
            return participation;
    }

    return NULL;
}

bool isAttendingUnlocked(Database *db, UserId userId, EventId eventId) {
    Event *event = findEventById(&db->events, eventId);

    if (!event)
        return false;

    if (event->ownerId == userId)
        return true;

    Participation *participation = findParticipation(&db->participations, userId, eventId);

    return participation && participation->status == STATUS_ACCEPTED;
}

void removeUserParticipations(ParticipationDb *db, UserId id) {
    size_t out = 0;

    for (size_t i = 0; i < db->count; i++) {
        Participation *participation = &db->items[i];

        // Own records vanish, pending invitations they sent vanish,
        // accepted invitations they sent survive without the inviter

        if (participation->userId == id)
            continue;

        if (participation->inviterId == id && participation->status == STATUS_PENDING)
            continue;

        if (participation->inviterId == id)
            participation->inviterId = INVALID_ID;

        db->items[out++] = db->items[i];
    }

    db->count = out;
}

void removeEventParticipations(ParticipationDb *db, EventId id) {
    size_t out = 0;

    for (size_t i = 0; i < db->count; i++) {
        if (db->items[i].eventId != id)
            db->items[out++] = db->items[i];
    }

    db->count = out;
}

static Result removeParticipation(ParticipationDb *db, Participation *participation) {
    *participation = db->items[--db->count];
    return RESULT_OK;
}

Result sendEventInvitation(Database *db, UserId senderId, UserId receiverId, EventId eventId) {
    pthread_mutex_lock(&db->mutex);

    Event *event = findEventById(&db->events, eventId);
    Result result = RESULT_OK;

    if (!event) {
        result = RESULT_NOT_FOUND;
    } else if (senderId == receiverId) {
        result = RESULT_INVALID_INPUT;
    } else if (!findUserById(&db->users, receiverId)) {
        result = RESULT_NOT_FOUND;
    } else if (findParticipation(&db->participations, receiverId, eventId)) {
        result = RESULT_ALREADY_EXISTS;
    } else if (!canInviteToEvent(db, senderId, receiverId, event)) {
        result = RESULT_PERMISSION_DENIED;
    } else if (reserveParticipations(&db->participations, db->participations.count + 1) != RESULT_OK) {
        result = RESULT_OUT_OF_MEMORY;
    } else {
        Participation *participation = &db->participations.items[db->participations.count++];

        participation->eventId = eventId;
        participation->userId = receiverId;
        participation->inviterId = senderId;
        participation->origin = VIA_INVITATION;
        participation->status = STATUS_PENDING;

        db->dirty = true;
    }

    pthread_mutex_unlock(&db->mutex);
    return result;
}

Result acceptEventInvitation(Database *db, UserId receiverId, EventId eventId) {
    pthread_mutex_lock(&db->mutex);

    Participation *participation = findParticipation(&db->participations, receiverId, eventId);
    Result result = RESULT_NOT_FOUND;

    if (participation && participation->origin == VIA_INVITATION &&
        participation->status == STATUS_PENDING && participation->userId == receiverId) {
        participation->status = STATUS_ACCEPTED;
        db->dirty = true;
        result = RESULT_OK;
    }

    pthread_mutex_unlock(&db->mutex);
    return result;
}

Result rejectEventInvitation(Database *db, UserId receiverId, EventId eventId) {
    pthread_mutex_lock(&db->mutex);

    Participation *participation = findParticipation(&db->participations, receiverId, eventId);
    Result result = RESULT_NOT_FOUND;

    if (participation && participation->origin == VIA_INVITATION &&
        participation->status == STATUS_PENDING && participation->userId == receiverId) {
        removeParticipation(&db->participations, participation);
        db->dirty = true;
        result = RESULT_OK;
    }

    pthread_mutex_unlock(&db->mutex);
    return result;
}

Result cancelEventInvitation(Database *db, UserId senderId, UserId receiverId, EventId eventId) {
    pthread_mutex_lock(&db->mutex);

    Participation *participation = findParticipation(&db->participations, receiverId, eventId);
    Result result = RESULT_NOT_FOUND;

    if (participation && participation->origin == VIA_INVITATION &&
        participation->status == STATUS_PENDING && participation->inviterId == senderId) {
        removeParticipation(&db->participations, participation);
        db->dirty = true;
        result = RESULT_OK;
    }

    pthread_mutex_unlock(&db->mutex);
    return result;
}

Result requestJoinEvent(Database *db, UserId userId, EventId eventId) {
    pthread_mutex_lock(&db->mutex);

    Event *event = findEventById(&db->events, eventId);
    Result result = RESULT_OK;

    // The account may have been deleted from another session in the meantime

    if (!findUserById(&db->users, userId)) {
        result = RESULT_NOT_LOGGED_IN;
    } else if (!event) {
        result = RESULT_NOT_FOUND;
    } else if (isAttendingUnlocked(db, userId, eventId)) {
        result = RESULT_ALREADY_EXISTS;
    } else if (event->visibility == EVENT_PRIVATE) {
        result = RESULT_PERMISSION_DENIED;
    } else if (findParticipation(&db->participations, userId, eventId)) {
        result = RESULT_ALREADY_EXISTS;
    } else if (reserveParticipations(&db->participations, db->participations.count + 1) != RESULT_OK) {
        result = RESULT_OUT_OF_MEMORY;
    } else {
        Participation *participation = &db->participations.items[db->participations.count++];

        participation->eventId = eventId;
        participation->userId = userId;
        participation->inviterId = INVALID_ID;
        participation->origin = VIA_REQUEST;
        participation->status = STATUS_PENDING;

        db->dirty = true;
    }

    pthread_mutex_unlock(&db->mutex);
    return result;
}

Result approveJoinRequest(Database *db, UserId actorId, UserId requesterId, EventId eventId) {
    pthread_mutex_lock(&db->mutex);

    Event *event = findEventById(&db->events, eventId);
    Result result = RESULT_OK;

    if (!event) {
        result = RESULT_NOT_FOUND;
    } else if (!canManageEvent(db, actorId, event)) {
        result = RESULT_PERMISSION_DENIED;
    } else {
        Participation *participation = findParticipation(&db->participations, requesterId, eventId);

        if (participation && participation->origin == VIA_REQUEST &&
            participation->status == STATUS_PENDING) {
            participation->status = STATUS_ACCEPTED;
            db->dirty = true;
            result = RESULT_OK;
        } else {
            result = RESULT_NOT_FOUND;
        }
    }

    pthread_mutex_unlock(&db->mutex);
    return result;
}

Result rejectJoinRequest(Database *db, UserId actorId, UserId requesterId, EventId eventId) {
    pthread_mutex_lock(&db->mutex);

    Event *event = findEventById(&db->events, eventId);
    Result result = RESULT_OK;

    if (!event) {
        result = RESULT_NOT_FOUND;
    } else if (!canManageEvent(db, actorId, event)) {
        result = RESULT_PERMISSION_DENIED;
    } else {
        Participation *participation = findParticipation(&db->participations, requesterId, eventId);

        if (participation && participation->origin == VIA_REQUEST &&
            participation->status == STATUS_PENDING) {
            removeParticipation(&db->participations, participation);
            db->dirty = true;
            result = RESULT_OK;
        } else {
            result = RESULT_NOT_FOUND;
        }
    }

    pthread_mutex_unlock(&db->mutex);
    return result;
}

Result cancelJoinRequest(Database *db, UserId userId, EventId eventId) {
    pthread_mutex_lock(&db->mutex);

    Participation *participation = findParticipation(&db->participations, userId, eventId);
    Result result = RESULT_NOT_FOUND;

    if (participation && participation->origin == VIA_REQUEST &&
        participation->status == STATUS_PENDING && participation->userId == userId) {
        removeParticipation(&db->participations, participation);
        db->dirty = true;
        result = RESULT_OK;
    }

    pthread_mutex_unlock(&db->mutex);
    return result;
}

Result leaveEvent(Database *db, UserId userId, EventId eventId) {
    pthread_mutex_lock(&db->mutex);

    Event *event = findEventById(&db->events, eventId);
    Result result = RESULT_OK;

    if (!event) {
        result = RESULT_NOT_FOUND;
    } else if (event->ownerId == userId) {
        result = RESULT_INVALID_STATE;
    } else {
        Participation *participation = findParticipation(&db->participations, userId, eventId);

        if (participation && participation->status == STATUS_ACCEPTED) {
            removeParticipation(&db->participations, participation);
            db->dirty = true;
            result = RESULT_OK;
        } else {
            result = RESULT_NOT_FOUND;
        }
    }

    pthread_mutex_unlock(&db->mutex);
    return result;
}

Result removeAttendee(Database *db, UserId actorId, UserId attendeeId, EventId eventId) {
    pthread_mutex_lock(&db->mutex);

    Event *event = findEventById(&db->events, eventId);
    Result result = RESULT_OK;

    if (!event) {
        result = RESULT_NOT_FOUND;
    } else if (!canManageEvent(db, actorId, event)) {
        result = RESULT_PERMISSION_DENIED;
    } else if (event->ownerId == attendeeId) {
        result = RESULT_INVALID_STATE;
    } else {
        Participation *participation = findParticipation(&db->participations, attendeeId, eventId);

        if (participation && participation->status == STATUS_ACCEPTED) {
            removeParticipation(&db->participations, participation);
            db->dirty = true;
            result = RESULT_OK;
        } else {
            result = RESULT_NOT_FOUND;
        }
    }

    pthread_mutex_unlock(&db->mutex);
    return result;
}

bool isAttending(Database *db, UserId userId, EventId eventId) {
    pthread_mutex_lock(&db->mutex);

    bool attending = isAttendingUnlocked(db, userId, eventId);

    pthread_mutex_unlock(&db->mutex);
    return attending;
}

Result listAttendees(Database *db, UserId actorId, EventId eventId, UserInfo **out, size_t *count) {
    *out = NULL;
    *count = 0;

    pthread_mutex_lock(&db->mutex);

    Event *event = findEventById(&db->events, eventId);
    Result result = RESULT_OK;

    if (!event) {
        result = RESULT_NOT_FOUND;
    } else if (!canViewEvent(db, actorId, event)) {
        result = RESULT_PERMISSION_DENIED;
    } else {
        User *owner = findUserById(&db->users, event->ownerId);

        if (owner)
            result = appendAttendee(out, count, owner);

        for (size_t i = 0; i < db->participations.count && result == RESULT_OK; i++) {
            Participation *participation = &db->participations.items[i];

            if (participation->eventId == eventId && participation->status == STATUS_ACCEPTED) {
                User *user = findUserById(&db->users, participation->userId);

                if (user)
                    result = appendAttendee(out, count, user);
            }
        }
    }

    pthread_mutex_unlock(&db->mutex);

    if (result != RESULT_OK) {
        free(*out);
        *out = NULL;
        *count = 0;
    }

    return result;
}

Result listEventInvitations(Database *db, UserId userId, Participation **out, size_t *count) {
    *out = NULL;
    *count = 0;

    pthread_mutex_lock(&db->mutex);

    Result result = RESULT_OK;

    for (size_t i = 0; i < db->participations.count && result == RESULT_OK; i++) {
        Participation *participation = &db->participations.items[i];

        if (participation->userId == userId && participation->origin == VIA_INVITATION &&
            participation->status == STATUS_PENDING) {
            result = appendParticipation(out, count, participation);
        }
    }

    pthread_mutex_unlock(&db->mutex);

    if (result != RESULT_OK) {
        free(*out);
        *out = NULL;
        *count = 0;
    }

    return result;
}

Result listJoinRequests(Database *db, UserId actorId, EventId eventId, Participation **out, size_t *count) {
    *out = NULL;
    *count = 0;

    pthread_mutex_lock(&db->mutex);

    Event *event = findEventById(&db->events, eventId);
    Result result = RESULT_OK;

    if (!event) {
        result = RESULT_NOT_FOUND;
    } else if (!canManageEvent(db, actorId, event)) {
        result = RESULT_PERMISSION_DENIED;
    } else {
        for (size_t i = 0; i < db->participations.count && result == RESULT_OK; i++) {
            Participation *participation = &db->participations.items[i];

            if (participation->eventId == eventId && participation->origin == VIA_REQUEST &&
                participation->status == STATUS_PENDING) {
                result = appendParticipation(out, count, participation);
            }
        }
    }

    pthread_mutex_unlock(&db->mutex);

    if (result != RESULT_OK) {
        free(*out);
        *out = NULL;
        *count = 0;
    }

    return result;
}

Result listMyJoinRequests(Database *db, UserId userId, Participation **out, size_t *count) {
    *out = NULL;
    *count = 0;

    pthread_mutex_lock(&db->mutex);

    Result result = RESULT_OK;

    for (size_t i = 0; i < db->participations.count && result == RESULT_OK; i++) {
        Participation *participation = &db->participations.items[i];

        if (participation->userId == userId && participation->origin == VIA_REQUEST &&
            participation->status == STATUS_PENDING) {
            result = appendParticipation(out, count, participation);
        }
    }

    pthread_mutex_unlock(&db->mutex);

    if (result != RESULT_OK) {
        free(*out);
        *out = NULL;
        *count = 0;
    }

    return result;
}
