#ifndef EVENT_H
#define EVENT_H

#include "database.h"

/* CRUD */

Result createEvent(
    Database *db,
    UserId actorId,
    const EventData *data,
    EventId *outId
);

Result getEventById(
    Database *db,
    UserId actorId,
    EventId eventId,
    Event *out
);

Result updateEvent(
    Database *db,
    UserId actorId,
    EventId eventId,
    const EventData *data
);

Result deleteEvent(
    Database *db,
    UserId actorId,
    EventId eventId
);

/* All events visible to actorId: public, owned and attended */

Result listEvents(
    Database *db,
    UserId actorId,
    Event **out,
    size_t *count
);

/* Events owned by actorId */

Result listOwnedEvents(
    Database *db,
    UserId actorId,
    Event **out,
    size_t *count
);

/* Events attended by actorId */

Result listJoinedEvents(
    Database *db,
    UserId actorId,
    Event **out,
    size_t *count
);

#endif
