/**
 * @copyright Copyright (c) 2025 iRobot Corporation. All Rights Reserved.
 * @file irobotsdk_private.c
 * @author iRobot
 * @brief Private IPC implementation to iRobot Connectivity Interface SDK
 */

#include <pthread.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "ipcinterface.h"
#include "irobotsdk_private.h"

/* Opaque data format "204", fields separated by | character.
 * All characters are UTF-8, and all before value are ASCII printable.
 * String PDATA must end in a NUL character (0x00, '\0')
 * Considering the multiple packets for larger data, below are message type
 * Message-Type : P { Entire payload data }
 * Message-Type : S { This is streamed data - more packets are expected }
 * Message-Type : E { Informs that streamed data as ended - no more packets are expected for the stream }
 *
 * VER_3C|SEQ_UHEX_8C|MESSAGE_TYPE_1C|DATA_TYPE_1C|||VALUE...
 * In this mannner, elements are as follows:
 *   [0]     is format-version-id (3 octets),
 *   [4-11]  is sequence-id (8 octets),
 *   [12]    is message-type {P/S/E} (1 octet)
 *   [13-15] is determined by message-type: PDATA: reserved (separators) for pdata; uppercase hex length (0..4095)
 *   [16] starts variable-length value
 *
 * Example for Picea data message, JSON:
 *    204|ABCD1234{P/S/E}|||{"msgId":"1718642794738133","method":"service.get_preference","params":{"map_id":1}}
 *    0   4       12        16
 *    204|ABCD1234XA12<BINARY_DATA_FOLLOWS>
 */
#define PAYLOAD_VERSION_204             "204"
#define PAYLOAD_SEPARATOR               '|'
#define MESSAGE_TYPE_PDATA              'P'
#define MESSAGE_TYPE_SDATA              'S'
#define MESSAGE_TYPE_EDATA              'E'
#define MESSAGE_TYPE_BINARY             'X'
#define HEADER_LEN                      16
#define MAX_CHUNK_LEN                   (MAX_BUFFER_LEN - HEADER_LEN - 1)

pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;

/* static irobotsdk_init_t g_init_params;  No need to store for now */
/* Sequence number. This will need to be protected to be reentrant or multi-threaded. */
/* 0 is an invalid (sentinel) request_id. Starts from 0x00000001 when sending */
static uint32_t g_seq_id_int = 0;

/* Forward reference, not intended for public consumption */
static int ipc_receive_data_callback(ipc_init_t* instance, char* buffer, int buffer_len);

/**
 * @brief  Initialize the SDK, setting mandatory parameters for IPC and callback functions
 * @param[in]  -params: struct with IPC configuration. Note that these are not changeable after initialization.
 * @param[in]  -callbacks: struct with pointers to callback functions for receiving data.
 * @return  on success : ipc instance valid pointer and  on error: NULL pointer.
 */
ipc_init_t* irobotsdk_init_private(const irobotsdk_init_t* params, const irobotsdk_callback_config_t* callbacks) {
    int rv = 0;
	ipc_init_t ipc_init_params;
	ipc_callback_config_t ipc_callbacks;

	printf("irobotsdk_init: iniitalizing with SDK version %s\n", IROBOTSDK_VERSION_STRING);

    /* Validate input */
    if (params->send_sock_path == NULL || params->receive_sock_path == NULL) {
        printf("irobotsdk_init: ERROR: Must specify both SEND and RECEIVE paths\n");
        return NULL;
    }

    /* flow down initialization of IPC */
	ipc_init_params.send_sock_path = params->send_sock_path;
	ipc_init_params.receive_sock_path = params->receive_sock_path;

	printf("irobotsdk_init: initializing IPC\n");
	ipc_init_t* instance = ipc_init(&ipc_init_params);
	if (instance == NULL) {
		printf("irobotsdk_init: ERROR: ipc_init failed\n");
		return NULL;
	}

	printf("irobotsdk_init: assigning requested callbacks\n");
	ipc_callbacks.external_recv_data_callback = *callbacks->received_pdata_callback;

    /* flow down initialization of primary receive-data callback */
	ipc_callbacks.received_data_callback = ipc_receive_data_callback;
	rv = ipc_register_callbacks(instance, &ipc_callbacks);
	if (rv != 0) {
		printf("irobotsdk_init: ERROR: callback registration failed: rv=%d\n", rv);
		ipc_destroy_instance(instance);
		return NULL;
	}

	printf("irobotsdk_init: success\n");
	return instance;
}

