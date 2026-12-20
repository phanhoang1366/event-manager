#!/bin/sh
# End-to-end checks. Usage: sh tests/run.sh ./event-manager
# Needs nc and a free port 8080. Runs in a temporary directory, never in data/.

[ -x "$1" ] || { echo "usage: $0 path/to/event-manager" >&2; exit 2; }

bin=$(cd "$(dirname "$1")" && pwd)/$(basename "$1")
work=$(mktemp -d) || exit 2
server=
failed=0

trap 'stop; cd /; rm -rf "$work"' EXIT
trap 'exit 2' INT TERM
cd "$work" || exit 2

lines() { printf '%s\n' "$@"; }
client() { nc 127.0.0.1 8080; }
fresh() { rm -rf data; }

# Fails when the server does not stay up. A busy port aborts the whole run:
# otherwise the clients below would talk to somebody else's server.

start() {
    "$bin" >server.log 2>&1 &
    server=$!
    sleep 1
    kill -0 "$server" 2>/dev/null && return 0

    server=
    if grep -q '^bind:' server.log; then
        echo "Port 8080 is in use. Stop the other server first." >&2
        exit 2
    fi
    return 1
}

stop() {
    [ -n "$server" ] || return 0
    kill "$server" 2>/dev/null
    wait "$server"
    server=
}

result() { # status, name
    if [ "$1" -eq 0 ]; then
        echo "ok    $2"
    else
        echo "FAIL  $2"
        failed=1
    fi
}

must_start() { start || { cat server.log >&2; exit 2; }; }

# Happy path, including a restart

fresh; must_start
lines register alice pw1 register bob pw2 login alice pw1 \
    create Workshop "2026-12-20 10:00" "Room 101" public desc quit | client >/dev/null
lines login bob pw2 join 1 quit | client >/dev/null
lines login alice pw1 approve 1 bob quit | client >/dev/null
stop
start && lines login alice pw1 attendees 1 quit | client >out
stop
grep -q '^1 *alice$' out && grep -q '^2 *bob$' out
result $? "create, join, approve, restart"

# An account deleted from one session while another session still uses it

fresh; must_start
lines register carol pw register dave pw quit | client >/dev/null
{ lines login carol pw; sleep 2; lines login dave pw profile quit; } | client >out &
other=$!
sleep 1
lines login carol pw delaccount YES quit | client >/dev/null
wait "$other"
stop
grep -q 'Username: dave$' out
result $? "deleted account: other session is logged out"

deleted_while_typing() { # name, first part of the command, rest of the command
    fresh; must_start
    lines register erin pw login erin pw \
        create Party "2026-12-20 10:00" Home public x quit | client >/dev/null
    lines register carol pw quit | client >/dev/null
    { lines login carol pw; printf "$2"; sleep 2; printf "$3"; lines quit; } | client >out &
    other=$!
    sleep 1
    lines login carol pw delaccount YES quit | client >/dev/null
    wait "$other"
    stop
    start && grep -q 'not logged in' out
    result $? "$1"
    stop
}

deleted_while_typing "deleted account: create is refused, server restarts" \
    'create\nGhost\n' '2026-12-20 10:00\nNowhere\npublic\nx\n'
deleted_while_typing "deleted account: join is refused, server restarts" \
    'join\n' '1\n'

# A line that starts with a NUL byte ends the session without a crash

fresh
printf '\000\nhelp\nquit\n' | "$bin" --local >out 2>&1
[ $? -eq 0 ] && ! grep -q 'Commands:' out
result $? "NUL byte at the start of a line"

# A database that exists but cannot be opened. A symlink loop fails even for root.

fresh; mkdir data
ln -s database.bin data/database.bin
lines register eve pw quit | "$bin" --local >out 2>&1
[ $? -ne 0 ] && [ -L data/database.bin ]
result $? "unreadable database is not overwritten"

# Passwords typed where a command is expected stay out of the log

fresh
lines register aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa SecretOne \
    "login alice SecretTwo" x y quit | "$bin" --local >out 2>&1
grep -q 'Input too long' out && grep -q LOGIN data/activity.log &&
    ! grep -q Secret data/activity.log
result $? "passwords are not logged"

exit $failed
