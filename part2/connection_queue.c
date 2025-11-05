#include "connection_queue.h"

#include <stdio.h>
#include <string.h>

int connection_queue_init(connection_queue_t *queue) {
    // TODO Not yet implemented
    queue->length = 0;
    queue->read_idx = 0;
    queue->write_idx = 0;
    queue->shutdown = 0;

    // Initialize synchronization primitives here
    if (pthread_mutex_init(&queue->mutex, NULL) != 0) {
        return -1;
    }

    if (pthread_cond_init(&queue->empty, NULL) != 0) {
        return -1;
    }

    if (pthread_cond_init(&queue->full, NULL) != 0) {
        return -1;
    }
    return 0;
}

int connection_queue_enqueue(connection_queue_t *queue, int connection_fd) {
    // TODO Not yet implemented
    pthread_mutex_lock(&queue->mutex);

    //  If the queue is already full, blocks until space becomes available
    while (queue->length == CAPACITY && !queue->shutdown) {
        pthread_cond_wait(&queue->full, &queue->mutex);
    }

    // If the queue is shutdown, do not enqueue
    if (queue->shutdown) {
        pthread_mutex_unlock(&queue->mutex);
        return -1;
    }

    // new element is added to the queue
    queue->client_fds[queue->write_idx] = connection_fd;
    queue->write_idx = (queue->write_idx + 1) % CAPACITY;
    queue->length++;

    // Signal that there is now an item in the queue
    pthread_cond_signal(&queue->empty);

    pthread_mutex_unlock(&queue->mutex);
    return 0;
}


int connection_queue_dequeue(connection_queue_t *queue) {
    // TODO Not yet implemented
    pthread_mutex_lock(&queue->mutex);

    // Wait until there's something to dequeue
    while (queue->length == 0 && !queue->shutdown) {
        pthread_cond_wait(&queue->empty, &queue->mutex);
    }

    // If the queue is empty and shutdown is called
    if (queue->length == 0 && queue->shutdown) {
        pthread_mutex_unlock(&queue->mutex);
        return -1;
    }

    // removes a file descriptor from the queue
    int fd = queue->client_fds[queue->read_idx];
    queue->read_idx = (queue->read_idx + 1) % CAPACITY;
    queue->length--;

    // Signal that there is space in the queue for enqueuing
    pthread_cond_signal(&queue->full);
    pthread_mutex_unlock(&queue->mutex);
    return fd;
}



int connection_queue_shutdown(connection_queue_t *queue) {
    // TODO Not yet implemented
    pthread_mutex_lock(&queue->mutex);

    // Mark the queue as shutdown, unblock all threads blocked in enqueue
    queue->shutdown = 1;
    pthread_cond_broadcast(&queue->empty);
    pthread_cond_broadcast(&queue->full);

    pthread_mutex_unlock(&queue->mutex);
    return 0;
}

int connection_queue_free(connection_queue_t *queue) {
    // TODO Not yet implemented
    pthread_mutex_destroy(&queue->mutex);
    pthread_cond_destroy(&queue->empty);
    pthread_cond_destroy(&queue->full);
    return 0;
}
