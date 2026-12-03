*This project has been created as part of the 42 curriculum by esir, rakman, tgozpina.*

# ft_irc

## Description

`ircserv` is a single-threaded, non-blocking Internet Relay Chat (IRC) server written in **C++98** from scratch using POSIX sockets and a single `poll()` event loop. Real IRC clients (our reference client is **irssi**) can connect over TCP/IPv4, authenticate with a server password, set a nickname and username, join channels, exchange channel and direct messages, and manage channels through operator commands and modes.

The goal of the project is to understand how a line-based text protocol operates over a raw TCP byte stream and how one non-blocking process handles multiple concurrent clients without threads, `fork()`, or blocking I/O.

### Architecture Overview

All source files (mandatory and bot) are organized in `src/`. All C++ headers are in `include/`. The Makefile and README remain at the repository root. Mandatory files carry an author prefix (`rak` = network/core module, `es` = IRC commands module) followed by a number that follows the execution flow; bot files have no prefix.

The mandatory codebase is organized in logical execution-flow order across two modules:

- **Core server, network I/O, parsing & session lifecycle:**
  - `src/rak00_main.cpp`: Shared program entry point (the bot build dispatches to `Bot::start()`); server CLI argument validation (`port`, `password`), signal handlers (`SIGINT`, `SIGQUIT`, `SIGTERM`, `SIGPIPE`), and RAII server startup/teardown.
  - `include/rak01_Server.hpp` / `src/rak01_Server.cpp`: Listening socket (`socket`, `setsockopt(SO_REUSEADDR)`, `fcntl(O_NONBLOCK)`, `bind`, `listen`), reserve descriptor handling for `accept()` exhaustion, and clean destructor teardown.
  - `include/rak02_Client.hpp` / `src/rak02_Client.cpp`: Per-client session state, bounded user-space `inbuf` / `outbuf`, IRC hostmask formatting (`nick!user@host`), and `\r\n` reply queueing.
  - `src/rak02_Server_run.cpp`: Single `poll()` event loop with conditional `POLLOUT`, `pollfd` array builder, and deferred single-point client cleanup (`removeClosedClients`).
  - `src/rak03_Server_handlePoll.cpp` / `src/rak03_Server_poll_utils.cpp`: Non-blocking `accept`/`recv`/`send`, partial packet aggregation and 512-byte RFC line framing (`processIncomingLines`), and channel-aware disconnect (`disconnectClient`).
  - `src/rak04_Server_execute.cpp` / `src/rak04_Server_execute_utils.cpp`: RFC 1459 line parsing (`parseLine`), string/list helpers (`toUpper`, `toLower`, `splitList`), numeric reply formatting (`replyToUser`), pre-registration gating (`451` / `421`), and command dispatch.
- **IRC commands & channel management:**
  - `src/es00_CmdAuth.cpp`: Handshake and connection commands (`PASS`, `NICK`, `USER`, `CAP`, `PING`, `PONG`, `QUIT`), case-insensitive lookup (`findClient`), and registration state machine (`tryRegister` -> `001`–`004` + `422`).
  - `include/es01_Channel.hpp` / `src/es01_Channel.cpp`: Channel state model (`members`, `operators`, `invited`, active modes `i`/`t`/`k`/`l`, `broadcast`, `namesList`, `modeString`).
  - `src/es02_CmdChannel.cpp`: Channel lifecycle (`findChannel`, `createChannel`, `deleteIfEmpty`) and messaging (`JOIN`, `PART`, `PRIVMSG`, `NOTICE`, `WHO`).
  - `src/es03_CmdOperator.cpp`: Operator moderation commands (`KICK`, `INVITE`, `TOPIC`).
  - `src/es04_CmdMode.cpp`: Channel and user `MODE` handling (`i`, `t`, `k`, `o`, `l`, `b` query).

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

## Bonus

The bonus is independent of the mandatory server. `ircbot` is a separate C++98 executable that connects as a regular IRC client. It has its own single `poll()` event loop, non-blocking IPv4 socket, input and output buffers, partial-write handling and protocol PING/PONG support. No third-party libraries or external APIs are required. The two executables share `src/rak00_main.cpp`; only the bot build defines `FT_IRC_BOT`, which dispatches to `Bot::start()`. The mandatory build neither includes nor links the bot implementation. Each executable has one entry point and one independent event loop.

### Build and run

```bash
make bonus
./ircserv 6667 password
```

