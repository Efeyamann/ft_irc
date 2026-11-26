*This project has been created as part of the 42 curriculum by esir, rakman.*

# ft_irc

## Description

`ircserv` is a single-threaded, non-blocking Internet Relay Chat (IRC) server written in **C++98** from scratch using POSIX sockets and a single `poll()` event loop. Real IRC clients (our reference client is **irssi**) can connect over TCP/IPv4, authenticate with a server password, set a nickname and username, join channels, exchange channel and direct messages, and manage channels through operator commands and modes.

The goal of the project is to understand how a line-based text protocol operates over a raw TCP byte stream and how one non-blocking process handles multiple concurrent clients without threads, `fork()`, or blocking I/O.

### Architecture Overview

The codebase is organized in logical execution-flow order across two modules:

- **Core server, network I/O, parsing & session lifecycle (`rak00_` – `rak04_`):**
  - `rak00_main.cpp`: CLI argument validation (`port`, `password`), signal handlers (`SIGINT`, `SIGQUIT`, `SIGTERM`, `SIGPIPE`), and RAII server startup/teardown.
  - `rak01_Server.hpp` / `rak01_Server.cpp`: Listening socket (`socket`, `setsockopt(SO_REUSEADDR)`, `fcntl(O_NONBLOCK)`, `bind`, `listen`), reserve descriptor handling for `accept()` exhaustion, and clean destructor teardown.
  - `rak02_Client.hpp` / `rak02_Client.cpp`: Per-client session state, bounded user-space `inbuf` / `outbuf`, IRC hostmask formatting (`nick!user@host`), and `\r\n` reply queueing.
  - `rak02_Server_run.cpp`: Single `poll()` event loop with conditional `POLLOUT`, `pollfd` array builder, and deferred single-point client cleanup (`removeClosedClients`).
  - `rak03_Server_handlePoll.cpp` / `rak03_Server_poll_utils.cpp`: Non-blocking `accept`/`recv`/`send`, partial packet aggregation and 512-byte RFC line framing (`processIncomingLines`), and channel-aware disconnect (`disconnectClient`).
  - `rak04_Server_execute.cpp` / `rak04_Server_execute_utils.cpp`: RFC 1459 line parsing (`parseLine`), string/list helpers (`toUpper`, `toLower`, `splitList`), numeric reply formatting (`replyToUser`), pre-registration gating (`451` / `421`), and command dispatch.
- **IRC commands & channel management (`es00_` – `es04_`):**
  - `es00_CmdAuth.cpp`: Handshake and connection commands (`PASS`, `NICK`, `USER`, `CAP`, `PING`, `PONG`, `QUIT`), case-insensitive lookup (`findClient`), and registration state machine (`tryRegister` -> `001`–`004` + `422`).
  - `es01_Channel.hpp` / `es01_Channel.cpp`: Channel state model (`members`, `operators`, `invited`, active modes `i`/`t`/`k`/`l`, `broadcast`, `namesList`, `modeString`).
  - `es02_CmdChannel.cpp`: Channel lifecycle (`findChannel`, `createChannel`, `deleteIfEmpty`) and messaging (`JOIN`, `PART`, `PRIVMSG`, `NOTICE`, `WHO`).
  - `es03_CmdOperator.cpp`: Operator moderation commands (`KICK`, `INVITE`, `TOPIC`).
  - `es04_CmdMode.cpp`: Channel and user `MODE` handling (`i`, `t`, `k`, `o`, `l`, `b` query).

### Key Technical Guarantees

- Strict **C++98** compilation (`-Wall -Wextra -Werror -std=c++98`), no external or Boost libraries.
- Exactly **one `poll()`** call handles listening, reading, and writing across all descriptors.
- All sockets are non-blocking via `fcntl(fd, F_SETFL, O_NONBLOCK)` only; `errno` is never inspected after `recv()` or `send()`.
- Commands never call `send()` directly — every outgoing line is appended to a bounded `Client::outbuf` and flushed when `poll()` reports `POLLOUT`.
- Clean shutdown on `SIGINT`/`SIGTERM` with zero heap or file-descriptor leaks verified under Valgrind.

