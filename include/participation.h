#ifndef PARTICIPATION_H
#define PARTICIPATION_H

#include "database.h"

/* Invitations */

Result sendEventInvitation(
    Database *db,
    UserId senderId,
    UserId receiverId,
    EventId eventId
);

Result acceptEventInvitation(
    Database *db,
    UserId receiverId,
    EventId eventId
);

Result rejectEventInvitation(
    Database *db,
    UserId receiverId,
    EventId eventId
);

Result cancelEventInvitation(
    Database *db,
    UserId senderId,
    UserId receiverId,
    EventId eventId
);

/* Join requests, public events only */

Result requestJoinEvent(
    Database *db,
    UserId userId,
    EventId eventId
);

Result approveJoinRequest(
    Database *db,
    UserId actorId,
    UserId requesterId,
    EventId eventId
);

Result rejectJoinRequest(
    Database *db,
    UserId actorId,
    UserId requesterId,
    EventId eventId
);

Result cancelJoinRequest(
    Database *db,
    UserId userId,
    EventId eventId
);

/* Membership */

Result leaveEvent(
    Database *db,
    UserId userId,
    EventId eventId
);

Result removeAttendee(
    Database *db,
    UserId actorId,
    UserId attendeeId,
    EventId eventId
);

bool isAttending(
    Database *db,
    UserId userId,
    EventId eventId
);

/* Listings */

Result listAttendees(
    Database *db,
    UserId actorId,
    EventId eventId,
    UserInfo **out,
    size_t *count
);

/* Pending invitations received by userId */

Result listEventInvitations(
    Database *db,
    UserId userId,
    Participation **out,
    size_t *count
);

/* Pending join requests for an event, owner only */

Result listJoinRequests(
    Database *db,
    UserId actorId,
    EventId eventId,
    Participation **out,
    size_t *count
);

/* Pending join requests sent by userId */

Result listMyJoinRequests(
    Database *db,
    UserId userId,
    Participation **out,
    size_t *count
);

#endif
