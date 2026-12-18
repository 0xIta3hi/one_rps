# one_rps

A high-performance Linux TCP echo server project built from scratch to explore systems programming, concurrency models, and kernel I/O bottlenecks on the road to **1,000,000 requests/sec (1M RPS)**.

The current non-blocking, edge-triggered `epoll` implementation reaches **~500k RPS** locally, with both C and C++ implementations included alongside multi-threaded load generators.

## Repository Layout

```text
.
├── api.c                         # Non-blocking, edge-triggered epoll TCP echo server (C)
├── basic_server.c                # Baseline blocking TCP echo server (v0.1)
├── load_generator.c              # Multi-threaded TCP load generator (C, pthreads + atomics)
├── pipelined_load_generator.c    # Synchronized load generator with full-message I/O & verification
├── cpp_version/
│   ├── api.cpp                   # Direct C++ port of api.c
│   └── load_generator.cpp        # Direct C++ port of load_generator.c
├── benchmark.md                  # Benchmark methodology and architectural comparison notes
├── image.png                     # 500k RPS benchmark screenshot
├── main.cpp                      # Early C++ practice/roadmap notes
└── README.md
```

## Architecture Overview

### Server (`api.c` / `cpp_version/api.cpp`)
- **I/O Multiplexing**: Single-threaded event loop powered by Linux `epoll` (`epoll_create1`, `epoll_wait`) in **edge-triggered (`EPOLLET`)** mode.
- **Non-blocking Sockets**: Both the listening socket and accepted client sockets are configured with `O_NONBLOCK`; the accept loop drains the backlog until `EAGAIN`/`EWOULDBLOCK`.
- **Partial Write Handling**: Each client tracks an `output_buffer` (`1024` bytes), `output_length`, and `output_sent`. When a socket write would block, `EPOLLOUT` is armed via `epoll_ctl(EPOLL_CTL_MOD)` and flushed once writable.
- **Disconnect Detection**: Handles `EPOLLERR | EPOLLHUP | EPOLLRDHUP` and clean EOF (`read == 0`).

### Load Generators
- **`load_generator.c` / `cpp_version/load_generator.cpp`**: Spawns `100` concurrent client threads sending `4 KB` payloads to `127.0.0.1:8080` for `10.0` seconds and reports aggregate RPS.
- **`pipelined_load_generator.c`**: Synchronizes all worker threads at a mutex/condition-variable gate before starting the timer, loops `send_all`/`recv_all` for complete transfers, and validates echoed bytes.

## Quick Start

### Requirements
- Linux (uses `sys/epoll.h`)
- `gcc` and `g++` (C++17 or newer)

### Build & Run (C Version)

```bash
# Compile server and load generator
gcc -O3 -Wall -Wextra api.c -o tcp_server
gcc -O3 -Wall -Wextra -pthread load_generator.c -o load_generator
gcc -O3 -Wall -Wextra -pthread pipelined_load_generator.c -o sync_load_generator

# Terminal 1: start the server (listens on port 8080)
./tcp_server

# Terminal 2: run the benchmark
./load_generator
```

### Build & Run (C++ Version)

```bash
# Compile C++ server and load generator
g++ -std=c++17 -O3 -Wall -Wextra cpp_version/api.cpp -o cpp_version/api
g++ -std=c++17 -O3 -Wall -Wextra -pthread cpp_version/load_generator.cpp -o cpp_version/load_generator

# Terminal 1: start the C++ server (listens on port 8080)
./cpp_version/api

# Terminal 2: run the C++ benchmark
./cpp_version/load_generator
```

### Baseline Blocking Server

```bash
gcc -O2 -Wall -Wextra basic_server.c -o basic_server
./basic_server
```

## Benchmarks & Progress

See [benchmark.md](benchmark.md) for earlier architectural comparisons (blocking vs. CPU-isolated blocking vs. thread-per-connection).

- **Current milestone**: ~500k RPS with the non-blocking edge-triggered `epoll` server

### C++ Version (`cpp_version/api.cpp` + `cpp_version/load_generator.cpp`)

```text
--- Benchmark Complete ---
Total Elapsed Time: 10.0000 seconds
Total Requests Sent: 4903562
Throughput:         490356.20 requests/sec
```

### C Version (`api.c` + `load_generator.c`)

![500k RPS benchmark](image.png)
