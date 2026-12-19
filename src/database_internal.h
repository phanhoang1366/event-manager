#ifndef DATABASE_INTERNAL_H
#define DATABASE_INTERNAL_H

#include "database.h"

// Internal database API. Every function below requires the caller to hold
// db->mutex when the database is shared. Returned pointers are only valid
// while the relevant records remain in place and the lock is held.

/* User lookup */

User *findUserById(
    UserDb *db,
    UserId id
);

User *findUserByName(
    UserDb *db,
    const char *username
);

/* Event lookup */

Event *findEventById(
    EventDb *db,
    EventId id
);

/* Friendship lookup, matches both directions */

Friendship *findFriendship(
    FriendshipDb *db,
    UserId a,
    UserId b
);

/* Participation lookup */

Participation *findParticipation(
    ParticipationDb *db,
    UserId userId,
    EventId eventId
);

/* Dynamic array allocation */

Result reserveUsers(
    UserDb *db,
    size_t capacity
);

Result reserveEvents(
    EventDb *db,
    size_t capacity
);

Result reserveFriendships(
    FriendshipDb *db,
    size_t capacity
);

Result reserveParticipations(
    ParticipationDb *db,
    size_t capacity
);

/* Internal membership checks */

bool areFriendsUnlocked(
    const FriendshipDb *db,
    UserId a,
    UserId b
);

bool isAttendingUnlocked(
    Database *db,
    UserId userId,
    EventId eventId
);

/* Permission checks */

bool canManageEvent(
    Database *db,
    UserId actorId,
    const Event *event
);

bool canViewEvent(
    Database *db,
    UserId actorId,
    const Event *event
);

bool canInviteToEvent(
    Database *db,
    UserId senderId,
    UserId receiverId,
    const Event *event
);

/* Internal deletion and cascading */

Result deleteUserUnlocked(
    Database *db,
    UserId id
);

Result deleteEventUnlocked(
    Database *db,
    EventId id
);

void removeUserFriendships(
    FriendshipDb *db,
    UserId id
);

void removeUserParticipations(
    ParticipationDb *db,
    UserId id
);

void removeEventParticipations(
    ParticipationDb *db,
    EventId id
);

/* Conversion */

void copyUserInfo(
    const User *user,
    UserInfo *out
);

/* Integrity checking */

Result validateDatabaseUnlocked(
    Database *db
);

#endif
