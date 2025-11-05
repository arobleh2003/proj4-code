#define _GNU_SOURCE

#include <errno.h>
#include <netdb.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#include <stdlib.h>

#include "connection_queue.h"
#include "http.h"

#define BUFSIZE 512
#define LISTEN_QUEUE_LEN 5
#define N_THREADS 5

typedef struct{
    connection_queue_t* queue;
    const char* serve_dir;
} args_t;

int keep_going = 1;
const char *serve_dir;

void handle_sigint(int signo) {
    keep_going = 0;
}

//Helper thread funcion for worker threads. Handles https requests
//from shared connection queue until shutdown

void* thread_func(void* arg) {
    args_t* args = (args_t*)arg;
    connection_queue_t* q = args->queue;

    const char* server_dir = args->serve_dir;

    while (keep_going) {
        int client_socket = connection_queue_dequeue(q);
        if (client_socket == -1) {
            break;
        }

        char resource[BUFSIZE];

        int bytes_received = read_http_request(client_socket, resource);
        if (bytes_received == -1) {
            fprintf(stderr, "read_http_request failed: invalid request or connection issue\n");
            close(client_socket);
            continue;}
        // } else {
        //     printf("Requested resource: %s\n", resource);
        // }

        // Construct the full path
        char file_path[BUFSIZE];
        snprintf(file_path, BUFSIZE, "%s%s", server_dir, resource);

        // Send response
        if (write_http_response(client_socket, file_path) == -1) {
            perror("write_http_response failed");
        }
        // Close the client connection
        if (close(client_socket)!=0) {
            perror("close client_socket failed");
        }
    }
    return NULL;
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

    struct sigaction sigact;
    sigact.sa_handler = handle_sigint;
    sigfillset(&sigact.sa_mask);
    sigact.sa_flags = 0;    // Note the lack of SA_RESTART
    if (sigaction(SIGINT, &sigact, NULL) == -1) {
        perror("sigaction");
        exit(EXIT_FAILURE);
    }

    //initialize connection queue
    connection_queue_t queue;
    if (connection_queue_init(&queue) != 0){
        fprintf(stderr, "failed initializing connection queue\n");
        exit(EXIT_FAILURE);
    }

    // block all possible signals before creating any additional thread
    sigset_t sigset, oldset;
    sigfillset(&sigset);
    if (sigprocmask(SIG_BLOCK, &sigset, &oldset) != 0) {
        perror("sigprocmask block");
        exit(EXIT_FAILURE);
    }

    //here we create thread pool
    pthread_t threads[N_THREADS];
    args_t args;
    args.queue = &queue;
    args.serve_dir = serve_dir;

    for (int i =0; i < N_THREADS; ++i){
        if (pthread_create(&threads[i], NULL,thread_func, &args) != 0){
            perror("pthread_create");
            exit(EXIT_FAILURE);
        }
    }

    // restore old signal mask so main thread can handle signals
    if (sigprocmask(SIG_SETMASK, &oldset, NULL) != 0){
        perror("sigprocmask restored");
        exit(EXIT_FAILURE);
    }

    // Get address info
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
    // Main accept loop
    while (keep_going) {
        // Accept a new client connection
        // printf("Waiting for client to connect\n");
        int client_socket = accept(server_socket, NULL, NULL);
        if (client_socket == -1) {
            if (errno == EINTR) {
                continue;
            }
            perror("accept");
            break;
        }
        // printf("New client connected\n");

        if (connection_queue_enqueue(&queue, client_socket) != 0) {
            fprintf(stderr, "Failed to enqueue connection\n");
            close(client_socket);
        }
    }


    if (close(server_socket)!=0){
        perror("close server_socket failed");

    }
// Shutdown
    if (connection_queue_shutdown(&queue)!=0){
        fprintf(stderr, "connection_queue_shutdown failed\n");
    }

    // wait for all worker threads to finish
    for (int i = 0; i < N_THREADS; ++i) {
        if(pthread_join(threads[i], NULL)!=0){
            fprintf(stderr, "pthread_join failed\n");
        }
    }

    if (connection_queue_free(&queue)!=0){
        fprintf(stderr, "connection_queue_free failed\n");
    }

    return 0;
}
