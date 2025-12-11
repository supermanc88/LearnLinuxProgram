/*
 * eventfd with UDS (Unix Domain Socket) File Descriptor Transfer Example
 *
 * This program demonstrates:
 * 1. Creating an eventfd for event notification
 * 2. Transferring the eventfd file descriptor between processes using UDS
 * 3. Using SCM_RIGHTS ancillary data to pass file descriptors
 * 4. Signaling events across processes via the shared eventfd
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/eventfd.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <errno.h>
#include <stdint.h>

#define BUFFER_SIZE 256

/*
 * Send a file descriptor over a Unix Domain Socket
 * Uses sendmsg() with SCM_RIGHTS to transfer the fd
 */
int send_fd(int socket, int fd_to_send) {
    struct msghdr msg = {0};
    struct cmsghdr *cmsg;
    char buf[CMSG_SPACE(sizeof(int))];
    char data[1] = {'X'};  // Dummy data (at least 1 byte needed)
    struct iovec iov = {
        .iov_base = data,
        .iov_len = sizeof(data)
    };

    msg.msg_iov = &iov;
    msg.msg_iovlen = 1;
    msg.msg_control = buf;
    msg.msg_controllen = sizeof(buf);

    cmsg = CMSG_FIRSTHDR(&msg);
    cmsg->cmsg_level = SOL_SOCKET;
    cmsg->cmsg_type = SCM_RIGHTS;
    cmsg->cmsg_len = CMSG_LEN(sizeof(int));

    memcpy(CMSG_DATA(cmsg), &fd_to_send, sizeof(int));

    if (sendmsg(socket, &msg, 0) < 0) {
        perror("sendmsg");
        return -1;
    }

    return 0;
}

/*
 * Receive a file descriptor from a Unix Domain Socket
 * Uses recvmsg() with SCM_RIGHTS to receive the fd
 */
int recv_fd(int socket) {
    struct msghdr msg = {0};
    struct cmsghdr *cmsg;
    char buf[CMSG_SPACE(sizeof(int))];
    char data[1];
    struct iovec iov = {
        .iov_base = data,
        .iov_len = sizeof(data)
    };
    int fd = -1;

    msg.msg_iov = &iov;
    msg.msg_iovlen = 1;
    msg.msg_control = buf;
    msg.msg_controllen = sizeof(buf);

    if (recvmsg(socket, &msg, 0) < 0) {
        perror("recvmsg");
        return -1;
    }

    cmsg = CMSG_FIRSTHDR(&msg);
    if (cmsg == NULL || cmsg->cmsg_type != SCM_RIGHTS) {
        fprintf(stderr, "Failed to receive file descriptor\n");
        return -1;
    }

    memcpy(&fd, CMSG_DATA(cmsg), sizeof(int));

    return fd;
}

/*
 * Child process function
 * Receives the eventfd, performs some work, then signals the parent
 */
void child_process(int socket_fd) {
    printf("[Child] Process started (PID: %d)\n", getpid());

    // Receive the eventfd from parent
    printf("[Child] Waiting to receive eventfd...\n");
    int eventfd_fd = recv_fd(socket_fd);
    if (eventfd_fd < 0) {
        fprintf(stderr, "[Child] Failed to receive eventfd\n");
        exit(EXIT_FAILURE);
    }
    printf("[Child] Received eventfd: %d\n", eventfd_fd);

    // Simulate some work
    printf("[Child] Performing some work...\n");
    sleep(2);

    // Signal the parent by writing to eventfd
    uint64_t value = 1;
    printf("[Child] Signaling parent via eventfd (writing value: %llu)...\n",
           (unsigned long long)value);
    if (write(eventfd_fd, &value, sizeof(value)) != sizeof(value)) {
        perror("[Child] write to eventfd");
        exit(EXIT_FAILURE);
    }

    printf("[Child] Signal sent successfully\n");

    // Do more work and send another signal
    sleep(1);
    value = 5;
    printf("[Child] Sending another signal (value: %llu)...\n",
           (unsigned long long)value);
    if (write(eventfd_fd, &value, sizeof(value)) != sizeof(value)) {
        perror("[Child] write to eventfd");
        exit(EXIT_FAILURE);
    }

    close(eventfd_fd);
    close(socket_fd);
    printf("[Child] Process exiting\n");
    exit(EXIT_SUCCESS);
}

/*
 * Parent process function
 * Creates eventfd, sends it to child, and waits for notifications
 */
void parent_process(int socket_fd, int eventfd_fd) {
    printf("[Parent] Process started (PID: %d)\n", getpid());

    // Send the eventfd to child
    printf("[Parent] Sending eventfd to child...\n");
    if (send_fd(socket_fd, eventfd_fd) < 0) {
        fprintf(stderr, "[Parent] Failed to send eventfd\n");
        exit(EXIT_FAILURE);
    }
    printf("[Parent] eventfd sent successfully\n");

    // Wait for events from child
    printf("[Parent] Waiting for events from child...\n");

    uint64_t event_count;
    int events_received = 0;

    while (events_received < 2) {
        ssize_t s = read(eventfd_fd, &event_count, sizeof(event_count));
        if (s != sizeof(event_count)) {
            if (errno == EAGAIN) {
                // Would block (if non-blocking mode)
                continue;
            }
            perror("[Parent] read from eventfd");
            break;
        }

        events_received++;
        printf("[Parent] Event received! Counter value: %llu (event #%d)\n",
               (unsigned long long)event_count, events_received);
    }

    // Wait for child to exit
    printf("[Parent] Waiting for child to exit...\n");
    int status;
    wait(&status);

    if (WIFEXITED(status)) {
        printf("[Parent] Child exited with status: %d\n", WEXITSTATUS(status));
    }

    close(eventfd_fd);
    close(socket_fd);
    printf("[Parent] Process exiting\n");
}

int main(void) {
    printf("=== eventfd with UDS File Descriptor Transfer Example ===\n\n");

    // Create a Unix Domain Socket pair for communication
    int sockets[2];
    if (socketpair(AF_UNIX, SOCK_DGRAM, 0, sockets) < 0) {
        perror("socketpair");
        exit(EXIT_FAILURE);
    }
    printf("Created Unix Domain Socket pair: [%d, %d]\n", sockets[0], sockets[1]);

    // Create an eventfd
    // EFD_CLOEXEC: Close on exec
    // Initial counter value: 0
    int eventfd_fd = eventfd(0, EFD_CLOEXEC);
    if (eventfd_fd < 0) {
        perror("eventfd");
        exit(EXIT_FAILURE);
    }
    printf("Created eventfd: %d\n\n", eventfd_fd);

    // Fork to create child process
    pid_t pid = fork();

    if (pid < 0) {
        perror("fork");
        exit(EXIT_FAILURE);
    } else if (pid == 0) {
        // Child process
        close(sockets[0]);  // Child uses sockets[1]
        child_process(sockets[1]);
    } else {
        // Parent process
        close(sockets[1]);  // Parent uses sockets[0]
        parent_process(sockets[0], eventfd_fd);
    }

    printf("\n=== Example completed ===\n");
    return 0;
}

