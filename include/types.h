#ifndef TYPES_H
#define TYPES_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

#include "config.h"

typedef uint32_t UserId;
typedef uint32_t EventId;

typedef enum {
    RESULT_OK = 0,

    RESULT_NOT_FOUND,
    RESULT_ALREADY_EXISTS,
    RESULT_INVALID_INPUT,
    RESULT_INVALID_STATE,

    RESULT_PERMISSION_DENIED,
    RESULT_AUTH_FAILED,
    RESULT_NOT_LOGGED_IN,
    RESULT_ALREADY_LOGGED_IN,

    RESULT_OUT_OF_MEMORY,
    RESULT_ID_EXHAUSTED,
    RESULT_IO_ERROR,
    RESULT_CORRUPT_DATABASE,
    RESULT_SYSTEM_ERROR
} Result;

typedef enum {
    EVENT_PUBLIC = 0,
    EVENT_PRIVATE
} EventVisibility;

typedef enum {
    STATUS_PENDING = 0,
    STATUS_ACCEPTED,
    STATUS_REJECTED
} Status;

typedef enum {
    VIA_INVITATION = 0,
    VIA_REQUEST
} ParticipationOrigin;

typedef struct {
    uint16_t year;
    uint8_t month;
    uint8_t day;
    uint8_t hour;
    uint8_t minute;
} DateTime;

typedef struct {
    UserId id;

    char username[USERNAME_MAX + 1];
    char password[PASSWORD_MAX + 1];
} User;

typedef struct {
    UserId id;

    char username[USERNAME_MAX + 1];
} UserInfo;

typedef struct {
    EventId id;
    UserId ownerId;

    char name[EVENT_NAME_MAX + 1];

    DateTime date;

    char place[PLACE_MAX + 1];

    EventVisibility visibility;

    char description[DESCRIPTION_MAX + 1];
} Event;

typedef struct {
    char name[EVENT_NAME_MAX + 1];

    DateTime date;

    char place[PLACE_MAX + 1];

    EventVisibility visibility;

    char description[DESCRIPTION_MAX + 1];
} EventData;

typedef struct {
    UserId senderId;
    UserId receiverId;

    Status status;
} Friendship;

typedef struct {
    EventId eventId;
    UserId userId;

    UserId inviterId;

    ParticipationOrigin origin;
    Status status;
} Participation;

#endif
