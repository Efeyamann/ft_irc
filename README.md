*This project has been created as part of the 42 curriculum by esir, rakman.*

# ft_irc

## Description

`ircserv` is a small IRC server written in C++98. Real IRC clients (our reference client is **irssi**) can connect to it, authenticate with a password, pick a nickname and username, join channels, and exchange channel and private messages.

The goal of the project is to understand how a text protocol over TCP works and how a single-threaded server can serve many clients at once with non-blocking sockets and one `poll()` loop.

Overview:

- One process, no `fork`, no threads. Every socket is non-blocking.
- A single `poll()` call watches the listening socket and every client, for reading and for writing.
- Incoming bytes are buffered per client until a full line (`\n`, with an optional `\r`) arrives, so commands split across several packets are rebuilt correctly.
- Replies are never sent directly: they are queued in the client's output buffer and written when `poll()` reports the socket writable.
- Channel operators and regular users, with the operator commands `KICK`, `INVITE`, `TOPIC` and `MODE` (`i`, `t`, `k`, `o`, `l`).

Supported commands: `PASS`, `NICK`, `USER`, `CAP` (empty list), `PING`, `PONG`, `QUIT`, `JOIN`, `PART`, `PRIVMSG`, `NOTICE`, `KICK`, `INVITE`, `TOPIC`, `MODE`, `WHO` (end reply only).

## Instructions

Build (Linux or macOS, any C++98 compiler):

```bash
make
```

Run:

```bash
./ircserv <port> <password>
```

- `port`: TCP port to listen on (1–65535), e.g. `6667`.
- `password`: password every client must send with `PASS` before registering.

Stop the server with `Ctrl+C`; all sockets are closed and memory is freed.

Connect with irssi:

```
/connect localhost 6667 <password>
/join #channel
/msg someone hello
```

Connect with netcat (`-C` sends `\r\n` line endings):

```bash
nc -C 127.0.0.1 6667
```

```
PASS <password>
NICK alice
USER alice 0 * :Alice
JOIN #test
PRIVMSG #test :hello
```

Partial data test: type `com`, press `Ctrl+D`, type `man`, `Ctrl+D`, then `d` and Enter. The server joins the pieces and handles one `command` line.

Channel modes (operator only):

| Mode | Effect |
|------|--------|
| `+i` / `-i` | invite-only channel on / off |
| `+t` / `-t` | only operators may change the topic / everyone may |
| `+k <key>` / `-k` | set / remove the channel key |
| `+o <nick>` / `-o <nick>` | give / take operator status |
| `+l <n>` / `-l` | set / remove the user limit |

The first user to join a channel becomes its operator. Several modes can be set in one command, e.g. `MODE #test +ik secret`.

Make rules: `all`, `ircserv`, `clean`, `fclean`, `re`. Compiled with `c++ -Wall -Wextra -Werror -std=c++98`.

## Resources

- [RFC 1459 – Internet Relay Chat Protocol](https://www.rfc-editor.org/rfc/rfc1459)
- [RFC 2812 – IRC: Client Protocol](https://www.rfc-editor.org/rfc/rfc2812)
- [Modern IRC Client Protocol (ircdocs)](https://modern.ircdocs.horse/) – numerics and message formats
- [Beej's Guide to Network Programming](https://beej.us/guide/bgnet/) – sockets, `poll()`
- `man 2 poll`, `man 2 socket`, `man 2 recv`, `man 2 send`
- The `bircd` example provided with the subject (select-based C server skeleton)
