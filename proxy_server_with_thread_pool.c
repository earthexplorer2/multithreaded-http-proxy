#include "proxy_parse.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netdb.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <fcntl.h>
#include <time.h>
#include <sys/wait.h>
#include <errno.h>
#include <pthread.h>
#include <semaphore.h>
#include <signal.h>
#include "hash_table.h"
#include "cache.h"
#include "task_queue.h"
#include "proxy_utils.h"
#include "config.h"
#include "thread_pool.h"

volatile sig_atomic_t keep_running = 1;
void int_handler(int sig);

//client & proxy fxns
int handle_request(int clientSocket, struct ParsedRequest* request, char* tempReq);
void* process_client_request(void* socketNew);

void int_handler(int sig) {
    keep_running = 0;
}

int main(int argc, char* argv[]) {
    int port_number = 8080;
    struct sigaction sa;
    sa.sa_handler = int_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    if (sigaction(SIGINT, &sa, NULL) == -1) {
        perror("sigaction");
        exit(1);
    }

    if (argc == 2) {
        port_number = atoi(argv[1]);
    } else {
        //argv[0] is the name of the executable
        printf("Usage: %s <port>\n", argv[0]);
        exit(1);
    }

    int proxy_socketId = socket(AF_INET, SOCK_STREAM, 0);
    if (proxy_socketId < 0) {
        perror("Failed to create socket");
        // Exit the program with error code 1, indicating failure
        // This terminates the entire program execution
        exit(1);
    }

    int reuse = 1;
    // This line sets a socket option to allow reuse of local addresses
    // It prevents "Address already in use" errors when restarting the server
    // setsockopt() configures socket options
    // Parameters:
    // - proxy_socketId: The socket file descriptor to configure
    // - SOL_SOCKET: Option category for socket level options
    // - SO_REUSEADDR: Option to allow reuse of local addresses
    // - &reuse: Pointer to option value (1 = enable, 0 = disable)
    // - sizeof(reuse): Size of the option value
    // Returns -1 on error, 0 on success
    if (setsockopt(proxy_socketId, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse)) < 0) {
        perror("setsockopt(SO_REUSEADDR) failed");
    }

    struct sockaddr_in server_addr;
    // Initialize server_addr struct to all zeros to avoid garbage values
    bzero(&server_addr, sizeof(server_addr));
    // Set the address family to IPv4
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(port_number);
    server_addr.sin_addr.s_addr = INADDR_ANY;

    if (bind(proxy_socketId, (struct sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
        perror("Port is not free");
        exit(1);
    }

    if (listen(proxy_socketId, MAX_CLIENTS) < 0) {
        perror("Error while Listening");
        exit(1);
    }

    printf("Proxy server listening on port %d\n", port_number);

    // Initialize cache, task queue, and thread pool
    initialize_cache();
    initialize_task_queue();
    thread_pool_t* thread_pool = create_thread_pool(THREAD_POOL_SIZE);
    //explain what this code snippet does
    

    while (keep_running) {
        struct sockaddr_in client_addr;
        socklen_t client_len = sizeof(client_addr);
// Accept a new client connection
// - proxy_socketId: The listening socket that accepts new connections
// - client_addr: Structure to store the connecting client's address info
// - client_len: Size of the client_addr structure
// Returns: New socket file descriptor for the accepted connection, or -1 on error
int client_socketId = accept(proxy_socketId, (struct sockaddr*)&client_addr, &client_len);
        if (client_socketId < 0) {
            if (errno == EINTR && !keep_running) {
                break; // Exit loop if interrupted and shutdown is requested
            }
            perror("Error in Accepting connection");
            continue;
        }

        // Log the new client connection
        // Convert client's IP address from binary to string format
        char client_ip[INET_ADDRSTRLEN];  // Buffer to store IP address string
        // inet_ntop converts network address to presentation format (string)
        inet_ntop(AF_INET, &client_addr.sin_addr, client_ip, INET_ADDRSTRLEN);
        // Log new client connection with IP address and port number (converted from network to host byte order)
        printf("[+] New client connected from %s:%d\n", client_ip, ntohs(client_addr.sin_port));

        enqueue_task(client_socketId);
    }

    printf("\n[+] Shutting down proxy server...\n");

    // Signal all worker threads to exit
    broadcast_task_queue_cond();
    destroy_thread_pool(thread_pool);

    close(proxy_socketId);
    destroy_task_queue();
    destroy_cache();

    return 0;
}

//use producer-consumer word in resume 
void* handle_client(void* socketNew);

void* process_client_request(void* socketNew) {
    handle_client(socketNew);
    return NULL;
}

void* handle_client(void* socketNew) {
    int client_socket = *(int*)socketNew;
    char* buffer = (char*)calloc(MAX_BYTES, sizeof(char));
    bzero(buffer, MAX_BYTES);

    int bytes_received = recv(client_socket, buffer, MAX_BYTES, 0);
    if (bytes_received > 0) {
        char* tempReq = strdup(buffer);
        struct ParsedRequest* request = ParsedRequest_create();

        if (ParsedRequest_parse(request, buffer, bytes_received) < 0) {
            sendErrorMessage(client_socket, 400); // Bad Request
        } else {
            char full_url[MAX_BYTES];
            if (request->port) {
                sprintf(full_url, "http://%s:%s%s", request->host, request->port, request->path);
            } else {
                sprintf(full_url, "http://%s%s", request->host, request->path);
            }

            cache_element* cached = find(tempReq);
            if (cached != NULL) {
                printf("[+] CACHE HIT: %s\n", full_url);
                send(client_socket, cached->data, cached->len, 0);
                printf("[+] INFO: Replied with %d bytes from cache\n", cached->len);
            } else {
                printf("[-] CACHE MISS: %s\n", full_url);
                if (strcmp(request->method, "GET") == 0) {
                    if (request->host && request->path && checkHTTPversion(request->version) == 1) {
                        if (handle_request(client_socket, request, tempReq) < 0) {
                            sendErrorMessage(client_socket, 500);
                        }
                    } else {
                        sendErrorMessage(client_socket, 500);
                    }
                } else {
                    printf("[-] INFO: Method '%s' not implemented\n", request->method);
                    sendErrorMessage(client_socket, 501);
                }
            }
        }
        ParsedRequest_destroy(request);
        free(tempReq);
    }

    close(client_socket);
    free(buffer);
    return NULL;
}

int handle_request(int clientSocket, struct ParsedRequest* request, char* tempReq) {
    int server_port = (request->port == NULL) ? 80 : atoi(request->port);
    int remoteSocketID = connectRemoteServer(request->host, server_port);
    if (remoteSocketID < 0) return -1;

    char request_buffer[MAX_BYTES];
    ParsedRequest_unparse(request, request_buffer, sizeof(request_buffer));

    send(remoteSocketID, request_buffer, strlen(request_buffer), 0);

    char* response_buffer = (char*)malloc(MAX_ELEMENT_SIZE);
    int total_bytes_received = 0;
    int bytes_received;

    while ((bytes_received = recv(remoteSocketID, response_buffer + total_bytes_received, MAX_ELEMENT_SIZE - total_bytes_received, 0)) > 0) {
        send(clientSocket, response_buffer + total_bytes_received, bytes_received, 0);
        total_bytes_received += bytes_received;
    }

    if (total_bytes_received > 0) {
        printf("[+] INFO: Fetched %d bytes from remote server for %s%s\n", total_bytes_received, request->host, request->path);
        add_cache_element(response_buffer, total_bytes_received, tempReq);
    }

    free(response_buffer);
    close(remoteSocketID);
    return 0;
}