#include "ui.h"
#include "config.h"
#include "event.h"
#include "friendship.h"
#include "logger.h"
#include "participation.h"
#include "session.h"
#include "user.h"
#include "utils.h"

#include <stdlib.h>
#include <string.h>

static bool requireLogin(Session *s) {
    if (isLoggedIn(s))
        return true;

    fprintf(s->out, "Not logged in.\n");
    return false;
}

static bool promptUint32(Session *s, const char *prompt, uint32_t *out) {
    char buffer[32];

    return promptString(s->in, s->out, prompt, buffer, sizeof(buffer)) == INPUT_OK &&
           parseUint32(buffer, out);
}

// Prompts for a required string and copies it into a fixed capacity field

static bool promptField(Session *s, const char *prompt, char *target, size_t capacity) {
    char buffer[DESCRIPTION_MAX + 2];

    if (promptString(s->in, s->out, prompt, buffer, capacity + 2) != INPUT_OK)
        return false;

    if (strlen(buffer) > capacity) {
        fprintf(s->out, "Too long, maximum %zu characters.\n", capacity);
        return false;
    }

    strcpy(target, buffer);
    return true;
}

// Like promptField but an empty line keeps the current value, for editing

static bool promptOptional(Session *s, const char *prompt, char *target, size_t capacity) {
    char buffer[DESCRIPTION_MAX + 2];

    if (promptString(s->in, s->out, prompt, buffer, capacity + 2) != INPUT_OK)
        return false;

    if (buffer[0] == '\0')
        return true;

    if (strlen(buffer) > capacity) {
        fprintf(s->out, "Too long, maximum %zu characters.\n", capacity);
        return false;
    }

    strcpy(target, buffer);
    return true;
}

static bool promptUsername(Session *s, const char *prompt, UserInfo *out) {
    char username[USERNAME_MAX + 2];

    if (promptString(s->in, s->out, prompt, username, sizeof(username)) != INPUT_OK)
        return false;

    return getUserByName(s->db, username, out) == RESULT_OK;
}

static int compareEventDate(const void *a, const void *b) {
    return compareDateTime(&((const Event *)a)->date, &((const Event *)b)->date);
}

static void printUserList(Session *s, UserInfo *users, size_t count) {
    fprintf(s->out, "\n%-4s %s\n", "ID", "USERNAME");

    for (size_t i = 0; i < count; i++)
        printUser(s, &users[i]);

    if (count == 0)
        fprintf(s->out, "(none)\n");
}

static void printEventList(Session *s, Event *events, size_t count) {
    fprintf(s->out, "\n%-4s %-32s %-8s %-12s %-16s\n",
            "ID", "NAME", "ACCESS", "OWNER", "DATE");

    if (count > 0)
        qsort(events, count, sizeof(Event), compareEventDate);

    for (size_t i = 0; i < count; i++)
        printEventSummary(s, &events[i]);

    if (count == 0)
        fprintf(s->out, "(no events)\n");
}

void showWelcome(Session *s) {
    fprintf(s->out, "\nEvent Management Server v1.0\n");
    fprintf(s->out, "Type HELP for available commands.\n\n");
}

void showHelp(Session *s) {
    fprintf(s->out, "\nCommands:\n");
    fprintf(s->out, "  help                          Show this list\n");
    fprintf(s->out, "  register, login, logout       Account access\n");
    fprintf(s->out, "  profile                       Show your account\n");
    fprintf(s->out, "  rename, passwd                Change username / password\n");
    fprintf(s->out, "  delaccount                    Delete your account\n");
    fprintf(s->out, "  events, mine, joined, view    Browse events\n");
    fprintf(s->out, "  create, edit, delevent        Manage your events\n");
    fprintf(s->out, "  friends, request, frequests   Friends\n");
    fprintf(s->out, "  accept, reject, unfriend      Friends\n");
    fprintf(s->out, "  invite, invitations           Event invitations\n");
    fprintf(s->out, "  acceptinvite, rejectinvite    Event invitations\n");
    fprintf(s->out, "  join, requests                Join public events\n");
    fprintf(s->out, "  approve, deny                 Approve or deny join requests\n");
    fprintf(s->out, "  attendees, leave              Event membership\n");
    fprintf(s->out, "  quit                          Disconnect\n\n");
}

