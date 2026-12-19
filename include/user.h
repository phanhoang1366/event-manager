#ifndef USER_H
#define USER_H

#include "database.h"

/* Registration */

Result registerUser(
    Database *db,
    const char *username,
    const char *password,
    UserId *outId
);

/* Authentication */

Result authenticateUser(
    Database *db,
    const char *username,
    const char *password,
    UserId *outId
);

/* Lookups */

Result getUserById(
    Database *db,
    UserId id,
    UserInfo *out
);

Result getUserByName(
    Database *db,
    const char *username,
    UserInfo *out
);

/* Account management */

Result changePassword(
    Database *db,
    UserId userId,
    const char *oldPassword,
    const char *newPassword
);

Result changeUsername(
    Database *db,
    UserId userId,
    const char *newUsername
);

/* Self-service deletion, cascades owned events and relationships */

Result deleteUser(
    Database *db,
    UserId userId
);

#endif