In another terminal:

```bash
./ircbot 127.0.0.1 6667 password
# or: make run_bot HOST=127.0.0.1 PORT=6667 PASSWORD=password
```

The bot waits for the registration welcome (001), then joins `#channel` as `ircbot`. The optional nickname and channel can be customized. The complete usage is:

```text
./ircbot <IPv4> <port> <password> [nickname] [channel]
```

Examples:

```bash
./ircbot 127.0.0.1 6667 password Marvin '#lobby'
make run_bot BOT_NICK=Marvin BOT_CHANNEL='#lobby'
```

`make` builds only `ircserv`; `make bot` builds only `ircbot`; `make bonus` builds both. `make re_bonus` rebuilds both from clean sources. `make clean` removes both object trees (`obj/` and `obj_bonus/`) and `make fclean` also removes both executables. The `debug` targets (`make debug`, `debug_gdb`, `debug_valgrind`) apply to `ircserv` only; to debug the bot, run it directly, e.g. `valgrind ./ircbot 127.0.0.1 6667 password`.

### Bot commands

Join the bot's channel, then send a command such as `!help`. Alternatively, send a private message (`/msg ircbot !help`). Replies are standard IRC `PRIVMSG` messages; `!slap` uses a CTCP ACTION payload within `PRIVMSG`. Commands are case-insensitive; ordinary conversation and NOTICE messages do not trigger command replies. The bot greets new users joining its channel.

| Command | Action |
| :--- | :--- |
| `!ask <question>` | Random Magic 8 Ball answer (20 possible responses) |
| `!asl` | Random nostalgic IRC age/sex/location-style bot response |
| `!coin` | Flip a coin |
| `!dice` | Roll a six-sided die |
| `!hello` / `!hi` | Greet the sender |
| `!help` | List commands |
| `!ping` | Pong (separate from protocol PING/PONG) |
| `!quote` | Random movie quote from a local collection |
| `!slap <nickname>` | Classic mIRC-style trout slap using CTCP ACTION |
| `!time` | Bot machine's local time (`DD.MM.YYYY - HH:MM:SS`) |
| `!whoami` | Sender's nickname |

### File transfer (standard DCC)

The server transparently relays CTCP DCC offers in private IRC messages. File bytes are transferred directly between the two IRC clients, along with the CTCP delimiters and trailing parameters preserved by the server.

To demonstrate, start the server and connect two clients with different nicknames on the same machine or network. From the sender:

```text
/dcc send <client2> /absolute/path/to/sample.bin
```

From the receiver, after the offer arrives:

```text
/dcc get <client1>
```

Use the actual sender/receiver nicknames. Compare the source and received files (`sha256sum sample.bin` or `cmp`). The clients must be able to connect directly to each other; firewalls, NAT, and client DCC settings can affect this independently of the IRC server.

### Bonus source layout

- `include/Bot.hpp`: Bot interface, connection state, message type and limits.
- `include/Macro.hpp`: IRC numeric reply codes the bot reacts to, plus ANSI (terminal) and IRC color codes.
- `src/Bot.cpp`: Registration, IRC event handling, output queue and replies.
- `src/BotCommander.cpp`: Command replies, including CTCP ACTION and local randomized responses.
- `src/BotConnection.cpp`: Non-blocking connection, polling, buffered I/O and line framing.
- `src/BotParser.cpp`: IRC message parsing and token helpers.
- `src/BotStarter.cpp`: Bot argument validation, signal handling and startup via `Bot::start()`.
- `src/rak00_main.cpp`: Shared entry point, compiled separately for `ircserv` and `ircbot`.

The bot uses numeric IPv4 addresses and does not automatically reconnect after a disconnect. It exits cleanly on SIGINT/SIGTERM; run it again to reconnect. The standalone local integration tester is provided separately from the submission archive.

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
- **Modular refactoring & code comments:** Splitting monolithic command handlers into single-responsibility C++98 functions (`es02_CmdChannel.cpp`, `es03_CmdOperator.cpp`), organizing source files in execution-flow order, and drafting inline theoretical comments and documentation (`README.md`, study notes).
- **Automated testing:** Generating temporary Python integration and Valgrind stress-test scripts to verify partial TCP packets, concurrent clients, operator modes, and zero memory/fd leaks.

All code, protocol behaviors, and design decisions were reviewed, tested, and verified by the authors so that every part of the server can be explained and modified during peer evaluation.