void showPrompt(Session *s) {
    UserInfo info;

    if (isLoggedIn(s) && getUserById(s->db, s->currentUser, &info) == RESULT_OK)
        fprintf(s->out, "%s> ", info.username);
    else
        fprintf(s->out, "guest> ");
}

void printResult(Session *s, Result result) {
    if (result != RESULT_OK)
        fprintf(s->out, "Error: %s.\n", resultString(result));
}

void printUser(Session *s, const UserInfo *user) {
    fprintf(s->out, "%-4u %s\n", (unsigned)user->id, user->username);
}

void printEventSummary(Session *s, const Event *event) {
    UserInfo owner;
    char date[32];

    formatDateTime(&event->date, date, sizeof(date));

    const char *ownerName = "?";

    if (getUserById(s->db, event->ownerId, &owner) == RESULT_OK)
        ownerName = owner.username;

    fprintf(s->out, "%-4u %-32s %-8s %-12s %-16s\n",
            (unsigned)event->id, event->name, visibilityString(event->visibility), ownerName, date);
}

void printEvent(Session *s, const Event *event) {
    char date[32];

    formatDateTime(&event->date, date, sizeof(date));

    fprintf(s->out, "ID:          %u\n", (unsigned)event->id);
    fprintf(s->out, "Name:        %s\n", event->name);
    fprintf(s->out, "Owner:       %u\n", (unsigned)event->ownerId);
    fprintf(s->out, "Date:        %s\n", date);
    fprintf(s->out, "Place:       %s\n", event->place);
    fprintf(s->out, "Visibility:  %s\n", visibilityString(event->visibility));
    fprintf(s->out, "Description: %s\n", event->description);
}

void printParticipation(Session *s, const Participation *participation) {
    Event event;
    UserInfo user;
    UserInfo inviter;

    const char *eventName = "?";
    const char *userName = "?";
    char inviterText[USERNAME_MAX + 16] = "";

    if (getEventById(s->db, s->currentUser, participation->eventId, &event) == RESULT_OK)
        eventName = event.name;

    if (getUserById(s->db, participation->userId, &user) == RESULT_OK)
        userName = user.username;

    if (participation->inviterId != INVALID_ID &&
        getUserById(s->db, participation->inviterId, &inviter) == RESULT_OK)
        snprintf(inviterText, sizeof(inviterText), ", invited by %s", inviter.username);

    fprintf(s->out, "Event %-4u (%s)  user %-4u (%s)  %s, %s%s\n",
            (unsigned)participation->eventId, eventName,
            (unsigned)participation->userId, userName,
            originString(participation->origin), statusString(participation->status), inviterText);
}

void uiRegister(Session *s) {
    char username[USERNAME_MAX + 2];
    char password[PASSWORD_MAX + 2];

    if (promptString(s->in, s->out, "Username: ", username, sizeof(username)) != INPUT_OK)
        return;

    if (promptString(s->in, s->out, "Password: ", password, sizeof(password)) != INPUT_OK)
        return;

    UserId id;

    Result result = registerUser(s->db, username, password, &id);

    if (result == RESULT_OK) {
        fprintf(s->out, "Registered as user %u.\n", (unsigned)id);
        logMessage(LOG_INFO, INVALID_ID, "Registered user '%s'", username);
    } else {
        printResult(s, result);
    }
}

void uiLogin(Session *s) {
    char username[USERNAME_MAX + 2];
    char password[PASSWORD_MAX + 2];

    if (promptString(s->in, s->out, "Username: ", username, sizeof(username)) != INPUT_OK)
        return;

    if (promptString(s->in, s->out, "Password: ", password, sizeof(password)) != INPUT_OK)
        return;

    Result result = login(s, username, password);

    if (result == RESULT_OK) {
        fprintf(s->out, "Logged in successfully.\n");
        logMessage(LOG_INFO, s->currentUser, "Logged in as '%s'", username);
    } else {
        printResult(s, result);
        logMessage(LOG_WARNING, INVALID_ID, "Failed login for '%s'", username);
    }
}

void uiLogout(Session *s) {
    if (!requireLogin(s))
        return;

    logMessage(LOG_INFO, s->currentUser, "Logged out");
    logout(s);
    fprintf(s->out, "Logged out.\n");
}

