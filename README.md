## mt-tcp-server (C): Multithreaded TCP server

A small, tidy C project that combines **networking (sockets)** and **threads (pthreads)**:

- The server accepts **multiple clients concurrently** (one thread per client).
- The client sends an integer as text (one line). The server replies with the integer **minus one**.
- The server logs to stdout and keeps counters for active clients + total requests.
- Includes a simple **CI build** (GitHub Actions) for macOS/Linux.

### Build

From the project directory:

```bash
make
```

### Run

Start the server in one terminal:

```bash
./server 12345
```

Run the client in another terminal:

```bash
./client 127.0.0.1 12345 10
```

To demonstrate concurrency, run multiple clients quickly (or from multiple terminals) and watch the server handle them at the same time.

### Demo script

```bash
sh scripts/demo.sh 12345
```

### Structure

- `src/server.c`: multithreaded TCP server (pthreads + mutex)
- `src/client.c`: simple TCP client (sends one integer, reads reply)
- `Makefile`: build on macOS/Linux

