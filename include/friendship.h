#ifndef FRIENDSHIP_H
#define FRIENDSHIP_H

#include "database.h"

/* Sending friendship requests */

Result sendFriendRequest(
    Database *db,
    UserId senderId,
    UserId receiverId
);

/* Responding to friendship requests */

Result acceptFriendRequest(
    Database *db,
    UserId receiverId,
    UserId senderId
);

Result rejectFriendRequest(
    Database *db,
    UserId receiverId,
    UserId senderId
);

/* Cancel outgoing request */

Result cancelFriendRequest(
    Database *db,
    UserId senderId,
    UserId receiverId
);

/* Remove existing friendship */

Result unfriend(
    Database *db,
    UserId actorId,
    UserId friendId
);

/* Friendship lookup */

bool areFriends(
    Database *db,
    UserId a,
    UserId b
);

/* Friend listings */

Result listFriends(
    Database *db,
    UserId userId,
    UserInfo **out,
    size_t *count
);

Result listIncomingFriendRequests(
    Database *db,
    UserId userId,
    UserInfo **out,
    size_t *count
);

Result listOutgoingFriendRequests(
    Database *db,
    UserId userId,
    UserInfo **out,
    size_t *count
);

#endif