void uiProfile(Session *s) {
    if (!requireLogin(s))
        return;

    UserInfo info;

    if (getUserById(s->db, s->currentUser, &info) != RESULT_OK) {
        printResult(s, RESULT_NOT_FOUND);
        return;
    }

    fprintf(s->out, "ID:       %u\n", (unsigned)info.id);
    fprintf(s->out, "Username: %s\n", info.username);
}

void uiChangeUsername(Session *s) {
    if (!requireLogin(s))
        return;

    char username[USERNAME_MAX + 2];

    if (promptString(s->in, s->out, "New username: ", username, sizeof(username)) != INPUT_OK)
        return;

    Result result = changeUsername(s->db, s->currentUser, username);

    if (result == RESULT_OK) {
        fprintf(s->out, "Username changed.\n");
        logMessage(LOG_INFO, s->currentUser, "Changed username to '%s'", username);
    } else {
        printResult(s, result);
    }
}

void uiChangePassword(Session *s) {
    if (!requireLogin(s))
        return;

    char oldPassword[PASSWORD_MAX + 2];
    char newPassword[PASSWORD_MAX + 2];

    if (promptString(s->in, s->out, "Old password: ", oldPassword, sizeof(oldPassword)) != INPUT_OK)
        return;

    if (promptString(s->in, s->out, "New password: ", newPassword, sizeof(newPassword)) != INPUT_OK)
        return;

    Result result = changePassword(s->db, s->currentUser, oldPassword, newPassword);

    if (result == RESULT_OK) {
        fprintf(s->out, "Password changed.\n");
        logMessage(LOG_INFO, s->currentUser, "Changed password");
    } else {
        printResult(s, result);
    }
}

void uiDeleteAccount(Session *s) {
    if (!requireLogin(s))
        return;

    char confirm[16];

    if (promptString(s->in, s->out,
                     "This removes your events and friendships. Type YES to confirm: ",
                     confirm, sizeof(confirm)) != INPUT_OK)
        return;

    if (strcmp(confirm, "YES") != 0) {
        fprintf(s->out, "Cancelled.\n");
        return;
    }

    UserId userId = s->currentUser;

    Result result = deleteUser(s->db, userId);

    if (result == RESULT_OK) {
        logout(s);
        fprintf(s->out, "Account deleted.\n");
        logMessage(LOG_INFO, INVALID_ID, "Deleted account of user %u", (unsigned)userId);
    } else {
        printResult(s, result);
    }
}

void uiListEvents(Session *s) {
    if (!requireLogin(s))
        return;

    Event *events = NULL;
    size_t count = 0;

    Result result = listEvents(s->db, s->currentUser, &events, &count);

    if (result != RESULT_OK) {
        printResult(s, result);
        return;
    }

    printEventList(s, events, count);
    free(events);
}

void uiListOwnedEvents(Session *s) {
    if (!requireLogin(s))
        return;

    Event *events = NULL;
    size_t count = 0;

    Result result = listOwnedEvents(s->db, s->currentUser, &events, &count);

    if (result != RESULT_OK) {
        printResult(s, result);
        return;
    }

    printEventList(s, events, count);
    free(events);
}

void uiListJoinedEvents(Session *s) {
    if (!requireLogin(s))
        return;

    Event *events = NULL;
    size_t count = 0;

    Result result = listJoinedEvents(s->db, s->currentUser, &events, &count);

    if (result != RESULT_OK) {
        printResult(s, result);
        return;
    }

    printEventList(s, events, count);
    free(events);
}

void uiViewEvent(Session *s) {
    if (!requireLogin(s))
        return;

    uint32_t id;

    if (!promptUint32(s, "Event ID: ", &id)) {
        fprintf(s->out, "Invalid event id.\n");
        return;
    }

    Event event;

    Result result = getEventById(s->db, s->currentUser, id, &event);

    if (result == RESULT_OK)
        printEvent(s, &event);
    else
        printResult(s, result);
}

