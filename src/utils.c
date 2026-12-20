#include "utils.h"

#include <ctype.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>

InputResult readLine(FILE *stream, char *buffer, size_t size) {
    if (size < 2)
        return INPUT_ERROR;

    if (fgets(buffer, (int)size, stream) == NULL)
        return feof(stream) ? INPUT_EOF : INPUT_ERROR;

    size_t length = strlen(buffer);

    // fgets never returns an empty string, so the line started with a NUL byte

    if (length == 0)
        return INPUT_ERROR;

    // A full buffer without a newline could be an exactly-full line or an
    // oversized one: peek one more character to tell the two apart

    if (length + 1 == size && buffer[length - 1] != '\n') {
        int ch = fgetc(stream);

        if (ch == EOF)
            return ferror(stream) ? INPUT_ERROR : INPUT_OK;

        if (ch == '\n')
            return INPUT_OK;

        while (ch != EOF && ch != '\n')
            ch = fgetc(stream);

        return INPUT_TOO_LONG;
    }

    if (buffer[length - 1] == '\n') {
        buffer[--length] = '\0';

        if (length > 0 && buffer[length - 1] == '\r')
            buffer[--length] = '\0';
    }

    return INPUT_OK;
}

InputResult promptString(FILE *in, FILE *out, const char *prompt, char *buffer, size_t size) {
    fprintf(out, "%s", prompt);

    if (fflush(out) == EOF)
        return INPUT_ERROR;

    InputResult result = readLine(in, buffer, size);

    if (result == INPUT_TOO_LONG)
        fprintf(out, "Input too long.\n");

    return result;
}

bool parseUint32(const char *str, uint32_t *out) {
    if (str == NULL || !isdigit((unsigned char)str[0]))
        return false;

    char *end;

    errno = 0;
    unsigned long value = strtoul(str, &end, 10);

    if (errno != 0 || *end != '\0' || value > UINT32_MAX)
        return false;

    *out = (uint32_t)value;
    return true;
}

bool parseDateTime(const char *str, DateTime *out) {
    unsigned year, month, day, hour, minute;

    if (sscanf(str, "%u-%u-%u %u:%u", &year, &month, &day, &hour, &minute) != 5)
        return false;

    // uint8_t fields would silently wrap on overflow, so check first

    if (year > UINT16_MAX || month > UINT8_MAX || day > UINT8_MAX || hour > UINT8_MAX || minute > UINT8_MAX)
        return false;

    out->year = (uint16_t)year;
    out->month = (uint8_t)month;
    out->day = (uint8_t)day;
    out->hour = (uint8_t)hour;
    out->minute = (uint8_t)minute;

    return isValidDateTime(out);
}

bool isValidUsername(const char *username) {
    size_t length = strlen(username);

    if (length == 0 || length > USERNAME_MAX)
        return false;

    for (size_t i = 0; i < length; i++) {
        unsigned char ch = (unsigned char)username[i];

        if (!isalnum(ch) && ch != '_')
            return false;
    }

    return true;
}

bool isValidPassword(const char *password) {
    size_t length = strlen(password);

    if (length == 0 || length > PASSWORD_MAX)
        return false;

    for (size_t i = 0; i < length; i++) {
        if (isspace((unsigned char)password[i]))
            return false;
    }

    return true;
}

bool isValidDateTime(const DateTime *date) {
    if (date->year == 0 || date->month < 1 || date->month > 12)
        return false;

    if (date->day < 1 || date->day > daysInMonth(date->month, date->year))
        return false;

    return date->hour <= 23 && date->minute <= 59;
}

bool isValidEventData(const EventData *data) {
    size_t nameLength = strlen(data->name);
    size_t placeLength = strlen(data->place);
    size_t descriptionLength = strlen(data->description);

    if (nameLength == 0 || nameLength > EVENT_NAME_MAX)
        return false;

    if (placeLength == 0 || placeLength > PLACE_MAX)
        return false;

    if (descriptionLength > DESCRIPTION_MAX)
        return false;

    if (data->visibility != EVENT_PUBLIC && data->visibility != EVENT_PRIVATE)
        return false;

    return isValidDateTime(&data->date);
}

bool isLeapYear(unsigned year) {
    return (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
}

unsigned daysInMonth(unsigned month, unsigned year) {
    static const unsigned days[] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };

    if (month < 1 || month > 12)
        return 0;

    if (month == 2 && isLeapYear(year))
        return 29;

    return days[month - 1];
}

void trimWhitespace(char *str) {
    size_t length = strlen(str);

    while (length > 0 && isspace((unsigned char)str[length - 1]))
        str[--length] = '\0';

    size_t start = 0;

    while (str[start] != '\0' && isspace((unsigned char)str[start]))
        start++;

    if (start > 0)
        memmove(str, str + start, length - start + 1);
}

void stripNewline(char *str) {
    size_t length = strlen(str);

    while (length > 0 && (str[length - 1] == '\n' || str[length - 1] == '\r'))
        str[--length] = '\0';
}

void toUpperCase(char *str) {
    for (size_t i = 0; str[i] != '\0'; i++)
        str[i] = (char)toupper((unsigned char)str[i]);
}

int compareDateTime(const DateTime *a, const DateTime *b) {
    if (a->year != b->year)
        return a->year < b->year ? -1 : 1;

    if (a->month != b->month)
        return a->month < b->month ? -1 : 1;

    if (a->day != b->day)
        return a->day < b->day ? -1 : 1;

    if (a->hour != b->hour)
        return a->hour < b->hour ? -1 : 1;

    if (a->minute != b->minute)
        return a->minute < b->minute ? -1 : 1;

    return 0;
}

bool formatDateTime(const DateTime *date, char *buffer, size_t size) {
    int written = snprintf(buffer, size, "%04u-%02u-%02u %02u:%02u",
                           (unsigned)date->year, (unsigned)date->month, (unsigned)date->day,
                           (unsigned)date->hour, (unsigned)date->minute);

    return written > 0 && (size_t)written < size;
}

const char *resultString(Result result) {
    switch (result) {
    case RESULT_OK: return "success";
    case RESULT_NOT_FOUND: return "not found";
    case RESULT_ALREADY_EXISTS: return "already exists";
    case RESULT_INVALID_INPUT: return "invalid input";
    case RESULT_INVALID_STATE: return "invalid state";
    case RESULT_PERMISSION_DENIED: return "permission denied";
    case RESULT_AUTH_FAILED: return "wrong username or password";
    case RESULT_NOT_LOGGED_IN: return "not logged in";
    case RESULT_ALREADY_LOGGED_IN: return "already logged in";
    case RESULT_OUT_OF_MEMORY: return "out of memory";
    case RESULT_ID_EXHAUSTED: return "id space exhausted";
    case RESULT_IO_ERROR: return "i/o error";
    case RESULT_CORRUPT_DATABASE: return "corrupt database";
    default: return "system error";
    }
}

const char *statusString(Status status) {
    switch (status) {
    case STATUS_PENDING: return "pending";
    case STATUS_ACCEPTED: return "accepted";
    default: return "rejected";
    }
}

const char *visibilityString(EventVisibility visibility) {
    return visibility == EVENT_PUBLIC ? "public" : "private";
}

const char *originString(ParticipationOrigin origin) {
    return origin == VIA_INVITATION ? "invitation" : "request";
}
