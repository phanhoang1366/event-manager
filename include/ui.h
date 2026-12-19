#ifndef UI_H
#define UI_H

#include "session.h"

/* Main interface */

void showWelcome(Session *s);

void showHelp(Session *s);

void showPrompt(Session *s);

void handleCommand(Session *s, char *input);

void printResult(Session *s, Result result);

/* Accounts */

void uiRegister(Session *s);

void uiLogin(Session *s);

void uiLogout(Session *s);

void uiProfile(Session *s);

void uiChangeUsername(Session *s);

void uiChangePassword(Session *s);

void uiDeleteAccount(Session *s);

/* Events */

void uiListEvents(Session *s);

void uiViewEvent(Session *s);

void uiCreateEvent(Session *s);

void uiEditEvent(Session *s);

void uiDeleteEvent(Session *s);

void uiListOwnedEvents(Session *s);

void uiListJoinedEvents(Session *s);

/* Friendships */

void uiListFriends(Session *s);

void uiSendFriendRequest(Session *s);

void uiListFriendRequests(Session *s);

void uiAcceptFriendRequest(Session *s);

void uiRejectFriendRequest(Session *s);

void uiUnfriend(Session *s);

/* Event participation */

void uiInviteToEvent(Session *s);

void uiListInvitations(Session *s);

void uiAcceptInvitation(Session *s);

void uiRejectInvitation(Session *s);

void uiRequestJoin(Session *s);

void uiListJoinRequests(Session *s);

void uiApproveJoinRequest(Session *s);

void uiRejectJoinRequest(Session *s);

void uiLeaveEvent(Session *s);

void uiListAttendees(Session *s);

/* Display helpers */

void printUser(Session *s, const UserInfo *user);

void printEvent(Session *s, const Event *event);

void printEventSummary(Session *s, const Event *event);

void printParticipation(
    Session *s,
    const Participation *participation
);

#endif