/**
 * @brief  Destroy ipc instance
 */
void irobotsdk_deinit_private(ipc_init_t* instance)
{
    ipc_destroy_instance(instance);
}

/**
 * @brief  Loop forever listening for messages
 * @param[in]  -timeout_ms_override: wait timeout in ms per loop (pass 0 to use implicit default timeout)
 */
/* TODO iRobot note: Thread this call in practice */
void* irobotsdk_receive_loop_private(ipc_init_t* instance, int timeout_ms_override) {
	int rv = 0;
	rv = ipc_receive_loop(instance, timeout_ms_override);
	/* Not expected to ever return */
	printf("irobotsdk_receive_loop: ERROR: return from ipc_receive_loop: rv=%d\n", rv);
	return NULL;
}

/**
 * @brief  Serialize and send pdata buffer with multiple packets.
 *         Helper function; not intended to be called directly
 */
static int serialize_and_send_pdata_format204(ipc_init_t* instance, const char* value, uint32_t req_id, char message_type) {

    int rv = 0;
    int buffer_len = 0;
    uint32_t my_req_id = 0;

    if (value == NULL) {
        printf("serialize_and_send_pdata_format204: ERROR: Value is NULL\n");
        rv = ERROR_NULL_VALUE;
        return rv;
    }

	/* TODO: change this to pool or static allocation with lock */
	char* buffer = (char*)malloc(MAX_BUFFER_LEN);
    if (buffer == NULL) {
        printf("serialize_and_send_pdata_format204: ERROR: Memory allocation for buffer failed\n");
        rv = ERROR_MEMORY_ALLOCATION;
        return rv;
    }

	/* Increment global counter regardless of if using explicit req_id or not */
	pthread_mutex_lock(&mutex);
	g_seq_id_int += 1;
    pthread_mutex_unlock(&mutex);

	/* if req_id is zero use global sequence ID; respect if nonzero */
	if (req_id == 0) {
		my_req_id = g_seq_id_int;
	}
	else {
		my_req_id = req_id;
	}

    // Start of message
    buffer_len = snprintf(buffer, MAX_BUFFER_LEN, PAYLOAD_VERSION_204 "|%08X%c|||%s", my_req_id, message_type, value);

    if (buffer_len <= 0) {
		printf("serialize_and_send_pdata_format204: ERROR: Failed to serialize (rv=%d); not sending\n", buffer_len);
        rv = ERROR_SERIALIZATION;
    } else {
        // Check for buffer overflow
        if (buffer_len >= MAX_BUFFER_LEN) {
            printf("serialize_and_send_pdata_format204: ERROR: Buffer overflow detected (buffer_len=%d)\n", buffer_len);
            rv = ERROR_BUFFER_OVERFLOW;
            free(buffer);
            return rv;
        }

        rv = ipc_send_buffer(instance, buffer, buffer_len);
        if (rv != 0) {
            printf("serialize_and_send_pdata_format204: ERROR: Failed to send buffer (rv=%d)\n", rv);
            rv = ERROR_IPC_SEND_FAILURE;
        } else {
    //		printf("Successfully sent buffer with %d bytes\n", buffer_len);
            rv = 0;
        }
    }

    free(buffer);
    return rv;
}

/**
 * @brief Send Property update to remote in Multiple Packets
 */
