/**
 * @copyright Copyright (c) 2025 iRobot Corporation. All Rights Reserved.
 * @file irobotsdk_private.h
 * @author iRobot
 * @brief  header file for the private IPC API interface to iRobot Connectivity Interface SDK
 * @version 1.0.0
 * @date 2025-05-06
 */

#ifndef _IROBOT_SDK_PRIVATE_H_
#define _IROBOT_SDK_PRIVATE_H_

#include <ipcinterface.h>
#include "irobotsdk.h"


/**
 * Call this function to initialize IPC and register callback functions
 * the caller of this function is responsible for calling irobotsdk_deinit_private
 * to free up the resources allocated by this function.
 */
ipc_init_t* irobotsdk_init_private(const irobotsdk_init_t *params, const irobotsdk_callback_config_t* callbacks);

/* Call this in a thread to listen for messages and enable callbacks registered above. */
void* irobotsdk_receive_loop_private(ipc_init_t* instance, int timeout_ms_override);

/**
 * @brief Sends a property update to a remote system in multiple packets.
 *
 * Operational entrypoints to send data to remote listener.
 * If the JSON string is empty, an error is returned.
 * Additional functions to be added as needed.
 * Upon return, caller may free memory / buffers. These functions will return quickly (will not block)
 *
 * @param[in] json_str The JSON formatted string containing the property update data.
 *
 * @return 0 on success, or a non-zero error code on failure.
 *           non zero otherwise
 */
int irobotsdk_send_pdata_private(ipc_init_t* instance, const char* json_str);

/**
 * @brief   Stops ipc receive loop if running.
 * @return  none.
 */
void irobotsdk_stop_recv_loop_private(ipc_init_t* instance);

/**
 * @brief   Destroy ipc instance.
 * @return  none.
 */
void irobotsdk_deinit_private(ipc_init_t* instance);

#endif

