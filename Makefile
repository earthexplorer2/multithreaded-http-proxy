CC = gcc
CFLAGS = -g -Wall -std=c99 -pthread

# Source files for all modules
PROXY_PARSE_SRCS = proxy_parse.c
HASH_TABLE_SRCS = hash_table.c
CACHE_SRCS = cache.c
TASK_QUEUE_SRCS = task_queue.c
PROXY_UTILS_SRCS = proxy_utils.c

# Object files for all modules
PROXY_PARSE_OBJS = $(PROXY_PARSE_SRCS:.c=.o)
HASH_TABLE_OBJS = $(HASH_TABLE_SRCS:.c=.o)
CACHE_OBJS = $(CACHE_SRCS:.c=.o)
TASK_QUEUE_OBJS = $(TASK_QUEUE_SRCS:.c=.o)
PROXY_UTILS_OBJS = $(PROXY_UTILS_SRCS:.c=.o)

# Executables
EXEC_NO_CACHE = proxy_server_without_cache
EXEC_WITH_CACHE = proxy_server_with_cache
EXEC_WITH_THREAD_POOL = proxy_server_with_thread_pool

.PHONY: all no_cache with_cache with_thread_pool clean $(EXEC_NO_CACHE) $(EXEC_WITH_CACHE) $(EXEC_WITH_THREAD_POOL)

all: no_cache with_cache with_thread_pool

no_cache: $(EXEC_NO_CACHE)

with_cache: $(EXEC_WITH_CACHE)

with_thread_pool: $(EXEC_WITH_THREAD_POOL)

# Rule for proxy_server_without_cache
$(EXEC_NO_CACHE): proxy_server_without_cache.o $(PROXY_PARSE_OBJS) $(PROXY_UTILS_OBJS)
	$(CC) $(CFLAGS) -o $@ $^

# Rule for proxy_server_with_cache
$(EXEC_WITH_CACHE): proxy_server_with_cache_refactored.o $(PROXY_PARSE_OBJS) $(CACHE_OBJS) $(HASH_TABLE_OBJS) $(PROXY_UTILS_OBJS)
	$(CC) $(CFLAGS) -o $@ $^

# Rule for proxy_server_with_thread_pool
$(EXEC_WITH_THREAD_POOL): proxy_server_with_thread_pool.o $(PROXY_PARSE_OBJS) $(CACHE_OBJS) $(HASH_TABLE_OBJS) $(TASK_QUEUE_OBJS) $(PROXY_UTILS_OBJS) thread_pool.o
	$(CC) $(CFLAGS) -o $@ $^

%.o: %.c
	$(CC) $(CFLAGS) -c $<

clean:
	rm -f $(EXEC_NO_CACHE) $(EXEC_WITH_CACHE) $(EXEC_WITH_THREAD_POOL) *.o

tar:
	-tar -cvzf ass1.tgz proxy_server_with_cache.c README Makefile proxy_parse.c proxy_parse.h
	