### Supported IRC Commands & Channel Modes

- **Authentication & Connection:** `PASS`, `NICK`, `USER`, `CAP` (`LS` empty list), `PING`, `PONG`, `QUIT`
- **Channels & Messaging:** `JOIN`, `PART`, `PRIVMSG`, `NOTICE`, `WHO`
- **Channel Operators:** `KICK`, `INVITE`, `TOPIC`, `MODE`

| Mode | Effect (Channel Operator Only) |
| :--- | :--- |
| `+i` / `-i` | Enable / disable invite-only channel |
| `+t` / `-t` | Restrict `TOPIC` changes to operators / allow all members |
| `+k <key>` / `-k` | Set / remove channel password (key) |
| `+o <nick>` / `-o <nick>` | Grant / revoke channel operator privilege |
| `+l <n>` / `-l` | Set / remove channel user limit |

## Instructions

### Compilation

```bash
make
```

Available `Makefile` rules: `all`, `ircserv`, `clean`, `fclean`, `re`.

### Execution

```bash
./ircserv <port> <password>
```

- `port`: TCP listening port (`1`–`65535`), e.g. `6667`.
- `password`: Non-empty connection password containing no whitespace.

Stop the server cleanly at any time with `Ctrl+C` (`SIGINT`) or `SIGTERM`.

### Connecting with the Reference Client (`irssi`)

```bash
irssi -c 127.0.0.1 -p 6667 -w <password>
```

Or from inside `irssi`:

```text
/connect 127.0.0.1 6667 <password>
/join #channel
/msg #channel hello everyone
/msg <nick> private message
/mode #channel +itk secret
/invite <nick> #channel
/topic #channel New topic
/kick #channel <nick> reason
```

### Testing with `nc` (Including Partial Packets)

Connect with CRLF line endings:

```bash
nc -C 127.0.0.1 6667
```

```text
PASS <password>
NICK alice
USER alice 0 * :Alice
JOIN #test
PRIVMSG #test :hello
```

Partial TCP packet test (subject `Ctrl+D` example): type `PA`, press `Ctrl+D`, type `SS <password>`, then press Enter. The server aggregates incoming chunks in `Client::inbuf` until `\n` completes the command.

## Resources

### Technical References

- [RFC 1459 — Internet Relay Chat Protocol](https://www.rfc-editor.org/rfc/rfc1459)
- [RFC 2812 — Internet Relay Chat: Client Protocol](https://www.rfc-editor.org/rfc/rfc2812)
- [Modern IRC Client Protocol (ircdocs)](https://modern.ircdocs.horse/) — numeric replies and client compatibility notes
- [Beej's Guide to Network Programming](https://beej.us/guide/bgnet/) — TCP sockets, byte order, and `poll()`
- Linux manual pages: `man 2 socket`, `man 2 bind`, `man 2 listen`, `man 2 accept`, `man 2 poll`, `man 2 recv`, `man 2 send`, `man 2 fcntl`, `man 7 signal`

### AI Usage Disclosure

AI tools were used during development as a review and productivity assistant for the following specific tasks:

- **Architecture & protocol verification:** Cross-checking kernel/user-space TCP buffering concepts, RFC 1459/2812 numeric reply edge cases, and 42 subject constraints (`poll()`, `O_NONBLOCK`, no `errno` inspection).
- **Modular refactoring & code audit:** Splitting command handlers into focused C++98 files (`es02_CmdChannel.cpp`, `es03_CmdOperator.cpp`, `es04_CmdMode.cpp`), auditing edge cases (send buffer bounds, line length framing, `accept` descriptor exhaustion, mode flag parsing), and drafting documentation (`README.md`).
- **Automated testing:** Generating temporary Python integration and Valgrind stress-test scripts to verify partial TCP packets, concurrent clients, operator modes, and zero memory/fd leaks.

All code, protocol behaviors, and design decisions were reviewed, tested, and verified by the authors so that every part of the server can be explained and modified during peer evaluation.
