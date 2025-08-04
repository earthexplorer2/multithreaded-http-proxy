#ifndef PROXY_UTILS_H
#define PROXY_UTILS_H

#include "proxy_parse.h"

// Function prototypes for utility functions
int sendErrorMessage(int socket, int status_code);
int checkHTTPversion(char *msg);
int connectRemoteServer(char* host_addr, int port_num);

#endif // PROXY_UTILS_H