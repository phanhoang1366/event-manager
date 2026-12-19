#include "friendship.h"
#include "database_internal.h"

#include <stdlib.h>
#include <string.h>

Friendship *findFriendship(FriendshipDb *db, UserId a, UserId b) {
    for (size_t i = 0; i < db->count; i++) {
        Friendship *friendship = &db->items[i];

        if ((friendship->senderId == a && friendship->receiverId == b) ||
            (friendship->senderId == b && friendship->receiverId == a))
            return friendship;
    }

    return NULL;
}

bool areFriendsUnlocked(const FriendshipDb *db, UserId a, UserId b) {
    for (size_t i = 0; i < db->count; i++) {
        const Friendship *friendship = &db->items[i];

        if (friendship->status == STATUS_ACCEPTED &&
            ((friendship->senderId == a && friendship->receiverId == b) ||
             (friendship->senderId == b && friendship->receiverId == a)))
            return true;
    }

    return false;
}

void removeUserFriendships(FriendshipDb *db, UserId id) {
    size_t out = 0;

    for (size_t i = 0; i < db->count; i++) {
        if (db->items[i].senderId != id && db->items[i].receiverId != id)
            db->items[out++] = db->items[i];
    }

    db->count = out;
}

static Result appendUserSnapshot(UserInfo **items, size_t *count, const User *user) {
    UserInfo *grown = realloc(*items, (*count + 1) * sizeof(UserInfo));

    if (!grown)
        return RESULT_OUT_OF_MEMORY;

    *items = grown;
    copyUserInfo(user, &(*items)[(*count)++]);
    return RESULT_OK;
}

Result sendFriendRequest(Database *db, UserId senderId, UserId receiverId) {
    pthread_mutex_lock(&db->mutex);

    Result result = RESULT_OK;

    if (senderId == receiverId) {
        result = RESULT_INVALID_INPUT;
    } else if (!findUserById(&db->users, senderId) || !findUserById(&db->users, receiverId)) {
        result = RESULT_NOT_FOUND;
    } else if (findFriendship(&db->friendships, senderId, receiverId)) {
        result = RESULT_ALREADY_EXISTS;
    } else if (reserveFriendships(&db->friendships, db->friendships.count + 1) != RESULT_OK) {
        result = RESULT_OUT_OF_MEMORY;
    } else {
        Friendship *friendship = &db->friendships.items[db->friendships.count++];

        friendship->senderId = senderId;
        friendship->receiverId = receiverId;
        friendship->status = STATUS_PENDING;

        db->dirty = true;
    }

    pthread_mutex_unlock(&db->mutex);
    return result;
}

Result acceptFriendRequest(Database *db, UserId receiverId, UserId senderId) {
    pthread_mutex_lock(&db->mutex);

    Friendship *friendship = findFriendship(&db->friendships, senderId, receiverId);
    Result result = RESULT_NOT_FOUND;

    if (friendship && friendship->status == STATUS_PENDING &&
        friendship->receiverId == receiverId) {
        friendship->status = STATUS_ACCEPTED;
        db->dirty = true;
        result = RESULT_OK;
    }

    pthread_mutex_unlock(&db->mutex);
    return result;
}

Result rejectFriendRequest(Database *db, UserId receiverId, UserId senderId) {
    pthread_mutex_lock(&db->mutex);

    Friendship *friendship = findFriendship(&db->friendships, senderId, receiverId);
    Result result = RESULT_NOT_FOUND;

    if (friendship && friendship->status == STATUS_PENDING &&
        friendship->receiverId == receiverId) {
        *friendship = db->friendships.items[--db->friendships.count];
        db->dirty = true;
        result = RESULT_OK;
    }

    pthread_mutex_unlock(&db->mutex);
    return result;
}

Result cancelFriendRequest(Database *db, UserId senderId, UserId receiverId) {
    pthread_mutex_lock(&db->mutex);

    Friendship *friendship = findFriendship(&db->friendships, senderId, receiverId);
    Result result = RESULT_NOT_FOUND;

    if (friendship && friendship->status == STATUS_PENDING &&
        friendship->senderId == senderId) {
        *friendship = db->friendships.items[--db->friendships.count];
        db->dirty = true;
        result = RESULT_OK;
    }

    pthread_mutex_unlock(&db->mutex);
    return result;
}

Result unfriend(Database *db, UserId actorId, UserId friendId) {
    pthread_mutex_lock(&db->mutex);

    Friendship *friendship = findFriendship(&db->friendships, actorId, friendId);
    Result result = RESULT_NOT_FOUND;

    if (friendship && friendship->status == STATUS_ACCEPTED) {
        *friendship = db->friendships.items[--db->friendships.count];
        db->dirty = true;
        result = RESULT_OK;
    }

    pthread_mutex_unlock(&db->mutex);
    return result;
}

bool areFriends(Database *db, UserId a, UserId b) {
    pthread_mutex_lock(&db->mutex);

    bool friends = areFriendsUnlocked(&db->friendships, a, b);

    pthread_mutex_unlock(&db->mutex);
    return friends;
}

Result listFriends(Database *db, UserId userId, UserInfo **out, size_t *count) {
    *out = NULL;
    *count = 0;

    pthread_mutex_lock(&db->mutex);

    Result result = RESULT_OK;

    for (size_t i = 0; i < db->friendships.count && result == RESULT_OK; i++) {
        Friendship *friendship = &db->friendships.items[i];

        if (friendship->status != STATUS_ACCEPTED)
            continue;

        if (friendship->senderId != userId && friendship->receiverId != userId)
            continue;

        UserId other = friendship->senderId == userId ? friendship->receiverId : friendship->senderId;

        User *user = findUserById(&db->users, other);

        if (user)
            result = appendUserSnapshot(out, count, user);
    }

    pthread_mutex_unlock(&db->mutex);

    if (result != RESULT_OK) {
        free(*out);
        *out = NULL;
        *count = 0;
    }

    return result;
}

Result listIncomingFriendRequests(Database *db, UserId userId, UserInfo **out, size_t *count) {
    *out = NULL;
    *count = 0;

    pthread_mutex_lock(&db->mutex);

    Result result = RESULT_OK;

    for (size_t i = 0; i < db->friendships.count && result == RESULT_OK; i++) {
        Friendship *friendship = &db->friendships.items[i];

        if (friendship->status == STATUS_PENDING && friendship->receiverId == userId) {
            User *user = findUserById(&db->users, friendship->senderId);

            if (user)
                result = appendUserSnapshot(out, count, user);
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

Result listOutgoingFriendRequests(Database *db, UserId userId, UserInfo **out, size_t *count) {
    *out = NULL;
    *count = 0;

    pthread_mutex_lock(&db->mutex);

    Result result = RESULT_OK;

    for (size_t i = 0; i < db->friendships.count && result == RESULT_OK; i++) {
        Friendship *friendship = &db->friendships.items[i];

        if (friendship->status == STATUS_PENDING && friendship->senderId == userId) {
            User *user = findUserById(&db->users, friendship->receiverId);

            if (user)
                result = appendUserSnapshot(out, count, user);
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