int irobotsdk_send_pdata_private(ipc_init_t* instance, const char* json_str) {
    int rv = 0;
    unsigned int chunk_size = MAX_CHUNK_LEN;
    unsigned int total_len = strlen(json_str);
    int num_chunks = 1;  // Number of chunks needed
    char chunk[MAX_CHUNK_LEN+1] = {0};
    char message_type = MESSAGE_TYPE_PDATA;

    do {
        // Error if the total length is zero
        if (total_len == 0) {
            printf("irobotsdk_send_pdata: ERROR: json_str length is zero\n");
            rv = ERROR_INVALID_INPUT_DATA;
            break;
        }
        printf("irobotsdk_send_pdata: INFO: Total Message Len: %u\n", total_len);
        if (total_len <= MAX_CHUNK_LEN) {
            message_type = MESSAGE_TYPE_PDATA;
            int rv = serialize_and_send_pdata_format204(instance, json_str, 0, message_type);
            if (rv != 0) {
                printf("irobotsdk_send_pdata: ERROR: Failed to send streamed data chunk (rv=%d)\n", rv);
                return rv;
            }
        } else {
            message_type = MESSAGE_TYPE_SDATA;
            num_chunks = ((total_len / chunk_size) + ((total_len % chunk_size == 0)? 0:1));  // Number of chunks needed

            for (int i = 0; i < num_chunks; ++i) {
                unsigned int start_idx = i * chunk_size;
                unsigned int end_idx = (i + 1) * chunk_size;
                if (end_idx > total_len) {
                     chunk_size = MAX_CHUNK_LEN - (end_idx - total_len);
                }
                // Create a substring for the current chunk
                memset(chunk, 0, MAX_CHUNK_LEN+1);
                strncpy(chunk, json_str + start_idx, chunk_size);
                chunk[strlen(chunk)] = '\0';

                if (i >= (num_chunks - 1)) {
                    message_type =  MESSAGE_TYPE_EDATA;
                }

                printf("irobotsdk_send_pdata: INFO: Chunk_id: %u, Chunk Len:%u, Message Type:%c\n", i, (unsigned int)strlen(chunk), message_type);
#if DEBUG
                printf("irobotsdk_send_pdata: DEBUG: Chunk:%s\n", chunk);
#endif
                // Send as a stream chunk
                int rv = serialize_and_send_pdata_format204(instance, chunk, 0, message_type);
                if (rv != 0) {
                    printf("irobotsdk_send_pdata: ERROR: Failed to send streamed data chunk (rv=%d)\n", rv);
                    return rv;
                }
            }
        }

    } while(0);

    return rv;
}

void irobotsdk_stop_recv_loop_private(ipc_init_t* instance) {
    printf("irobotsdk_stop_recv_loop: stopping the receiver loop\n");
    instance->stop_ipc_receive_loop = true;
}

/**
 * @brief Handle receipt of new incoming IPC data
 * Note: if buffer_len is zero, buffer is a null-terminated UTF-8 string
 * Note: Buffer is a format204, so is at least minimum length and NUL terminated
 * See defines above for description of magic numbers.
 */
