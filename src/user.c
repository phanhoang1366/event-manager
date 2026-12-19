#include "user.h"
#include "database_internal.h"
#include "utils.h"

#include <string.h>

User *findUserById(UserDb *db, UserId id) {
    for (size_t i = 0; i < db->count; i++) {
        if (db->items[i].id == id)
            return &db->items[i];
    }

    return NULL;
}

User *findUserByName(UserDb *db, const char *username) {
    for (size_t i = 0; i < db->count; i++) {
        if (strcmp(db->items[i].username, username) == 0)
            return &db->items[i];
    }

    return NULL;
}

void copyUserInfo(const User *user, UserInfo *out) {
    out->id = user->id;
    strcpy(out->username, user->username);
}

Result registerUser(Database *db, const char *username, const char *password, UserId *outId) {
    if (!isValidUsername(username) || !isValidPassword(password))
        return RESULT_INVALID_INPUT;

    pthread_mutex_lock(&db->mutex);

    Result result = RESULT_OK;

    if (findUserByName(&db->users, username)) {
        result = RESULT_ALREADY_EXISTS;
    } else if (db->users.nextId == INVALID_ID) {
        result = RESULT_ID_EXHAUSTED;
    } else if (reserveUsers(&db->users, db->users.count + 1) != RESULT_OK) {
        result = RESULT_OUT_OF_MEMORY;
    } else {
        User *user = &db->users.items[db->users.count++];

        user->id = db->users.nextId++;
        strcpy(user->username, username);
        strcpy(user->password, password);

        *outId = user->id;
        db->dirty = true;
    }

    pthread_mutex_unlock(&db->mutex);
    return result;
}

Result authenticateUser(Database *db, const char *username, const char *password, UserId *outId) {
    pthread_mutex_lock(&db->mutex);

    User *user = findUserByName(&db->users, username);
    Result result = RESULT_AUTH_FAILED;

    if (user && strcmp(user->password, password) == 0) {
        *outId = user->id;
        result = RESULT_OK;
    }

    pthread_mutex_unlock(&db->mutex);
    return result;
}

Result getUserById(Database *db, UserId id, UserInfo *out) {
    pthread_mutex_lock(&db->mutex);

    User *user = findUserById(&db->users, id);
    Result result = RESULT_NOT_FOUND;

    if (user) {
        copyUserInfo(user, out);
        result = RESULT_OK;
    }

    pthread_mutex_unlock(&db->mutex);
    return result;
}

Result getUserByName(Database *db, const char *username, UserInfo *out) {
    pthread_mutex_lock(&db->mutex);

    User *user = findUserByName(&db->users, username);
    Result result = RESULT_NOT_FOUND;

    if (user) {
        copyUserInfo(user, out);
        result = RESULT_OK;
    }

    pthread_mutex_unlock(&db->mutex);
    return result;
}

Result changePassword(Database *db, UserId userId, const char *oldPassword, const char *newPassword) {
    if (!isValidPassword(newPassword))
        return RESULT_INVALID_INPUT;

    pthread_mutex_lock(&db->mutex);

    User *user = findUserById(&db->users, userId);
    Result result = RESULT_NOT_FOUND;

    if (user) {
        if (strcmp(user->password, oldPassword) != 0) {
            result = RESULT_AUTH_FAILED;
        } else {
            strcpy(user->password, newPassword);
            db->dirty = true;
            result = RESULT_OK;
        }
    }

    pthread_mutex_unlock(&db->mutex);
    return result;
}

Result changeUsername(Database *db, UserId userId, const char *newUsername) {
    if (!isValidUsername(newUsername))
        return RESULT_INVALID_INPUT;

    pthread_mutex_lock(&db->mutex);

    User *user = findUserById(&db->users, userId);
    Result result = RESULT_NOT_FOUND;

    if (user) {
        if (findUserByName(&db->users, newUsername)) {
            result = RESULT_ALREADY_EXISTS;
        } else {
            strcpy(user->username, newUsername);
            db->dirty = true;
            result = RESULT_OK;
        }
    }

    pthread_mutex_unlock(&db->mutex);
    return result;
}

Result deleteUser(Database *db, UserId userId) {
    pthread_mutex_lock(&db->mutex);

    Result result = deleteUserUnlocked(db, userId);

    pthread_mutex_unlock(&db->mutex);
    return result;
}

Result deleteUserUnlocked(Database *db, UserId id) {
    User *user = findUserById(&db->users, id);

    if (!user)
        return RESULT_NOT_FOUND;

    // Owned events die with their owner, so walk the table backwards since
    // deleteEventUnlocked compacts the array while we are in it

    for (size_t i = db->events.count; i > 0; i--) {
        if (db->events.items[i - 1].ownerId == id)
            deleteEventUnlocked(db, db->events.items[i - 1].id);
    }

    removeUserFriendships(&db->friendships, id);
    removeUserParticipations(&db->participations, id);

    size_t out = 0;

    for (size_t i = 0; i < db->users.count; i++) {
        if (db->users.items[i].id != id)
            db->users.items[out++] = db->users.items[i];
    }

    db->users.count = out;
    db->dirty = true;

    return RESULT_OK;
}
