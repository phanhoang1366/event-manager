# Event Management System

Course project: a TCP event management server written in C11 with POSIX sockets and
pthreads. Clients connect with netcat and drive the whole system through a simple
line-based command interface.

```bash
make run          # server on port 8080
make run ARGS=--local   # not supported by this target, use:
./event-manager --local # local console mode for development
```

Connect with a second terminal:

```text
$ nc localhost 8080

Event Management Server v1.0
Type HELP for available commands.

guest> register
Username: alice
Password: alice123
Registered as user 1.

guest> login
Username: alice
Password: alice123
Logged in successfully.

alice> create
Name: Programming Workshop
Date (YYYY-MM-DD HH:MM): 2026-12-20 10:00
Place: Room 101
Visibility (public/private): public
Description: Bring your laptop.
Created event 1.
```

## Commands

| Area | Commands |
|---|---|
| Account | `register` `login` `logout` `profile` `rename` `passwd` `delaccount` |
| Events | `events` `mine` `joined` `view` `create` `edit` `delevent` |
| Friends | `friends` `request` `frequests` `accept` `reject` `unfriend` |
| Participation | `invite` `invitations` `acceptinvite` `rejectinvite` `join` `requests` `approve` `deny` `attendees` `leave` |
| Session | `help` `quit` |

Public events can be joined by request (`join`, owner approves with `approve`) and
attendees may invite their friends. Private events are invisible to strangers; the
owner invites anyone, invitees accept with `acceptinvite`.

## Design

- One shared in-memory database, one mutex around it, persistent integer IDs.
- One thread per client, sessions read and write through buffered `FILE *` streams
  (`fdopen` on the socket, the write side uses `dup()` so both streams close cleanly).
- One logging thread fed by a producer-consumer queue, writing `data/activity.log`.
- Binary persistence in `data/database.bin`: an `EVDB` header with counts and next
  IDs, then raw record arrays; saves go through `data/database.tmp` + `rename()`.
- Public database functions acquire the mutex, internal ones (declared in
  `src/database_internal.h`) assume it is held; listings return malloc'd snapshots.

Run the end-to-end checks (needs `nc` and a free port 8080, does not touch `data/`):

```bash
make test
```

Run the sanitizers during development:

```bash
gcc -std=c11 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -g -O1 \
    -fsanitize=address,undefined -pthread -Iinclude src/*.c -o event-manager-asan
gcc -std=c11 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -g -O1 \
    -fsanitize=thread -pthread -Iinclude src/*.c -o event-manager-tsan
```
