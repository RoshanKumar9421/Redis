# Redis

A lightweight Redis-compatible server and command-line client written in C++17.

The project implements a TCP server, RESP command parsing, an interactive CLI,
in-memory data stores, key expiration, and basic database persistence.

## Features

- TCP server with multiple concurrent clients
- Redis Serialization Protocol (RESP) command encoding and responses
- Interactive REPL and one-shot command execution
- String, list, and hash data types
- Key expiration
- Key rename and deletion
- Database dump and load support
- IPv4 and IPv6 client hostname resolution
- Readline-based command history in the CLI

## Project Structure

```text
Redis/
├── server/
│   ├── include/          # Server and database headers
│   ├── src/              # Server implementation
│   ├── Makefile
│   └── dump.my_rdb       # Persistent database file
└── client/
    ├── *.h / *.cpp       # Client, CLI, and RESP implementation
    └── Makefile
```

## Requirements

- Linux or another POSIX-compatible system
- A C++17 compiler, such as `g++`
- GNU Readline development libraries
- `make`

On Debian or Ubuntu, install the build dependencies with:

```bash
sudo apt update
sudo apt install build-essential libreadline-dev
```

## Build

Build the server:

```bash
cd server
make
```

Build the client:

```bash
cd client
make
```

The server binary is created at `server/my_redis_server`, and the CLI binary is
created at `client/bin/my_redis_cli`.

To clean generated build files:

```bash
make clean
```

## Run the Server

From the `server` directory:

```bash
./my_redis_server
```

The server listens on port `6379` by default.

To select a custom port:

```bash
./my_redis_server 6380
```

It automatically loads `dump.my_rdb` when present. The database is saved to
`dump.my_rdb` every 300 seconds and again during a clean shutdown.

Stop the server with `Ctrl+C`.

## Run the CLI

Start the interactive REPL:

```bash
cd client
./bin/my_redis_cli
```

The default connection target is `127.0.0.1:6379`. Connect to a different host
or port with:

```bash
./bin/my_redis_cli -h 127.0.0.1 -p 6380
```

Execute a single command and exit:

```bash
./bin/my_redis_cli PING
./bin/my_redis_cli SET name "Alice"
./bin/my_redis_cli GET name
```

Inside the REPL, use `help` for usage information and `quit` or `exit` to leave.

## Supported Commands

### General

| Command | Syntax | Description |
|---|---|---|
| `PING` | `PING` | Returns `PONG` |
| `ECHO` | `ECHO message` | Returns the supplied message |
| `FLUSHALL` | `FLUSHALL` | Removes all keys and values |

### Strings and Keys

| Command | Syntax | Description |
|---|---|---|
| `SET` | `SET key value` | Stores a string value |
| `GET` | `GET key` | Retrieves a string value |
| `KEYS` | `KEYS` | Lists all keys |
| `TYPE` | `TYPE key` | Reports `string`, `list`, `hash`, or `none` |
| `DEL` / `UNLINK` | `DEL key` | Deletes a key |
| `EXPIRE` | `EXPIRE key seconds` | Expires a key after a delay |
| `RENAME` | `RENAME old-key new-key` | Renames a key |

### Lists

| Command | Syntax | Description |
|---|---|---|
| `LGET` | `LGET key` | Lists all elements |
| `LLEN` | `LLEN key` | Returns the list length |
| `LPUSH` | `LPUSH key value [value ...]` | Adds elements to the left |
| `RPUSH` | `RPUSH key value [value ...]` | Adds elements to the right |
| `LPOP` | `LPOP key` | Removes and returns the first element |
| `RPOP` | `RPOP key` | Removes and returns the last element |
| `LREM` | `LREM key count value` | Removes matching elements |
| `LINDEX` | `LINDEX key index` | Returns an element by index |
| `LSET` | `LSET key index value` | Updates an element by index |

Negative list indexes are supported by `LINDEX` and `LSET`.

### Hashes

| Command | Syntax | Description |
|---|---|---|
| `HSET` | `HSET key field value` | Sets a hash field |
| `HGET` | `HGET key field` | Gets a hash field |
| `HEXISTS` | `HEXISTS key field` | Checks whether a field exists |
| `HDEL` | `HDEL key field` | Deletes a hash field |
| `HGETALL` | `HGETALL key` | Returns all field/value pairs |
| `HKEYS` | `HKEYS key` | Returns all field names |
| `HVALS` | `HVALS key` | Returns all values |
| `HLEN` | `HLEN key` | Returns the number of fields |
| `HMSET` | `HMSET key field value [field value ...]` | Sets multiple fields |

## Example Session

```text
$ ./bin/my_redis_cli
Connected to Redis at 127.0.0.1:6379
127.0.0.1:6379> SET greeting "Hello World"
OK
127.0.0.1:6379> GET greeting
Hello World
127.0.0.1:6379> RPUSH tasks build test
2
127.0.0.1:6379> LGET tasks
build
test
127.0.0.1:6379> HSET user:1 name Alice
1
127.0.0.1:6379> HGETALL user:1
name
Alice
127.0.0.1:6379> quit
Goodbye.
```

## Persistence Format

The server stores data as text in `server/dump.my_rdb`:

- `K` records represent string keys.
- `L` records represent lists.
- `H` records represent hash maps.

The format is intended for this implementation and does not currently preserve
key expiration timestamps. Persistence also uses whitespace-delimited text, so
keys and values containing spaces are not preserved reliably by the dump/load
implementation.

## Limitations

This project is an educational Redis implementation, not a drop-in replacement
for Redis. It does not implement all Redis commands or Redis persistence formats,
transactions, replication, clustering, authentication, or pub/sub.
