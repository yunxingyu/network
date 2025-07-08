/**
 * @copyright Copyright (c) 2024 iRobot Corporation. All Rights Reserved.
 * @file irobotsdk.c
 * @author iRobot
 * @brief Main implementation to iRobot Connectivity Interface SDK
 */

#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "ipcinterface.h"
#include "irobotsdk.h"
#include "irobotsdk_private.h"


/* g_static_ipc_handler: hold the single socket ipc instance for the user who use the public irobotsdk API */
/* This instance overwritten whenever user call the irobotsdk_init public API */
static ipc_init_t *g_static_ipc_handler = NULL;

/**
 * @brief  Initialize the SDK, setting mandatory parameters for IPC and callback functions
 * @param[in]  -params: struct with IPC configuration. Note that these are not changeable after initialization.
 * @param[in]  -callbacks: struct with pointers to callback functions for receiving data.
 * @return  0 on success, anything else implies a parameter value problem.
 */
int irobotsdk_init(const irobotsdk_init_t* params, const irobotsdk_callback_config_t* callbacks) {
	if(g_static_ipc_handler != NULL) {
        ipc_destroy_instance(g_static_ipc_handler);
        g_static_ipc_handler = NULL;
    }

    g_static_ipc_handler = irobotsdk_init_private(params, callbacks);
    
	return (g_static_ipc_handler == NULL) ? -1 : 0;
}

/**
 * @brief   Destroy ipc instance.
 * @return  none.
 */
void irobotsdk_deinit(void) {
    if(g_static_ipc_handler == NULL) {
        printf("ERROR: g_static_ipc_handler is NULL \n");
        return;
    }
    irobotsdk_deinit_private(g_static_ipc_handler);
}

/**
 * @brief  Loop forever listening for messages
 * @param[in]  -timeout_ms_override: wait timeout in ms per loop (pass 0 to use implicit default timeout)
 */
/* TODO iRobot note: Thread this call in practice */
void* irobotsdk_receive_loop(void* timeout_ms_override) {
	if(g_static_ipc_handler == NULL) {
        printf("ERROR: g_static_ipc_handler is NULL \n");
        return NULL;
    }
    int timeout_ms = *((int*) timeout_ms_override);
	return irobotsdk_receive_loop_private(g_static_ipc_handler, timeout_ms);
}

/**
 * @brief Send Property update to remote in Multiple Packets
 */
int irobotsdk_send_pdata(const char* json_str)
{
    if(g_static_ipc_handler == NULL) {
        printf("ERROR: g_static_ipc_handler is NULL \n");
        return -1;
    }

    return irobotsdk_send_pdata_private(g_static_ipc_handler, json_str);
}

void irobotsdk_stop_recv_loop(void) {
    if(g_static_ipc_handler == NULL) {
        printf("ERROR: g_static_ipc_handler is NULL \n");
        return;
    }
    irobotsdk_stop_recv_loop_private(g_static_ipc_handler);
}