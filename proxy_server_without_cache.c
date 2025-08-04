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

#include <time.h>



#include "config.h"
#include "proxy_utils.h"
#include "proxy_parse.h"

int port_number = 8080;             // Default Port
int proxy_socketId;                 // socket descriptor of proxy server
pthread_t tid[MAX_CLIENTS];         //array to store the thread ids of clients
sem_t semaphore;	                //if client requests exceeds the max_clients this seamaphore puts the
                                    //waiting threads to sleep and wakes them when traffic on queue decreases



int handle_request(int clientSocket, struct ParsedRequest *request, char *buf, char *tempReq)

{

	strcpy(buf, "GET ");

	strcat(buf, request->path);

	strcat(buf, " ");

	strcat(buf, request->version);

	strcat(buf, "\r\n");



	size_t len = strlen(buf);



	if (ParsedHeader_set(request, "Connection", "close") < 0){

		printf("set header key not work\n");

	}



	if(ParsedHeader_get(request, "Host") == NULL)

	{

		if(ParsedHeader_set(request, "Host", request->host) < 0){

			printf("Set \"Host\" header key not working\n");

		}

	}



	if (ParsedRequest_unparse_headers(request, buf + len, (size_t)MAX_BYTES - len) < 0) {

		printf("unparse failed\n");

		//return -1;				// If this happens Still try to send request without header

	}



	int server_port = 80;				// Default Remote Server Port

	if(request->port != NULL)

		server_port = atoi(request->port);



	int remoteSocketID = connectRemoteServer(request->host, server_port);



	if(remoteSocketID < 0)

		return -1;



	int bytes_send = send(remoteSocketID, buf, strlen(buf), 0);



	bzero(buf, MAX_BYTES);



	bytes_send = recv(remoteSocketID, buf, MAX_BYTES-1, 0);

	char* temp_buffer = (char*)malloc(sizeof(char)*MAX_BYTES); //temp buffer

	int temp_buffer_size = MAX_BYTES;

	int temp_buffer_index = 0;



	while(bytes_send > 0)

	{

		bytes_send = send(clientSocket, buf, bytes_send, 0);

		

		for(int i=0;i<bytes_send/sizeof(char);i++){

			temp_buffer[temp_buffer_index]=buf[i];

			// printf("%c",buf[i]); // Response Printing

			temp_buffer_index++;

		}

		temp_buffer_size += MAX_BYTES;

		temp_buffer=(char*)realloc(temp_buffer,temp_buffer_size);



		if(bytes_send < 0)

		{

			perror("Error in sending data to client socket.\n");

			break;

		}

		bzero(buf, MAX_BYTES);



		bytes_send = recv(remoteSocketID, buf, MAX_BYTES-1, 0);



	} 

	temp_buffer[temp_buffer_index]='\0';

	free(temp_buffer);

	free(tempReq);

	//add_cache_element(temp_buffer, sizeof(temp_buffer), tempReq);
	printf("Done\n");
 	//close(remoteSocketID);
	return 0;
}





/*
 * thread_fn - The main function for each client-handling thread.
 */
void* thread_fn(void* socket_ptr)
{
    int client_socket = *((int*)socket_ptr);
    free(socket_ptr);

    char *buffer = (char *)calloc(MAX_BYTES, sizeof(char));
    if (!buffer) {
        perror("Buffer allocation failed");
        close(client_socket);
        return NULL;
    }

    ssize_t bytes_received = recv(client_socket, buffer, MAX_BYTES - 1, 0);
    if (bytes_received > 0) {
        struct ParsedRequest* request = ParsedRequest_create();
        if (ParsedRequest_parse(request, buffer, bytes_received) < 0) {
            sendErrorMessage(client_socket, 400);
        } else {
            if (strcmp(request->method, "GET") == 0) {
                if (request->host && request->path && checkHTTPversion(request->version) == 1) {
                    if (handle_request(client_socket, request, buffer, NULL) == -1) {
                        sendErrorMessage(client_socket, 500);
                    }
                } else {
                    sendErrorMessage(client_socket, 400); // Bad request for invalid host/path/version
                }
            } else {
                sendErrorMessage(client_socket, 501); // Not Implemented
            }
        }
        ParsedRequest_destroy(request);
    } else if (bytes_received < 0) {
        perror("Receive failed");
    } else {
        printf("Client disconnected before sending data.\n");
    }

    close(client_socket);
    free(buffer);
    sem_post(&semaphore);
    return NULL;
}





int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <port_number>\n", argv[0]);
        return 1;
    }

    port_number = atoi(argv[1]);
    if (port_number <= 0 || port_number > 65535) {
        fprintf(stderr, "Invalid port number.\n");
        return 1;
    }

    printf("Proxy server starting on port %d...\n", port_number);

    sem_init(&semaphore, 0, MAX_CLIENTS);

    proxy_socketId = socket(AF_INET, SOCK_STREAM, 0);
    if (proxy_socketId < 0) {
        perror("Socket creation failed");
        return 1;
    }

    int enable = 1;
    if (setsockopt(proxy_socketId, SOL_SOCKET, SO_REUSEADDR, &enable, sizeof(int)) < 0) {
        perror("setsockopt(SO_REUSEADDR) failed");
    }

    struct sockaddr_in server_addr;
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(port_number);

    if (bind(proxy_socketId, (struct sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
        perror("Bind failed");
        close(proxy_socketId);
        return 1;
    }

    if (listen(proxy_socketId, MAX_CLIENTS) < 0) {
        perror("Listen failed");
        close(proxy_socketId);
        return 1;
    }

    printf("Proxy server listening on port %d.\n", port_number);

    int i = 0;
    while (1) {
        struct sockaddr_in client_addr;
        socklen_t client_len = sizeof(client_addr);
        int *client_socket_ptr = malloc(sizeof(int));
        if (!client_socket_ptr) {
            perror("Failed to allocate memory for client socket");
            continue;
        }

        *client_socket_ptr = accept(proxy_socketId, (struct sockaddr*)&client_addr, &client_len);
        if (*client_socket_ptr < 0) {
            perror("Accept failed");
            free(client_socket_ptr);
            continue;
        }

        sem_wait(&semaphore); // Wait for a free slot

        if (pthread_create(&tid[i], NULL, thread_fn, (void*)client_socket_ptr) != 0) {
            perror("Thread creation failed");
            close(*client_socket_ptr);
            free(client_socket_ptr);
            sem_post(&semaphore);
        }

        i = (i + 1) % MAX_CLIENTS;
    }

    close(proxy_socketId);
    sem_destroy(&semaphore);
    return 0;
}











