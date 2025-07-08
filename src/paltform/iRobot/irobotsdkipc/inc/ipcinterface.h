/**
 * @copyright Copyright (c) 2024 iRobot Corporation. All Rights Reserved.
 * @file ipcinterface.h
 * @author iRobot
 * @brief Placeholder IPC implementation for development. Not intended for use outside of iRobotSDK
 */

#ifndef _IPC_INTERFACE_H_
#define _IPC_INTERFACE_H_

#define MAX_BUFFER_LEN  (512)
#define DEFAULT_POLL_TIMEOUT_MS  (1000)
#define LOG_TS_BUFFER_LEN (32)

#include <inttypes.h>
#include <stdbool.h>
#include <sys/time.h>
#include <stdio.h>
#include <sys/un.h>
#include <time.h>


//forward declaration of struct ipc_init_t
typedef struct ipc_init_t ipc_init_t;

/**
 * @interface internal_recv_data_callback
 * @brief   Interface called by the SDK when data has been received over IPC.
 *
 *          Memory used for attr_vals will be freed up by the caller on return of this function,
 *          so be sure to copy any values that you wish to keep beyond the execution of the function.
 * 
 * @param[in]   -instance: ipc socket instance
 *              -buffer: received buffer. Shall be NULL if buffer_len is 0
 *              -buffer_len: length of returned buffer
 */
typedef int (*internal_recv_data_callback)(struct ipc_init_t* instance, char* buffer, int buffer_len);

/* Callback function(s) */
typedef struct {
    internal_recv_data_callback received_data_callback;         /* an internal callback for parsing the IPC frame */
    int (*external_recv_data_callback)(const char *json_str);   /* meant to be provided by the application integrating with this IPC library*/
} ipc_callback_config_t;

typedef struct ipc_init_t {
    bool stop_ipc_receive_loop;     /* ipc_receive_loop will keep running while this is false */
    int sock_fd;
    const char *send_sock_path;     /* Socket file path for outgoing data (to peer) */
    const char *receive_sock_path;  /* Socket file path for incoming data (from peer) */
    struct sockaddr_un addr_local;
    struct sockaddr_un addr_remote;
    ipc_callback_config_t callbacks;
} ipc_init_t;

/**
 * @brief Initialize the SDK
 *
 *         This must be called exactly once before the use of any other ipcinterface function.
 * 
 * @param[in]   -ipc instance : Initialization params
 * @return      -ipc socket instance on success else NULL on error
 */
ipc_init_t* ipc_init(const ipc_init_t* ipc_init_params);

/**
 * @brief IPC callback register function
 *
 * @param[in]   -instance : IPC Instance
 * @param[in]   -callbacks : IPC data received callback function
 * @return      0 on success, -1 on error
 */
int ipc_register_callbacks(ipc_init_t* instance, const ipc_callback_config_t* callbacks);

/**
 * @brief   Send one data item over IPC.
 *          This call does not wait for a response.
 * @param   -instance: ipc socket instance
 *          -buffer: to send buffer data
 *          -buffer_len: length of sending buffer
 * 
 * @return  0 on success, anything else is an error.
 */
int ipc_send_buffer(ipc_init_t* instance, const char* buffer, int buffer_len);

/**
 * @brief   Loop forever to receive and call pre-registered callbacks
 * @param   -instance: ipc socket instance
 *          -timeout_ms_override: timeout in ms
 * @return  0 on success, anything else is an error.
 */
int ipc_receive_loop(ipc_init_t* instance, int timeout_ms_override);

/**
 * @brief   destroy ipc instance if memory is allocated
 * @param   -instance: ipc socket instance
 */
void ipc_destroy_instance(ipc_init_t* instance);

 /**
  * @brief Populates the provided buffer with a formatted date/time value appropriate for logging.
  * @param buffer Char buffer for holding current date/time value.
  */
void get_log_timestamp(char* buffer);

#endif
