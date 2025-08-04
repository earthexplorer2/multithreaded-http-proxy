# Multi-Threaded HTTP Proxy Server

This project is a high-performance, multi-threaded HTTP proxy server written in C. It is designed to handle multiple client connections concurrently using a thread pool and features an intelligent caching system to reduce latency and network traffic.

![Request Flow Diagram](pics/diagram-export-04-08-2025-23_48_47.png)

---

## Key Features

- **Concurrent Client Handling**: Utilizes a pre-allocated thread pool to efficiently manage multiple client connections, avoiding the high overhead of creating a new thread for each request.
- **LRU Caching Mechanism**: Implements a thread-safe cache with a Least Recently Used (LRU) eviction policy. This stores frequently accessed web objects, delivering them instantly from memory and reducing redundant downloads.
- **Modular Architecture**: The system is built with a clean, decoupled architecture. Core functionalities like the thread pool, cache, hash table, and HTTP parser are encapsulated in their own modules, making the code maintainable and scalable.
- **Robust and Efficient**: Built with low-level C and POSIX threads (pthreads) for maximum performance and control over system resources.
- **Multiple Implementations**: The repository includes three distinct versions of the server to demonstrate the evolution of the design:
    1.  `proxy_server_without_cache`: A basic multi-threaded server (one thread per request).
    2.  `proxy_server_with_cache`: A version that adds a single-threaded cache.
    3.  `proxy_server_with_thread_pool`: The final, most advanced version with a thread pool and a thread-safe cache.

---

## How to Build and Run

The project uses a `Makefile` for streamlined compilation.

### Build a Specific Version

You can compile each version of the server independently:

```bash
# For the version with the thread pool and cache
make with_thread_pool

# For the version with only caching
make with_cache

# For the basic version without a cache
make no_cache
```

### Build All Versions

To compile all three executables at once:

```bash
make all
```

### Run the Server

To run the server, specify the executable and a port number. For example, to run the thread pool version on port 8080:

```bash
./proxy_server_with_thread_pool 8080
```

Once running, you can configure your web browser or use a command-line tool like `curl` to route traffic through the proxy:

```bash
curl -x http://localhost:8080 http://www.example.com
```

---

## Architectural Deep Dive

1.  **Initialization**: The `main` function initializes the server socket, binds it to a port, and starts listening for connections. It also initializes the `cache`, the `task_queue`, and the `thread_pool`.
2.  **Connection Handling**: The main thread's primary role is to accept incoming client connections in a loop. For each new connection, it wraps the client's socket descriptor into a task and enqueues it into the `task_queue`.
3.  **Task Distribution**: The worker threads in the `thread_pool` are in a waiting state, blocked on a condition variable. When a new task is added to the queue, one of the worker threads is signaled to wake up.
4.  **Request Processing**: The awakened worker thread dequeues the task, reads the client's HTTP request, and parses it to determine the target host and resource.
5.  **Cache Interaction**: The thread first queries the `cache` to see if the requested resource is available locally.
    -   **Cache Hit**: If the item is found, the cached data is sent directly to the client. The LRU logic is updated to mark this item as recently used.
    -   **Cache Miss**: If the item is not in the cache, the thread establishes a new connection to the remote server, forwards the request, and streams the response back to the client.
6.  **Response Caching**: The response from the remote server is simultaneously stored in a new `cache_element`. If the cache is full, the least recently used item is evicted to make space.
7.  **Thread Safety**: All access to shared data structures (the cache and the task queue) is protected by mutexes to prevent race conditions and ensure data integrity.
