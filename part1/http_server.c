#define _GNU_SOURCE

#include <errno.h>
#include <netdb.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#include "http.h"

#define BUFSIZE 512
#define LISTEN_QUEUE_LEN 5

int keep_going = 1;

void handle_sigint(int signo) {
    keep_going = 0;
}

int main(int argc, char **argv) {
    // First argument is directory to serve, second is port
    if (argc != 3) {
        printf("Usage: %s <directory> <port>\n", argv[0]);
        return 1;
    }
    // Uncomment the lines below to use these definitions:
    const char *serve_dir = argv[1];
    const char *port = argv[2];

    // TODO Complete the rest of this function
    // 1. Install the SIGINT handler
    struct sigaction sigact;
    sigact.sa_handler = handle_sigint;
    sigfillset(&sigact.sa_mask);
    sigact.sa_flags = 0;    // Note the lack of SA_RESTART
    if (sigaction(SIGINT, &sigact, NULL) == -1) {
        perror("sigaction");
        return 1;
    }

    // 2. Set up TCP server socket
    struct addrinfo hints, *res;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags = AI_PASSIVE; // Use my IP address

    if (getaddrinfo(NULL, port, &hints, &res) != 0) {
        perror("getaddrinfo failed");
        return 1;
    }


    // Create socket
    int server_socket = socket(res->ai_family, res->ai_socktype, res->ai_protocol);
    if (server_socket == -1) {
        perror("socket failed");
        return 1;
    }

    // Bind socket
    if (bind(server_socket, res->ai_addr, res->ai_addrlen) == -1) {
        perror("bind failed");
        close(server_socket);
        return 1;
    }

    // Listen for connections
    if (listen(server_socket, LISTEN_QUEUE_LEN) == -1) {
        perror("listen failed");
        close(server_socket);
        return 1;
    }

    freeaddrinfo(res);

    //main server loop, runs until cntrl +C
    while (keep_going) {
        // Accept a new client connection
        printf("Waiting for client to connect\n");
        int client_socket = accept(server_socket, NULL, NULL);
        if (client_socket == -1) {
            if (errno != EINTR) {
                perror("accept");
                close(server_socket);
                return 1;
            } else {
                break;
            }
         }
        printf("New client connected\n");

        // we read the HTTP request from client
        char resource[BUFSIZE];
        printf("Reading HTTP request...\n");

        int bytes_received = read_http_request(client_socket, resource);
        if (bytes_received == -1) {
            fprintf(stderr, "read_http_request failed: invalid request or there is a connection issue\n");
            close(client_socket);
            continue;
        } else {
            printf("Requested resource: %s\n", resource);
        }

        // Construct the full path, <serve_dir>/<requested_resource>
        char file_path[BUFSIZE];
        snprintf(file_path, BUFSIZE, "%s%s", serve_dir, resource);

        // Send response
        if (write_http_response(client_socket, file_path) == -1) {
            perror("write_http_response failed");
        }

        // close the client connection
        if (close(client_socket)!=0) {
            perror("close client_socket failed");
        }
    }
    // Cleanup
    if (close(server_socket)!=0){
        perror("close server_socket failed");
    }
    return 0;
}