void uiCreateEvent(Session *s) {
    if (!requireLogin(s))
        return;

    EventData data = {0};
    char line[64];

    if (!promptField(s, "Name: ", data.name, EVENT_NAME_MAX))
        return;

    if (promptString(s->in, s->out, "Date (YYYY-MM-DD HH:MM): ", line, sizeof(line)) != INPUT_OK)
        return;

    if (!parseDateTime(line, &data.date)) {
        fprintf(s->out, "Invalid date.\n");
        return;
    }

    if (!promptField(s, "Place: ", data.place, PLACE_MAX))
        return;

    if (promptString(s->in, s->out, "Visibility (public/private): ", line, sizeof(line)) != INPUT_OK)
        return;

    toUpperCase(line);

    if (strcmp(line, "PUBLIC") == 0) {
        data.visibility = EVENT_PUBLIC;
    } else if (strcmp(line, "PRIVATE") == 0) {
        data.visibility = EVENT_PRIVATE;
    } else {
        fprintf(s->out, "Invalid visibility.\n");
        return;
    }

    if (!promptField(s, "Description: ", data.description, DESCRIPTION_MAX))
        return;

    EventId id;

    Result result = createEvent(s->db, s->currentUser, &data, &id);

    if (result == RESULT_OK) {
        fprintf(s->out, "Created event %u.\n", (unsigned)id);
        logMessage(LOG_INFO, s->currentUser, "Created event %u", (unsigned)id);
    } else {
        printResult(s, result);
    }
}

void uiEditEvent(Session *s) {
    if (!requireLogin(s))
        return;

    uint32_t id;

    if (!promptUint32(s, "Event ID: ", &id)) {
        fprintf(s->out, "Invalid event id.\n");
        return;
    }

    Event event;

    Result result = getEventById(s->db, s->currentUser, id, &event);

    if (result != RESULT_OK) {
        printResult(s, result);
        return;
    }

    printEvent(s, &event);
    fprintf(s->out, "Press Enter to keep the current value.\n");

    EventData data;

    strcpy(data.name, event.name);
    strcpy(data.place, event.place);
    strcpy(data.description, event.description);
    data.date = event.date;
    data.visibility = event.visibility;

    char buffer[DESCRIPTION_MAX + 2];

    if (!promptOptional(s, "Name: ", data.name, EVENT_NAME_MAX))
        return;

    if (promptString(s->in, s->out, "Date (YYYY-MM-DD HH:MM): ", buffer, sizeof(buffer)) != INPUT_OK)
        return;

    if (buffer[0] != '\0' && !parseDateTime(buffer, &data.date)) {
        fprintf(s->out, "Invalid date.\n");
        return;
    }

    if (!promptOptional(s, "Place: ", data.place, PLACE_MAX))
        return;

    if (promptString(s->in, s->out, "Visibility (public/private): ", buffer, sizeof(buffer)) != INPUT_OK)
        return;

    if (buffer[0] != '\0') {
        toUpperCase(buffer);

        if (strcmp(buffer, "PUBLIC") == 0) {
            data.visibility = EVENT_PUBLIC;
        } else if (strcmp(buffer, "PRIVATE") == 0) {
            data.visibility = EVENT_PRIVATE;
        } else {
            fprintf(s->out, "Invalid visibility.\n");
            return;
        }
    }

    if (!promptOptional(s, "Description: ", data.description, DESCRIPTION_MAX))
        return;

    result = updateEvent(s->db, s->currentUser, id, &data);

    if (result == RESULT_OK) {
        fprintf(s->out, "Event %u updated.\n", (unsigned)id);
        logMessage(LOG_INFO, s->currentUser, "Updated event %u", (unsigned)id);
    } else {
        printResult(s, result);
    }
}

void uiDeleteEvent(Session *s) {
    if (!requireLogin(s))
        return;

    uint32_t id;

    if (!promptUint32(s, "Event ID: ", &id)) {
        fprintf(s->out, "Invalid event id.\n");
        return;
    }

    Result result = deleteEvent(s->db, s->currentUser, id);

    if (result == RESULT_OK) {
        fprintf(s->out, "Event %u deleted.\n", (unsigned)id);
        logMessage(LOG_INFO, s->currentUser, "Deleted event %u", id);
    } else {
        printResult(s, result);
    }
}

void uiListFriends(Session *s) {
    if (!requireLogin(s))
        return;

    UserInfo *users = NULL;
    size_t count = 0;

    Result result = listFriends(s->db, s->currentUser, &users, &count);

    if (result != RESULT_OK) {
        printResult(s, result);
        return;
    }

    printUserList(s, users, count);
    free(users);
}