static int ipc_receive_data_callback(ipc_init_t* instance, char* buffer, int buffer_len) {
    int rv = 0;
    static char *accumulated_data = NULL;  // Buffer to accumulate stream data
    static unsigned int accumulated_len = 0;  // Buffer size for accumulate stream data
    static int is_streaming = 0;
    char *ptr = NULL;
    int counter = 0;

    if (buffer == NULL) {
        printf("ipc_receive_data_callback: ERROR: Buffer is NULL\n");
        rv = ERROR_NULL_VALUE;
        return rv;
    }

	/* TODO Ensure buffer ends in NUL */
    char ts_buf[LOG_TS_BUFFER_LEN] = {0};
    get_log_timestamp(ts_buf);
	printf("%s ipc_receive_data_callback: INFO: received buffer of length %d: <<<%s<<<\n", ts_buf, buffer_len, buffer);

	if (0 != strncmp(buffer, PAYLOAD_VERSION_204, 3)) {
        printf("ipc_receive_data_callback: ERROR: Unsupported message format: message=%s\n", buffer);
        return ERROR_UNSUPPORTED_MSG_FORMAT;
    }
    char* seq_id_str = buffer+4;
    char message_type = buffer[12];
    char* value_str = buffer+16;
    uint32_t seq_id_int = 0;

    /* Replace trailing SEQ_ID separator with null terminator */
    buffer[12] = '\0';
    /* Ingest seq_id as integer */
    rv = sscanf(seq_id_str, "%X", &seq_id_int);
    if (rv != 1) {
        printf("ipc_receive_data_callback: ERROR: Failed to parse sequence ID from message: '%s'", seq_id_str);
        return rv;
    }

//		printf("Parsed message id=0x%08X message_type=%c with value=%s\n",
//		       seq_id_int, message_type, value_str);

    /* Delegate to callback based on message type */
    switch (message_type) {
        case MESSAGE_TYPE_PDATA: {
            // free accumulated data just in case
            if (is_streaming) {
                accumulated_len = 0;
                if(accumulated_data) {
                    free(accumulated_data);
                    accumulated_data = NULL;
                }
                is_streaming = 0;
            }


            // Process a full payload (non-streaming)
            rv = instance->callbacks.external_recv_data_callback(value_str);
            if (rv != 0) {
                printf("ipc_receive_data_callback: ERROR: Callback for MESSAGE_TYPE_PDATA failed (rv=%d)\n", rv);
                return rv;
            }
            break;
        }
        case MESSAGE_TYPE_SDATA: {
            // Accumulate streamed data
            if (!is_streaming) {
                printf("ipc_receive_data_callback: INFO: Starting stream.\n");
                accumulated_len = 0;
                if(accumulated_data) {
                    free(accumulated_data);
                    accumulated_data = NULL;
                }
                is_streaming = 1;
            }

            accumulated_len+=(MAX_CHUNK_LEN);
            counter = accumulated_len - (MAX_CHUNK_LEN);
            accumulated_data = (char*)realloc(accumulated_data, accumulated_len*sizeof(char));
            if (accumulated_data == NULL) {
                printf("serialize_and_send_pdata_format204: ERROR: Memory allocation for buffer failed\n");
                rv = ERROR_MEMORY_ALLOCATION;
                return rv;
            }
            ptr = accumulated_data+counter;
            printf("ipc_receive_data_callback: INFO: Accumulated Message Len: %u | Current Message Len: %u\n",accumulated_len, buffer_len-HEADER_LEN);
            memset( ptr, 0, MAX_CHUNK_LEN );
            memcpy( ptr, value_str, MAX_CHUNK_LEN );
            break;
        }
        case MESSAGE_TYPE_EDATA: {
            // End of stream, process accumulated data
            int data_len = buffer_len-HEADER_LEN;
            if (is_streaming) {
                accumulated_len+=(data_len+1);
                counter = accumulated_len - (data_len+1);
                accumulated_data = (char*)realloc(accumulated_data, (accumulated_len*sizeof(char) + 1));
                if (accumulated_data == NULL) {
                    printf("ipc_receive_data_callback: ERROR: Memory allocation for buffer failed\n");
                    rv = ERROR_MEMORY_ALLOCATION;
                    return rv;
                }

                ptr = accumulated_data+counter;
                //here, the accumulated_len will show as total_len+1 as added above for null
                printf("ipc_receive_data_callback: INFO: Accumulated Message Len: %u | Current Message Len: %u\n",accumulated_len-1, buffer_len-HEADER_LEN);
                memset( ptr, 0, (data_len+1) );
                memcpy( ptr, value_str, (data_len+1) );
                accumulated_data[accumulated_len] = '\0'; // handle last null char
                printf("ipc_receive_data_callback: INFO: Total received message Len:%u\nEnd of stream reached. Processing accumulated data.\n", (unsigned int)strlen(accumulated_data));
                printf("ipc_receive_data_callback: INFO: Accumulated data: %s\n", accumulated_data);
                rv = instance->callbacks.external_recv_data_callback(accumulated_data);
                // free the buffer once returned from callback
                if(accumulated_data) {
                    free(accumulated_data);
                    accumulated_data = NULL;
                }
                if (rv != 0) {
                    printf("ipc_receive_data_callback: ERROR: Callback for MESSAGE_TYPE_EDATA failed (rv=%d)\n", rv);
                    return rv;
                }
                is_streaming = 0;
            } else {
                printf("ipc_receive_data_callback: ERROR: End of stream received without a stream started\n");
                return END_OF_STREAM;
            }
            break;
        }
        default: {
            printf("ipc_receive_data_callback: ERROR: Unsupported message_type=%c with id=0x%08x\n", message_type, seq_id_int);
            rv = ERROR_UNSUPPORTED_MSG_TYPE;
            // free accumulated data just in case
            if (is_streaming) {
                accumulated_len = 0;
                if(accumulated_data) {
                    free(accumulated_data);
                    accumulated_data = NULL;
                }
                is_streaming = 0;
            }
            break;
        }
    }
    return rv;
}
