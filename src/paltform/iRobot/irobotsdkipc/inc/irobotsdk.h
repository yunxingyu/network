/**
 * @copyright Copyright (c) 2024 iRobot Corporation. All Rights Reserved.
 * @file irobotsdk.h
 * @author iRobot
 * @brief Main header file interface to iRobot Connectivity Interface SDK
 * @version 1.0.0
 * @date 2024-06-18
 */

#ifndef _IROBOT_SDK_H_
#define _IROBOT_SDK_H_

#include <inttypes.h>

#define IROBOTSDK_DEFAULT_DOWNSTREAM_SOCKET_PATH  "/tmp/irobotsdk_ipc_socket.downstream"
#define IROBOTSDK_DEFAULT_UPSTREAM_SOCKET_PATH    "/tmp/irobotsdk_ipc_socket.upstream"

/* Version as string (example: "1.2.3")
 * Version as integer represented by two digits for minor and patch; same example "1.2.3": 1 02 03 == 10203
 */
#define IROBOTSDK_VERSION_STRING  "1.2.0"
#define IROBOTSDK_VERSION_INTEGER (10000)

/* Set to 1 to enable debug prints */
#define DEBUG  0

/* Error macros */
#define ERROR_MEMORY_ALLOCATION         -100
#define ERROR_SERIALIZATION             -101
#define ERROR_BUFFER_OVERFLOW           -102
#define ERROR_IPC_SEND_FAILURE          -103
#define ERROR_INVALID_INPUT_DATA        -104
#define ERROR_NULL_VALUE                -105
#define ERROR_UNSUPPORTED_MSG_TYPE      -106
#define ERROR_UNSUPPORTED_MSG_FORMAT    -107

/* Macros for streaming multiple packets */
#define END_OF_STREAM                   0

/* TBD context */
typedef void context_t;

/* SDK initialization */
typedef struct {
    const char *send_sock_path;     /* Socket file path for outgoing data (to peer) */
    const char *receive_sock_path;  /* Socket file path for incoming data (from peer) */
} irobotsdk_init_t;

/* Define and register callback functions, invoked when data is received from remote sender. */
/* NOTE WELL: any string / char-pointer returned by this interface are ephemeral.
 * These callbacks should return very quickly (do not block)
 * Before these functions return, any data value to retain must be copied out.
 * Memory buffers will be freed by the SDK (caller manages memory)
 */
typedef int (*sdk_callback_f)(const char *json_str);
/* Currently unused typedef int (*sdk_callback_with_id_f)(const char *json_str, uint32_t sequence_id); */
typedef struct {
    sdk_callback_f    received_pdata_callback;     /* All Picea-defined and formatted data goes through this callback */
    /* More callbacks to be defined for WiFi/BLE radio control and data transfer to be added */
} irobotsdk_callback_config_t;

/**
 * @brief Call this function to initialize IPC and register callback functions
 * the caller of this function is responsible for calling irobotsdk_deinit when done using the IPC API
 */
int irobotsdk_init(const irobotsdk_init_t *params, const irobotsdk_callback_config_t* callbacks);

/* Call this in a thread to listen for messages and enable callbacks registered above. */
void* irobotsdk_receive_loop(void* timeout_ms_override);

/**
 * @brief Sends a property update to a remote system in multiple packets.
 *
 * This function splits the given JSON string into smaller chunks of a specified size and sends each chunk
 * as a separate message. The final chunk is sent with a different message type to indicate the end of the
 * data stream. If the JSON string is empty, an error is returned.
 * If there is only one stream, then it would send as PDATA message type to indicate the same.
 *
 * Operational entrypoints to send data to remote listener. Additional functions to be added as needed.
 * Upon return, caller may free memory / buffers. These functions will return quickly (will not block)
 *
 * @param[in] json_str The JSON formatted string containing the property update data.
 *
 * @return 0 on success, or a non-zero error code on failure.
 *           non zero otherwise
 */
int irobotsdk_send_pdata(const char* json_str);

/**
 * @brief   Stops ipc receive loop if running.
 * @return  none.
 */
void irobotsdk_stop_recv_loop(void);

/**
 * @brief   Destroy ipc instance.
 * @return  none.
 */
void irobotsdk_deinit(void);
/* TODO FUTURE: need to agree on the radio interface */

/* NOTE WELL: all intended entry points begin with irobotsdk_ */

#endif