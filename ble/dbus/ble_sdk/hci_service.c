/* Open HCI device.
 * Returns device descriptor (dd). */
#include "hci_service.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <sys/uio.h>
#include <fcntl.h>
#include <unistd.h>
#include <string.h>
#include <ctype.h>
#include <sys/signalfd.h>
#include <pthread.h>
#include <sys/types.h>

static void hex_dump(char *pref, int width, unsigned char *buf, int len)
{
	register int i,n;

	for (i = 0, n = 1; i < len; i++, n++) {
		if (n == 1)
			printf("%s", pref);
		printf("%2.2X ", buf[i]);
		if (n == width) {
			printf("\n");
			n = 0;
		}
	}
	if (i && n!=1)
		printf("\n");
}

// int hci_open_dev(int dev_id)
// {
//     struct sockaddr_hci a;
//     int fd, err;

//     /* Check for valid device id */
//     if (dev_id < 0) {
//         errno = ENODEV;
//         return -1;
//     }

//     /* Create HCI socket */
//     fd = socket(AF_BLUETOOTH, SOCK_RAW | SOCK_CLOEXEC, BTPROTO_HCI);
//     if (fd < 0)
//         return fd;

//     /* Bind socket to the HCI device */
//     memset(&a, 0, sizeof(a));
//     a.hci_family = AF_BLUETOOTH;
//     a.hci_dev = dev_id;
//     a.hci_channel = HCI_CHANNEL_RAW;
//     if (bind(fd, (struct sockaddr *) &a, sizeof(a)) < 0)
//         goto failed;

//     return fd;

// failed:
//     err = errno;
//     close(fd);
//     errno = err;

//     return -1;
// }

// int hci_close_dev(int fd)
// {
//     return close(fd);
// }


/* HCI functions that require open device
 * fd - Device descriptor returned by hci_open_dev. */

// int hci_send_cmd(int fd, uint16_t ogf, uint16_t ocf, uint8_t plen, void *param)
// {
//     uint8_t type = HCI_COMMAND_PKT;
//     hci_command_hdr hc;
//     int ret = 0;
//     struct iovec iv[3];
//     int ivn;
//     printf("< HCI Command: ogf 0x%02x, ocf 0x%04x, plen %d\n", ogf, ocf, plen);
//     hex_dump("  ", 20, param, plen);
//     hc.opcode = htobs(cmd_opcode_pack(ogf, ocf));
//     hc.plen= plen;

//     iv[0].iov_base = &type;
//     iv[0].iov_len  = 1;
//     iv[1].iov_base = &hc;
//     iv[1].iov_len  = HCI_COMMAND_HDR_SIZE;
//     ivn = 2;

//     if (plen) {
//         iv[2].iov_base = param;
//         iv[2].iov_len  = plen;
//         ivn = 3;
//     }

//     while ((ret = writev(fd, iv, ivn)) < 0) {
//         if (errno == EAGAIN || errno == EINTR)
//             continue;
//         printf("%s writev failed errno:%d\n", __func__, -errno);
//         return -errno;
//     }

//     return 0;
// }

int hci_set_filter(int fd){

    struct hci_filter flt;
    int ret = 0;

    hci_filter_clear(&flt);
    hci_filter_set_ptype(HCI_EVENT_PKT, &flt);
    hci_filter_all_events(&flt);

    ret = setsockopt(fd, SOL_HCI, HCI_FILTER, &flt, sizeof(flt));

    if (ret < 0) {
        printf("HCI filter setup failed errno:%d", -errno);
        return -errno;
    }

    return 0;
}

int hci_read_event(int fd, void* buf, int size){

    int len = read(fd, buf, size);
    if (len < 0) {
        printf("Read failed");
        return -1;
    }

    unsigned char *ptr = buf;
    hci_event_hdr *hdr;
    hdr = (void *)(buf + 1);
    ptr = buf + (1 + HCI_EVENT_HDR_SIZE);
    len -= (1 + HCI_EVENT_HDR_SIZE);

    printf("> HCI Event: 0x%02x plen %d\n", hdr->evt, hdr->plen);
    hex_dump("  ", 20, ptr, len);

    return 0;
}

/* enable/disable BLE advertisiment */
int hci_control_advertisiment(int enable, int dev_index){

    int ret = 0;
    unsigned char buf[HCI_MAX_EVENT_SIZE] = {0};
    int hci_fd = 0;

    if(dev_index < 0){
        printf("%s: Invaild argument\n", __func__);
        return -EINVAL;
    }

    hci_fd = hci_open_dev(dev_index);
    if(hci_fd < 0){
        printf("%s: line:%d hci_open_dev failed ret:%d\n", __func__, __LINE__, hci_fd);
        return -ENODEV;
    }

    ret = hci_set_filter(hci_fd);
    if(ret < 0){
        printf("%s: hci_set_filter failed ret:%d\n", __func__, ret);
        return ret;
    }

    ret = hci_send_cmd(hci_fd, OGF_LE_CTL, OCF_LE_SET_ADVERTISE_ENABLE, LE_SET_ADVERTISE_ENABLE_CP_SIZE, &enable);
    if(ret < 0){
        printf("%s: hci_send_cmd failed ret:%d\n", __func__, ret);
        return ret;
    }

    ret = hci_read_event(hci_fd, buf, sizeof(buf));
    if(ret < 0){
        printf("%s: line:%d hci_read_event failed\n", __func__, __LINE__);
        return -EPERM;
    }

    ret = hci_close_dev(hci_fd);
    return 0;
}

