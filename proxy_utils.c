#include "proxy_utils.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <netdb.h>
#include <arpa/inet.h>
#include <unistd.h>


int connectRemoteServer(char* host_addr, int port_num) {
    int remoteSocket = socket(AF_INET, SOCK_STREAM, 0);
    if (remoteSocket < 0) return -1;

    struct hostent* host = gethostbyname(host_addr);
    if (host == NULL) return -1;

    struct sockaddr_in server_addr;
    bzero(&server_addr, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(port_num);
    bcopy((char*)host->h_addr, (char*)&server_addr.sin_addr.s_addr, host->h_length);

    if (connect(remoteSocket, (struct sockaddr*)&server_addr, sizeof(server_addr)) < 0) return -1;

    return remoteSocket;
}

int sendErrorMessage(int socket, int status_code) {
    char str[1024];
    char* title;
    char* body;

    switch (status_code) {
        case 400: title = "400 Bad Request"; body = "Bad Request"; break;
        case 501: title = "501 Not Implemented"; body = "Not Implemented"; break;
        case 500: title = "500 Internal Server Error"; body = "Internal Server Error"; break;
        default: return -1;
    }

    sprintf(str, "HTTP/1.1 %s\r\nContent-Type: text/html\r\n\r\n<HTML><HEAD><TITLE>%s</TITLE></HEAD><BODY><H1>%s</H1></BODY></HTML>", title, title, body);

    ssize_t bytes_sent = send(socket, str, strlen(str), 0);
    if (bytes_sent < 0) {
        perror("Failed to send error message");
        return -1;
    }
    printf("[+] Sent error message: %s (%zd bytes)\n", str, bytes_sent);
    return 1;
}

int checkHTTPversion(char *msg)
{
	int version = -1;

	if(strncmp(msg, "HTTP/1.1", 8) == 0)
	{
		version = 1;
	}
	else if(strncmp(msg, "HTTP/1.0", 8) == 0)
	{
		version = 1;
	}
	else
	{
		version = -1;
	}

	return version;
}