void uiListFriendRequests(Session *s) {
    if (!requireLogin(s))
        return;

    UserInfo *users = NULL;
    size_t count = 0;

    Result result = listIncomingFriendRequests(s->db, s->currentUser, &users, &count);

    if (result != RESULT_OK) {
        printResult(s, result);
        return;
    }

    fprintf(s->out, "\nIncoming friend requests:\n");
    printUserList(s, users, count);
    free(users);

    users = NULL;
    count = 0;

    result = listOutgoingFriendRequests(s->db, s->currentUser, &users, &count);

    if (result != RESULT_OK) {
        printResult(s, result);
        return;
    }

    fprintf(s->out, "Outgoing friend requests:\n");
    printUserList(s, users, count);
    free(users);
}

void uiSendFriendRequest(Session *s) {
    if (!requireLogin(s))
        return;

    UserInfo info;

    if (!promptUsername(s, "Username: ", &info)) {
        fprintf(s->out, "No such user.\n");
        return;
    }

    Result result = sendFriendRequest(s->db, s->currentUser, info.id);

    if (result == RESULT_OK) {
        fprintf(s->out, "Friend request sent to %s.\n", info.username);
        logMessage(LOG_INFO, s->currentUser, "Sent friend request to user %u", (unsigned)info.id);
    } else {
        printResult(s, result);
    }
}

void uiAcceptFriendRequest(Session *s) {
    if (!requireLogin(s))
        return;

    UserInfo info;

    if (!promptUsername(s, "Username: ", &info)) {
        fprintf(s->out, "No such user.\n");
        return;
    }

    Result result = acceptFriendRequest(s->db, s->currentUser, info.id);

    if (result == RESULT_OK) {
        fprintf(s->out, "%s is now your friend.\n", info.username);
        logMessage(LOG_INFO, s->currentUser, "Accepted friend request from user %u", (unsigned)info.id);
    } else {
        printResult(s, result);
    }
}

void uiRejectFriendRequest(Session *s) {
    if (!requireLogin(s))
        return;

    UserInfo info;

    if (!promptUsername(s, "Username: ", &info)) {
        fprintf(s->out, "No such user.\n");
        return;
    }

    Result result = rejectFriendRequest(s->db, s->currentUser, info.id);

    if (result == RESULT_OK) {
        fprintf(s->out, "Friend request from %s rejected.\n", info.username);
        logMessage(LOG_INFO, s->currentUser, "Rejected friend request from user %u", (unsigned)info.id);
    } else {
        printResult(s, result);
    }
}

void uiUnfriend(Session *s) {
    if (!requireLogin(s))
        return;

    UserInfo info;

    if (!promptUsername(s, "Username: ", &info)) {
        fprintf(s->out, "No such user.\n");
        return;
    }

    Result result = unfriend(s->db, s->currentUser, info.id);

    if (result == RESULT_OK) {
        fprintf(s->out, "%s removed from your friends.\n", info.username);
        logMessage(LOG_INFO, s->currentUser, "Unfriended user %u", (unsigned)info.id);
    } else {
        printResult(s, result);
    }
}

void uiInviteToEvent(Session *s) {
    if (!requireLogin(s))
        return;

    uint32_t id;

    if (!promptUint32(s, "Event ID: ", &id)) {
        fprintf(s->out, "Invalid event id.\n");
        return;
    }

    UserInfo info;

    if (!promptUsername(s, "Username: ", &info)) {
        fprintf(s->out, "No such user.\n");
        return;
    }

    Result result = sendEventInvitation(s->db, s->currentUser, info.id, id);

    if (result == RESULT_OK) {
        fprintf(s->out, "Invitation sent to %s.\n", info.username);
        logMessage(LOG_INFO, s->currentUser, "Invited user %u to event %u", (unsigned)info.id, id);
    } else {
        printResult(s, result);
    }
}

void uiListInvitations(Session *s) {
    if (!requireLogin(s))
        return;

    Participation *items = NULL;
    size_t count = 0;

    Result result = listEventInvitations(s->db, s->currentUser, &items, &count);

    if (result != RESULT_OK) {
        printResult(s, result);
        return;
    }

    fprintf(s->out, "\nPending invitations:\n");

    for (size_t i = 0; i < count; i++)
        printParticipation(s, &items[i]);

    if (count == 0)
        fprintf(s->out, "(none)\n");

    free(items);
}