/* set BLE advertising param */
int hci_set_advertising_param(unsigned char* param, int dev_index){

    int ret = 0;
    unsigned char buf[HCI_MAX_EVENT_SIZE] = {0};
    int hci_fd = 0;

    if(!param || dev_index < 0){
        printf("%s: Invaild argument\n", __func__);
        return -EINVAL;
    }

    hci_fd = hci_open_dev(dev_index);
    if(hci_fd < 0){
        printf("%s: line:%d hci_open_dev failed ret:%d\n", __func__, __LINE__, hci_fd);
        return -ENODEV;
    }

    ret = hci_set_filter(hci_fd);
    if(ret < 0){
        printf("%s: hci_set_filter failed ret:%d\n", __func__, ret);
        return ret;
    }

    ret = hci_send_cmd(hci_fd, OGF_LE_CTL, OCF_LE_SET_ADVERTISING_PARAMETERS, LE_SET_ADVERTISING_PARAMETERS_CP_SIZE, param);
    if(ret < 0){
        printf("%s: hci_send_cmd failed ret:%d\n", __func__, ret);
        return ret;
    }

    ret = hci_read_event(hci_fd, buf, sizeof(buf));
    if(ret < 0){
        printf("%s: line:%d hci_read_event failed\n", __func__, __LINE__);
        return -EPERM;
    }

    ret = hci_close_dev(hci_fd);
    return 0;

}


/* set BLE advertisiment data*/
int hci_set_advertisiment_data(unsigned char* data, unsigned int size, int dev_index){

    int ret = 0;
    unsigned char buf[HCI_MAX_EVENT_SIZE] = {0};
    unsigned char* send_buf = NULL;
    int hci_fd = 0;

    if(!data || !size || dev_index < 0){
        printf("%s: Invaild argument\n", __func__);
        return -EINVAL;
    }

    hci_fd = hci_open_dev(dev_index);
    if(hci_fd < 0){
        printf("%s: line:%d hci_open_dev failed ret:%d\n", __func__, __LINE__, hci_fd);
        return -ENODEV;
    }

    ret = hci_set_filter(hci_fd);
    if(ret < 0){
        printf("%s: hci_set_filter failed ret:%d\n", __func__, ret);
        return ret;
    }

    send_buf = malloc(size + 1);
    if(
!send_buf){
        return -ENOMEM;
    }
    memset(send_buf, 0, size + 1);
    send_buf[0] = size;
    memcpy(&(send_buf[1]), data, size);

    ret = hci_send_cmd(hci_fd, OGF_LE_CTL, OCF_LE_SET_ADVERTISING_DATA, size + 1, send_buf);
    if(ret < 0){
        printf("%s: hci_send_cmd failed ret:%d\n", __func__, ret);
        free(send_buf);
        return ret;
    }

    ret = hci_read_event(hci_fd, buf, sizeof(buf));
    if(ret < 0){
        printf("%s: line:%d hci_read_event failed\n", __func__, __LINE__);
        free(send_buf);
        return -EPERM;
    }

    ret = hci_close_dev(hci_fd);

    free(send_buf);
    return 0;

}

/* set BLE scan response data*/
int hci_set_scanres_data(unsigned char* data, unsigned int size, int dev_index){

    int ret = 0;
    unsigned char buf[HCI_MAX_EVENT_SIZE] = {0};
    unsigned char* send_buf = NULL;
    int hci_fd = 0;

    if(!data || !size || dev_index < 0){
        printf("%s: Invaild argument\n", __func__);
        return -EINVAL;
    }

    hci_fd = hci_open_dev(dev_index);
    if(hci_fd < 0){
        printf("%s: line:%d hci_open_dev failed ret:%d\n", __func__, __LINE__, hci_fd);
        return -ENODEV;
    }

    ret = hci_set_filter(hci_fd);
    if(ret < 0){
        printf("%s: hci_set_filter failed ret:%d\n", __func__, ret);
        return ret;
    }

    send_buf = malloc(size + 1);
    if(
!send_buf){
        return -ENOMEM;
    }
    memset(send_buf, 0, size + 1);
    send_buf[0] = size;
    memcpy(&(send_buf[1]), data, size);

    ret = hci_send_cmd(hci_fd, OGF_LE_CTL, OCF_LE_SET_SCAN_RESPONSE_DATA, size + 1, send_buf);
    if(ret < 0){
        printf("%s: hci_send_cmd failed ret:%d\n", __func__, ret);
        free(send_buf);
        return ret;
    }

    ret = hci_read_event(hci_fd, buf, sizeof(buf));
    if(ret < 0){
        printf("%s: line:%d hci_read_event failed\n", __func__, __LINE__);
        free(send_buf);
        return -EPERM;
    }

    ret = hci_close_dev(hci_fd);

    free(send_buf);
    return 0;
}