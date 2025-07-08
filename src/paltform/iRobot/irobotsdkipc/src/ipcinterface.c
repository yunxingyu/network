/**
 * @copyright Copyright (c) 2024 iRobot Corporation. All Rights Reserved.
 * @file ipcinterface.c
 * @author iRobot
 * @brief Placeholder IPC implementation for development. Not intended for use outside of iRobotSDK
 */

#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/epoll.h>
#include <sys/socket.h>
#include <unistd.h>
#include "ipcinterface.h"

/* Initialize socket and bind */
ipc_init_t* ipc_init(const ipc_init_t* ipc_init_params) {
    int rv = 0;

    /* Validate input */
    if (ipc_init_params->send_sock_path == NULL || ipc_init_params->receive_sock_path == NULL) {
        printf("ipc_init: ERROR: Must specify both SEND and RECEIVE paths\n");
        return NULL;
    }

    ipc_init_t* instance = (ipc_init_t*)calloc(1, sizeof(ipc_init_t));
     if (!instance) {
        printf("ipc_init: ERROR: Memory allocation failed in ipc instance creation.\n");
        return NULL;
    }

    instance->send_sock_path = ipc_init_params->send_sock_path;
    instance->receive_sock_path = ipc_init_params->receive_sock_path;
    
    printf("ipc_init: socket paths are remote-send=%s, local-receive=%s\n", instance->send_sock_path, instance->receive_sock_path);

    /* Create socket */
    instance->sock_fd = socket(AF_UNIX, SOCK_DGRAM, 0);

    if (instance->sock_fd == -1) {
        printf("ipc_init: Failed to initialize client socket!\n");
        ipc_destroy_instance(instance);
        return NULL;
    }

    /* Initialize local and remote appropriately */
    instance->addr_local.sun_family = AF_UNIX;
    instance->addr_remote.sun_family = AF_UNIX;
    strncpy(instance->addr_local.sun_path, instance->receive_sock_path, sizeof(instance->addr_local.sun_path)-1); /* allow room trailing NUL */
    strncpy(instance->addr_remote.sun_path, instance->send_sock_path, sizeof(instance->addr_remote.sun_path)-1);

    /* TODO: clean up more elegantly... delete previous socket-files if exist */
    if (0 == access(instance->addr_local.sun_path, F_OK)){
        rv = unlink(instance->addr_local.sun_path);
    }
    if (rv != 0) {
        printf("ipc_init: Failed to unlink existing receive-socket file=%s\n", instance->addr_local.sun_path);
        ipc_destroy_instance(instance);
        return NULL;
    }

    printf("ipc_init: Attempting to initialize and bind with local-receive=%s\n", instance->addr_local.sun_path);
    rv = bind(instance->sock_fd, (struct sockaddr*) &instance->addr_local, sizeof(struct sockaddr_un));
    if (rv != 0) {
        printf("ipc_init: Failed to bind to %s\n", instance->addr_local.sun_path);
        ipc_destroy_instance(instance);
        return NULL;
    }
    printf("ipc_init: Successfully initialized.\n");
    return instance;
}

int ipc_register_callbacks(ipc_init_t* instance, const ipc_callback_config_t* callbacks) {
    if (!instance || !callbacks) {
        printf("ipc_register_callbacks: ERROR: Invalid parameters.\n");
        return -1;
    }
    instance->callbacks = *callbacks;
    return 0;
}


int ipc_send_buffer(ipc_init_t* instance, const char* buffer, int buffer_len) {
    if (!instance || instance->sock_fd == -1 || !buffer || buffer_len <= 0) {
        printf("ipc_send_buffer: ERROR: Invalid send parameters.\n");
        return -1;
    }
    char ts_buf[LOG_TS_BUFFER_LEN] = {0};
    get_log_timestamp(ts_buf);
    printf("%s [IPC] send_buffer: Sending via socket path '%s': >>>%s>>>\n", ts_buf, instance->addr_remote.sun_path, buffer);
    /* TODO: add actual send via socket */
    ssize_t count = sendto(instance->sock_fd,
                           buffer,
                           buffer_len,
                           MSG_DONTWAIT,
                           (struct sockaddr*) &instance->addr_remote,
                           sizeof(instance->addr_remote));

    /* Validate length matches count */
    if ((int)count == buffer_len) {
        printf("send_buffer: successfully sent %d bytes\n", buffer_len);
        return 0;  /* success */
    }
    else {
        printf("send_buffer: FAILED: sendto rv=%d: %s\n", (int)count, strerror(errno));
        return 1000 + count;  /* return pass-through of sendto error */
    }
}

ssize_t receive_buffer(ipc_init_t* instance, void *pBuffer, size_t length, int timeout_ms) {
    if (!instance || instance->sock_fd == -1 || !pBuffer) {
        printf("receive_buffer: ERROR: Invalid receive parameters.\n");
        return -1;
    }
    struct epoll_event event;
    int epoll_fd = epoll_create(1);

    if(epoll_fd == -1)
    {
        printf("receive_buffer: failed to initialize epoll_event\n");
        return -1;
    }

    event.events  = EPOLLIN;
    event.data.fd = 0;

    if(epoll_ctl(epoll_fd, EPOLL_CTL_ADD, instance->sock_fd, &event) != 0)
    {
        printf("receive_buffer: failed to initialize epoll_ctl\n");
        close(epoll_fd);
        return -1;
    }

    ssize_t count = 0;
    // Block for timeout_ms 
    if(epoll_wait(epoll_fd, &event, 1, timeout_ms) > 0) {
        count = recvfrom(instance->sock_fd,
                         pBuffer, 
                         length, 
                         MSG_DONTWAIT, // return immediately
                         NULL,
                         NULL);
    }

    close(epoll_fd);
    return count;
}

int ipc_receive_loop(ipc_init_t* instance, int timeout_ms_override) {
    if (!instance || !instance->callbacks.received_data_callback) return -1;
    ssize_t count = 0;
    char buffer[MAX_BUFFER_LEN] = {0};
    int timeout_ms = DEFAULT_POLL_TIMEOUT_MS;
    if (timeout_ms_override > 0) {
        timeout_ms = timeout_ms_override;
    }
    instance->stop_ipc_receive_loop = false;
    printf("receive_loop: starting with timeout_ms=%d\n", timeout_ms);
    while (!instance->stop_ipc_receive_loop) {
        memset(buffer, 0, MAX_BUFFER_LEN);
        count = receive_buffer(instance, buffer, MAX_BUFFER_LEN, timeout_ms);
        if (count > 0) {
//            printf("receive_loop: received %ld bytes; invoking callback...\n", count);
            instance->callbacks.received_data_callback(instance, buffer, count);
        }
        else {
            // printf("receive_loop: timed out with no message; looping...\n");
        }
    }
    return 0;
}

void ipc_destroy_instance(ipc_init_t* instance) {
    if (instance) {
        close(instance->sock_fd);
        free(instance);
    }
}

void get_log_timestamp(char* buffer)
{
    struct timeval tv;
    struct tm *tm;
    char tm_buf[25] = {0}; // e.g., 1970-01-01 00:01:15
    gettimeofday(&tv, NULL);
    tm = localtime(&tv.tv_sec);
    strftime(tm_buf, sizeof(tm_buf), "%Y-%m-%d %H:%M:%S", tm);
    sprintf(buffer, "[%s.%03hu]", tm_buf, (unsigned short)(tv.tv_usec / 1000));
}