void uiAcceptInvitation(Session *s) {
    if (!requireLogin(s))
        return;

    uint32_t id;

    if (!promptUint32(s, "Event ID: ", &id)) {
        fprintf(s->out, "Invalid event id.\n");
        return;
    }

    Result result = acceptEventInvitation(s->db, s->currentUser, id);

    if (result == RESULT_OK) {
        fprintf(s->out, "You are now attending event %u.\n", id);
        logMessage(LOG_INFO, s->currentUser, "Accepted invitation to event %u", id);
    } else {
        printResult(s, result);
    }
}

void uiRejectInvitation(Session *s) {
    if (!requireLogin(s))
        return;

    uint32_t id;

    if (!promptUint32(s, "Event ID: ", &id)) {
        fprintf(s->out, "Invalid event id.\n");
        return;
    }

    Result result = rejectEventInvitation(s->db, s->currentUser, id);

    if (result == RESULT_OK) {
        fprintf(s->out, "Invitation to event %u rejected.\n", id);
        logMessage(LOG_INFO, s->currentUser, "Rejected invitation to event %u", id);
    } else {
        printResult(s, result);
    }
}

void uiRequestJoin(Session *s) {
    if (!requireLogin(s))
        return;

    uint32_t id;

    if (!promptUint32(s, "Event ID: ", &id)) {
        fprintf(s->out, "Invalid event id.\n");
        return;
    }

    Result result = requestJoinEvent(s->db, s->currentUser, id);

    if (result == RESULT_OK) {
        fprintf(s->out, "Join request sent to event %u.\n", id);
        logMessage(LOG_INFO, s->currentUser, "Requested to join event %u", id);
    } else {
        printResult(s, result);
    }
}

void uiListJoinRequests(Session *s) {
    if (!requireLogin(s))
        return;

    uint32_t id;

    if (!promptUint32(s, "Event ID: ", &id)) {
        fprintf(s->out, "Invalid event id.\n");
        return;
    }

    Participation *items = NULL;
    size_t count = 0;

    Result result = listJoinRequests(s->db, s->currentUser, id, &items, &count);

    if (result != RESULT_OK) {
        printResult(s, result);
        return;
    }

    fprintf(s->out, "\nPending join requests:\n");

    for (size_t i = 0; i < count; i++)
        printParticipation(s, &items[i]);

    if (count == 0)
        fprintf(s->out, "(none)\n");

    free(items);
}

void uiApproveJoinRequest(Session *s) {
    if (!requireLogin(s))
        return;

    uint32_t id;

    if (!promptUint32(s, "Event ID: ", &id)) {
        fprintf(s->out, "Invalid event id.\n");
        return;
    }

    UserInfo info;

    if (!promptUsername(s, "Username: ", &info)) {
        fprintf(s->out, "No such user.\n");
        return;
    }

    Result result = approveJoinRequest(s->db, s->currentUser, info.id, id);

    if (result == RESULT_OK) {
        fprintf(s->out, "%s is now attending event %u.\n", info.username, id);
        logMessage(LOG_INFO, s->currentUser, "Approved join request of user %u for event %u",
                   (unsigned)info.id, id);
    } else {
        printResult(s, result);
    }
}

void uiRejectJoinRequest(Session *s) {
    if (!requireLogin(s))
        return;

    uint32_t id;

    if (!promptUint32(s, "Event ID: ", &id)) {
        fprintf(s->out, "Invalid event id.\n");
        return;
    }

    UserInfo info;

    if (!promptUsername(s, "Username: ", &info)) {
        fprintf(s->out, "No such user.\n");
        return;
    }

    Result result = rejectJoinRequest(s->db, s->currentUser, info.id, id);

    if (result == RESULT_OK) {
        fprintf(s->out, "Join request of %s denied.\n", info.username);
        logMessage(LOG_INFO, s->currentUser, "Denied join request of user %u for event %u",
                   (unsigned)info.id, id);
    } else {
        printResult(s, result);
    }
}

void uiLeaveEvent(Session *s) {
    if (!requireLogin(s))
        return;

    uint32_t id;

    if (!promptUint32(s, "Event ID: ", &id)) {
        fprintf(s->out, "Invalid event id.\n");
        return;
    }

    Result result = leaveEvent(s->db, s->currentUser, id);

    if (result == RESULT_OK) {
        fprintf(s->out, "Left event %u.\n", id);
        logMessage(LOG_INFO, s->currentUser, "Left event %u", id);
    } else {
        printResult(s, result);
    }
}

