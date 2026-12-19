#ifndef UTILS_H
#define UTILS_H

#include <stdio.h>

#include "types.h"

/* Input handling */

typedef enum {
    INPUT_OK = 0,
    INPUT_EOF,
    INPUT_TOO_LONG,
    INPUT_ERROR
} InputResult;

InputResult readLine(
    FILE *stream,
    char *buffer,
    size_t size
);

InputResult promptString(
    FILE *in,
    FILE *out,
    const char *prompt,
    char *buffer,
    size_t size
);

/* Parsing */

bool parseUint32(
    const char *str,
    uint32_t *out
);

bool parseDateTime(
    const char *str,
    DateTime *out
);

/* Validation */

bool isValidUsername(
    const char *username
);

bool isValidPassword(
    const char *password
);

bool isValidDateTime(
    const DateTime *date
);

bool isValidEventData(
    const EventData *data
);

bool isLeapYear(
    unsigned year
);

unsigned daysInMonth(
    unsigned month,
    unsigned year
);

/* String manipulation */

void trimWhitespace(
    char *str
);

void stripNewline(
    char *str
);

void toUpperCase(
    char *str
);

/* Date manipulation */

int compareDateTime(
    const DateTime *a,
    const DateTime *b
);

bool formatDateTime(
    const DateTime *date,
    char *buffer,
    size_t size
);

/* Enum to string */

const char *resultString(Result result);

const char *statusString(Status status);

const char *visibilityString(EventVisibility visibility);

const char *originString(ParticipationOrigin origin);

#endif
