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

#include "proxy_parse.h"
#include "cache.h"
#include "proxy_utils.h"
#include "config.h"

#define MAX_CLIENTS 400

sem_t semaphore;
pthread_mutex_t lock;

void* thread_fn(void* socketNew);
int handle_request(int clientSocket, struct ParsedRequest *request, char *tempReq);

int main(int argc, char * argv[]) {

	int port_number = 8080;
	int proxy_socketId;
	struct sockaddr_in server_addr, client_addr;

    sem_init(&semaphore,0,MAX_CLIENTS);
    pthread_mutex_init(&lock,NULL);
    initialize_cache();

	if(argc == 2)
	{
		port_number = atoi(argv[1]);
	}
	else
	{
		printf("Usage: %s <port>\n", argv[0]);
		exit(1);
	}

	proxy_socketId = socket(AF_INET, SOCK_STREAM, 0);

	if( proxy_socketId < 0)
	{
		perror("Failed to create socket");
		exit(1);
	}

	int reuse =1;
	if (setsockopt(proxy_socketId, SOL_SOCKET, SO_REUSEADDR, (const char*)&reuse, sizeof(reuse)) < 0) 
        perror("setsockopt(SO_REUSEADDR) failed");

	bzero((char*)&server_addr, sizeof(server_addr));  
	server_addr.sin_family = AF_INET;
	server_addr.sin_port = htons(port_number);
	server_addr.sin_addr.s_addr = INADDR_ANY;

	if( bind(proxy_socketId, (struct sockaddr*)&server_addr, sizeof(server_addr)) < 0 )
	{
		perror("Port is not free");
		exit(1);
	}
	printf("Binding on port: %d\n",port_number);

	if(listen(proxy_socketId, MAX_CLIENTS) < 0 )
	{
		perror("Error while Listening !");
		exit(1);
	}

	int i = 0;
	pthread_t tid[MAX_CLIENTS];
	int client_socketIds[MAX_CLIENTS];

	while(1)
	{
		socklen_t client_len = sizeof(client_addr);
		client_socketIds[i] = accept(proxy_socketId, (struct sockaddr*)&client_addr, &client_len);

		if(client_socketIds[i] < 0)
		{
			fprintf(stderr, "Error in Accepting connection !\n");
			continue;
		}

		struct sockaddr_in* client_pt = (struct sockaddr_in*)&client_addr;
		struct in_addr ip_addr = client_pt->sin_addr;
		char str[INET_ADDRSTRLEN];
		inet_ntop( AF_INET, &ip_addr, str, INET_ADDRSTRLEN );
		printf("Client is connected with port number: %d and ip address: %s \n",ntohs(client_addr.sin_port), str);
		pthread_create(&tid[i],NULL,thread_fn, (void*)&client_socketIds[i]);
		i++; 
	}

	close(proxy_socketId);
 	return 0;
}

void* thread_fn(void* socketNew)
{
	sem_wait(&semaphore); 
	
	int* t= (int*)(socketNew);
	int socket=*t;
	char *buffer = (char*)calloc(MAX_BYTES,sizeof(char));
	
	bzero(buffer, MAX_BYTES);
	int bytes_received = recv(socket, buffer, MAX_BYTES, 0);
	
	while(bytes_received > 0)
	{
		int len = strlen(buffer);
		if(strstr(buffer, "\r\n\r\n") == NULL)
		{	
			bytes_received = recv(socket, buffer + len, MAX_BYTES - len, 0);
		}
		else{
			break;
		}
	}

	char *tempReq = (char*)malloc(strlen(buffer)*sizeof(char)+1);
	strcpy(tempReq, buffer);
	
	cache_element* cached = find(tempReq);

	if( cached != NULL){
		int size=cached->len;
		int pos=0;
		char response[MAX_BYTES];
		while(pos<size){
			bzero(response,MAX_BYTES);
			memcpy(response, cached->data + pos, (size - pos > MAX_BYTES) ? MAX_BYTES : size - pos);
			send(socket,response, (size - pos > MAX_BYTES) ? MAX_BYTES : size - pos,0);
			pos += MAX_BYTES;
		}
		printf("Data retrieved from the Cache\n");
	}
	else if(bytes_received > 0)
	{
		int len = strlen(buffer); 
		struct ParsedRequest* request = ParsedRequest_create();
		
		if (ParsedRequest_parse(request, buffer, len) < 0) 
		{
		   	sendErrorMessage(socket, 400);
		}
		else
		{	
			if(!strcmp(request->method,"GET"))							
			{
				if( request->host && request->path && (checkHTTPversion(request->version) == 1) )
				{
					if(handle_request(socket, request, tempReq) < 0)
					{	
						sendErrorMessage(socket, 500);
					}

				}
				else
					sendErrorMessage(socket, 500);

			}
            else
            {
                sendErrorMessage(socket, 501);
            }
    
		}
		ParsedRequest_destroy(request);

	}

	else if( bytes_received < 0)
	{
		perror("Error in receiving from client.");
	}
	else if(bytes_received == 0)
	{
		printf("Client disconnected!\n");
	}

	shutdown(socket, SHUT_RDWR);
	close(socket);
	free(buffer);
	sem_post(&semaphore);	
	free(tempReq);
	return NULL;
}


int handle_request(int clientSocket, struct ParsedRequest *request, char *tempReq)
{
	char *buf = (char*)malloc(sizeof(char)*MAX_BYTES);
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
	}

	int server_port = 80;
	if(request->port != NULL)
		server_port = atoi(request->port);

	int remoteSocketID = connectRemoteServer(request->host, server_port);

	if(remoteSocketID < 0)
		return -1;

	send(remoteSocketID, buf, strlen(buf), 0);

	char* response_buffer = (char*)malloc(MAX_ELEMENT_SIZE);
	int total_bytes_received = 0;
	int bytes_received;

	while((bytes_received = recv(remoteSocketID, response_buffer + total_bytes_received, MAX_ELEMENT_SIZE - total_bytes_received, 0)) > 0){
		send(clientSocket, response_buffer + total_bytes_received, bytes_received, 0);
		total_bytes_received += bytes_received;
	}

	if(total_bytes_received > 0){
		add_cache_element(response_buffer, total_bytes_received, tempReq);
	}

	free(response_buffer);
	free(buf);
 	close(remoteSocketID);
	return 0;
}