void uiListAttendees(Session *s) {
    if (!requireLogin(s))
        return;

    uint32_t id;

    if (!promptUint32(s, "Event ID: ", &id)) {
        fprintf(s->out, "Invalid event id.\n");
        return;
    }

    UserInfo *users = NULL;
    size_t count = 0;

    Result result = listAttendees(s->db, s->currentUser, id, &users, &count);

    if (result != RESULT_OK) {
        printResult(s, result);
        return;
    }

    printUserList(s, users, count);
    free(users);
}

void handleCommand(Session *s, char *input) {
    char command[32] = "";

    sscanf(input, "%31s", command);
    toUpperCase(command);

    UserId userId = s->currentUser;
    bool known = true;
    UserInfo info;

    if (isLoggedIn(s) && getUserById(s->db, s->currentUser, &info) != RESULT_OK) {
        fprintf(s->out, "Your account was deleted, you have been logged out.\n");
        logout(s);
    }

    if (strcmp(command, "HELP") == 0) {
        showHelp(s);
    } else if (strcmp(command, "REGISTER") == 0) {
        uiRegister(s);
    } else if (strcmp(command, "LOGIN") == 0) {
        uiLogin(s);
    } else if (strcmp(command, "LOGOUT") == 0) {
        uiLogout(s);
    } else if (strcmp(command, "PROFILE") == 0) {
        uiProfile(s);
    } else if (strcmp(command, "RENAME") == 0) {
        uiChangeUsername(s);
    } else if (strcmp(command, "PASSWD") == 0) {
        uiChangePassword(s);
    } else if (strcmp(command, "DELACCOUNT") == 0) {
        uiDeleteAccount(s);
    } else if (strcmp(command, "EVENTS") == 0) {
        uiListEvents(s);
    } else if (strcmp(command, "MINE") == 0) {
        uiListOwnedEvents(s);
    } else if (strcmp(command, "JOINED") == 0) {
        uiListJoinedEvents(s);
    } else if (strcmp(command, "VIEW") == 0) {
        uiViewEvent(s);
    } else if (strcmp(command, "CREATE") == 0) {
        uiCreateEvent(s);
    } else if (strcmp(command, "EDIT") == 0) {
        uiEditEvent(s);
    } else if (strcmp(command, "DELEVENT") == 0) {
        uiDeleteEvent(s);
    } else if (strcmp(command, "FRIENDS") == 0) {
        uiListFriends(s);
    } else if (strcmp(command, "REQUEST") == 0) {
        uiSendFriendRequest(s);
    } else if (strcmp(command, "FREQUESTS") == 0) {
        uiListFriendRequests(s);
    } else if (strcmp(command, "ACCEPT") == 0) {
        uiAcceptFriendRequest(s);
    } else if (strcmp(command, "REJECT") == 0) {
        uiRejectFriendRequest(s);
    } else if (strcmp(command, "UNFRIEND") == 0) {
        uiUnfriend(s);
    } else if (strcmp(command, "INVITE") == 0) {
        uiInviteToEvent(s);
    } else if (strcmp(command, "INVITATIONS") == 0) {
        uiListInvitations(s);
    } else if (strcmp(command, "ACCEPTINVITE") == 0) {
        uiAcceptInvitation(s);
    } else if (strcmp(command, "REJECTINVITE") == 0) {
        uiRejectInvitation(s);
    } else if (strcmp(command, "JOIN") == 0) {
        uiRequestJoin(s);
    } else if (strcmp(command, "REQUESTS") == 0) {
        uiListJoinRequests(s);
    } else if (strcmp(command, "APPROVE") == 0) {
        uiApproveJoinRequest(s);
    } else if (strcmp(command, "DENY") == 0) {
        uiRejectJoinRequest(s);
    } else if (strcmp(command, "LEAVE") == 0) {
        uiLeaveEvent(s);
    } else if (strcmp(command, "ATTENDEES") == 0) {
        uiListAttendees(s);
    } else if (strcmp(command, "QUIT") == 0 || strcmp(command, "EXIT") == 0) {
        fprintf(s->out, "Goodbye!\n");
        s->active = false;
    } else {
        fprintf(s->out, "Unknown command. Type HELP for a list.\n");
        known = false;
    }

    // Never log the raw input, it may contain a password

    if (known)
        logMessage(LOG_DEBUG, userId, "Command from %s: %s", s->address, command);
    else
        logMessage(LOG_DEBUG, userId, "Unknown command from %s", s->address);
}
