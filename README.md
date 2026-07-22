*This project has been created as part of the 42 curriculum by ccouton, lberchem.*

# ft_irc

## Description

`ft_irc` is an **IRC server** written in **C++98**. It lets real IRC clients
connect over TCP/IP, register, join channels, exchange public and private
messages, and moderate channels through operator commands.

The server is a single process, single threaded, and fully **non-blocking**:
all sockets (the listening socket plus every client) are multiplexed through a
single `poll()` call. It never blocks on a read or a write, never forks, and is
designed to never crash, even on malformed input or abrupt disconnections.

Reference client used for development and evaluation: **irssi**.

## Instructions

### Build

```sh
make        # builds ./ircserv
make clean  # removes object files
make fclean # removes object files and the binary
make re     # fclean + build
```

Compiled with `c++ -Wall -Wextra -Werror -std=c++98`, no external libraries.

### Run

```sh
./ircserv <port> <password>
```

- `port`: TCP port the server listens on (1-65535).
- `password`: connection password every client must provide via `PASS`.

Example:

```sh
./ircserv 6667 mypassword
```

### Connect

With irssi:

```sh
irssi
/connect 127.0.0.1 6667 mypassword
/join #channel
/msg #channel hello
```

Or with netcat for raw testing:

```sh
nc -C 127.0.0.1 6667
PASS mypassword
NICK bob
USER bob 0 * :Bob
JOIN #test
```

## Features

Registration handshake: `PASS` -> `NICK` -> `USER`, then the `001` welcome
reply. Implemented commands:

| Command | Purpose |
|---|---|
| `PASS` / `NICK` / `USER` | Authentication and registration |
| `JOIN` / `PART` | Join / leave channels |
| `PRIVMSG` | Message a user or a channel (broadcast) |
| `TOPIC` | View or change a channel topic |
| `KICK` | Eject a user from a channel (operator) |
| `INVITE` | Invite a user to a channel (operator) |
| `MODE` | Channel modes (operator) |
| `PING` / `QUIT` | Keep-alive and disconnection |
| `CAP` | Capability negotiation (no capability advertised) |

Channel modes (`MODE`):

- `i` - invite-only channel
- `t` - restrict `TOPIC` to channel operators
- `k` - channel key (password)
- `o` - grant / revoke operator privilege
- `l` - user limit

## Technical choices

- **One `poll()`** for accept, read and write. `POLLOUT` is only requested for a
  client when its outgoing buffer is non-empty.
- **Packet reassembly**: incoming data is buffered per client and split on
  `\r\n`, so a command sent in several TCP fragments is rebuilt before being
  parsed (the classic `nc` ctrl-D test).
- **Command dispatch table** (`std::map<std::string, handler>`) so each command
  is a small, isolated handler.
- **`SIGPIPE` is ignored** so a write to a closed socket cannot kill the server;
  `SIGINT` / `SIGQUIT` trigger a clean shutdown that frees every client and
  channel. Disconnections are handled after the poll loop, never in the middle
  of an iteration.

## Resources

- RFC 1459 - Internet Relay Chat Protocol: https://datatracker.ietf.org/doc/html/rfc1459
- RFC 2812 - IRC Client Protocol: https://datatracker.ietf.org/doc/html/rfc2812
- Modern IRC documentation: https://modern.ircdocs.horse/
- Beej's Guide to Network Programming: https://beej.us/guide/bgnet/
- `man` pages: `poll`, `socket`, `bind`, `listen`, `accept`, `recv`, `send`.

### Use of AI

AI was used as a support tool, and every generated piece was reviewed, tested,
and validated before being kept:

- Cross-checking the RFC 1459/2812 numeric reply codes and their message formats.
- Reviewing edge cases and hardening the event loop against crashes (partial
  reads, abrupt disconnections, `SIGPIPE`, dangling pointers on channel cleanup).
- Drafting and refining the test scripts used to exercise the commands.

Every part of the server is understood and can be explained during evaluation.
