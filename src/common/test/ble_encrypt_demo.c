/*
 * BLE Encrypt Demo — standalone BLE peripheral with pairing diagnostics
 *
 * Build: cd test/build && cmake .. && make -j$(nproc) ble_encrypt_demo
 * Deploy: sshpass -p 1 scp ble_encrypt_demo root@10.10.21.80:/root/
 * Run:    ./ble_encrypt_demo 2>/dev/null
 * Filter: ./ble_encrypt_demo 2>&1 | grep -E "\[BLE_DEMO\]|user confirm"
 */

#include <unistd.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <pthread.h>
#include <sys/time.h>
#include <signal.h>
#include <stdbool.h>
#include <glib.h>

#include <RkBtBase.h>
#include <RkBle.h>
#include "utility.h"

/* ====================================================================
 * Log Tags (grep-able)
 * ==================================================================== */
#define TAG         "[BLE_DEMO]"
#define TAG_STATE   "[BLE_DEMO:STATE]"
#define TAG_GATT    "[BLE_DEMO:GATT]"
#define TAG_TIMER   "[BLE_DEMO:TIMER]"
#define TAG_AUTH    "[BLE_DEMO:AUTH]"
#define TAG_PAIR    "[BLE_DEMO:PAIR]"
#define TAG_FAIL    "[BLE_DEMO:FAIL]"

/* ====================================================================
 * GATT UUIDs
 * ==================================================================== */
#define DEMO_SERVICE_UUID     ((char *)"0000ABCD-0000-1000-8000-00805F9B34FB")
#define DEMO_CHAR_WRITE_UUID  ((char *)"0000ABCE-0000-1000-8000-00805F9B34FB")
#define DEMO_CHAR_NOTIFY_UUID ((char *)"0000ABCF-0000-1000-8000-00805F9B34FB")

/* ====================================================================
 * Globals
 * ==================================================================== */
static RkBtContent   g_bt;
static volatile bool g_connected = false;
static volatile bool g_encrypted = false;
static volatile int  g_counter   = 0;
static guint         g_timer_id  = 0;

/* ====================================================================
 * Auth Callback
 * ==================================================================== */
extern void rkbt_send_confirm(uint8_t *confirm, uint32_t *code);

static void demo_auth_func(uint8_t *confirm, uint32_t *code)
{
    int val = *confirm;
    printf(TAG_AUTH " ╔══════════════════════╗\n");
    printf(TAG_AUTH " ║ PAIRING AUTH REQUEST ║\n");
    printf(TAG_AUTH " ╠══════════════════════╣\n");

    if (val == RKBT_AUTH_CONFIRM) {
        if (code && *code != 0)
            printf(TAG_AUTH " ║ mode: Numeric Compare ║\n"
                   TAG_AUTH " ║ code: %06u          ║\n", *code);
        else
            printf(TAG_AUTH " ║ mode: JustWorks       ║\n");
        printf(TAG_AUTH " ╚══════════════════════╝\n");

        uint8_t v = RKBT_AUTH_CONFIRM;
        rkbt_send_confirm(&v, NULL);
        if (!g_connected) { g_connected = true;
            printf(TAG_AUTH " → marked connected via auth\n"); }
        printf(TAG_AUTH " → confirm sent\n");
    } else if (val == RKBT_AUTH_CANCEL) {
        printf(TAG_AUTH " ║ type: CANCEL          ║\n"
               TAG_AUTH " ║ user rejected on phone ║\n"
               TAG_AUTH " ╚══════════════════════╝\n"
               TAG_AUTH " ❌ pairing CANCELLED by user\n");
    } else {
        printf(TAG_AUTH " ║ type: UNKNOWN(%d)     ║\n"
               TAG_AUTH " ╚══════════════════════╝\n", val);
    }
}

/* ====================================================================
 * GATT Data Callback
 * ==================================================================== */
static void demo_gatt_cb(const char *uuid, char *data, int *len,
                          RK_BLE_GATT_STATE state)
{
    switch (state) {
    case RK_BLE_GATT_SERVER_WRITE_BY_REMOTE:
        printf(TAG_GATT " ← APP WRITE [%s] len=%d: %.*s\n",
               uuid, *len, *len, data);
        {
            char reply[128];
            int n = snprintf(reply, sizeof(reply), "echo: %.*s", *len, data);
            rk_ble_send_notify(DEMO_CHAR_NOTIFY_UUID, reply, n);
            printf(TAG_GATT " → REPLY: %s\n", reply);
        }
        break;
    case RK_BLE_GATT_SERVER_READ_BY_REMOTE:
        printf(TAG_GATT " ← APP READ [%s]\n", uuid);
        { const char *r = "hello"; int n = strlen(r);
          if (n > *len) n = *len; memcpy(data, r, n); *len = n; }
        break;
    case RK_BLE_GATT_SERVER_ENABLE_NOTIFY_BY_REMOTE:
        printf(TAG_GATT " ← APP SUBSCRIBE [%s]\n", uuid); break;
    case RK_BLE_GATT_SERVER_DISABLE_NOTIFY_BY_REMOTE:
        printf(TAG_GATT " ← APP UNSUBSCRIBE [%s]\n", uuid); break;
    default: break;
    }
}

/* ====================================================================
 * State Callback
 * ==================================================================== */
static void demo_state_cb(RkBtRemoteDev *rdev, RK_BT_STATE state)
{
    switch (state) {
    case RK_BT_STATE_INIT_ON:
        printf(TAG_STATE " init complete\n"); break;
    case RK_BT_STATE_ADAPTER_POWER_ON:
        printf(TAG_STATE " power ON\n");
        printf(TAG " starting BLE adv...\n");
        rk_ble_adv_start();
        break;
    case RK_BT_STATE_ADAPTER_BLE_ADV_START:
        printf(TAG " 📡 BLE advertising STARTED (rkble_demo)\n"); break;
    case RK_BT_STATE_ADAPTER_BLE_ADV_STOP:
        printf(TAG " 📡 BLE advertising STOPPED\n"); break;
    case RK_BT_STATE_ADAPTER_PAIRABLED:
        printf(TAG_PAIR " pairable mode ON\n"); break;

    case RK_BT_STATE_BLE_CONNECTED:
        if (!rdev) break;
        g_connected = true;
        printf(TAG_STATE " ╔══════════════════════════════╗\n");
        printf(TAG_STATE " ║ 🔵 BLE CONNECTED             ║\n");
        printf(TAG_STATE " ║ addr: %-23s║\n", rdev->remote_address);
        printf(TAG_STATE " ║ name: %-23s║\n", rdev->remote_alias);
        printf(TAG_STATE " ║ bonded(BR/LE): %d/%d            ║\n",
               rdev->br_bonded, rdev->ble_bonded);
        printf(TAG_PAIR " ╠══════════════════════════════╣\n");
        if (rdev->br_bonded || rdev->ble_bonded) {
            g_encrypted = true;
            printf(TAG_PAIR " ║ 🔒 ENCRYPTED (existing bond) ║\n");
        } else {
            g_encrypted = false;
            printf(TAG_PAIR " ║ ⚠ NOT ENCRYPTED — pair needed║\n");
        }
        printf(TAG_STATE " ╚══════════════════════════════╝\n");
        break;

    case RK_BT_STATE_BLE_DISCONN:
        g_connected = false; g_encrypted = false;
        if (rdev) {
            const char *rsn = rdev->discon_reason < 5
                ? DIS_REASON_ID[rdev->discon_reason] : "?";
            printf(TAG_STATE " BLE DISCONNECTED [%s] reason=%s(0x%02x)\n",
                   rdev->remote_address, rsn, rdev->discon_reason);
            if (rdev->discon_reason == 0x04)
                printf(TAG_FAIL " ⚠ AUTH_FAILURE → bond key rejected by controller!\n");
        }
        break;

    case RK_BT_STATE_BLE_PAIRED:
        if (rdev) printf(TAG_PAIR " 🔑 BLE PAIRED [%s]:%s\n",
                          rdev->remote_address, rdev->remote_alias);
        break;
    case RK_BT_STATE_PAIRED:
        if (rdev) printf(TAG_PAIR " 🔑 BR/EDR PAIRED [%s]:%s\n",
                          rdev->remote_address, rdev->remote_alias);
        break;
    case RK_BT_STATE_BLE_BONDED:
        if (rdev) { g_encrypted = true;
            printf(TAG_PAIR " 🔒 BLE BONDED [%s] keys stored in NVRAM\n",
                   rdev->remote_address); }
        break;
    case RK_BT_STATE_BONDED:
        if (rdev) { g_encrypted = true;
            printf(TAG_PAIR " 🔒 BR/EDR BONDED [%s]\n", rdev->remote_address); }
        break;

    case RK_BT_STATE_PAIR_FAILED:
        printf(TAG_FAIL " ❌ BR/EDR PAIRING FAILED\n"); break;
    case RK_BT_STATE_BLE_PAIR_FAILED:
        printf(TAG_FAIL " ❌ BLE PAIRING FAILED "
               "(old NVRAM key? IO cap mismatch? CTKD conflict?)\n"); break;

    case RK_BT_STATE_CONNECT_FAILED:
    case RK_BT_STATE_CONNECT_BLE_FAILED:
        printf(TAG_FAIL " ❌ CONNECT FAILED state=%d\n", state); break;
    case RK_BT_STATE_DEL_DEV_OK:
        if (rdev) printf(TAG_PAIR " ✅ unpaired: %s\n", rdev->remote_address);
        break;

    case RK_BT_STATE_SCAN_NEW_REMOTE_DEV:
        if (rdev && rdev->paired)
            printf(TAG_STATE " scan: known device [%s] bonded=%d/%d\n",
                   rdev->remote_address, rdev->br_bonded, rdev->ble_bonded);
        break;

    default:
        if (rdev) {
            printf(TAG_STATE " state=%d addr=%s bonded(br=%d le=%d) "
                   "paired(br=%d le=%d) connected(br=%d le=%d)\n",
                   state, rdev->remote_address,
                   rdev->br_bonded, rdev->ble_bonded,
                   rdev->br_paired, rdev->ble_paired,
                   rdev->br_connected, rdev->ble_connected);
            if (rdev->ble_connected && !g_connected) {
                g_connected = true;
                printf(TAG_STATE " → detected connection from state=%d\n", state);
            }
            if ((rdev->br_bonded || rdev->ble_bonded) && !g_encrypted) {
                g_encrypted = true;
                printf(TAG_PAIR " → detected encryption from state=%d\n", state);
            }
        } else {
            printf(TAG_STATE " state=%d (rdev=NULL)\n", state);
        }
        break;
    }
}

/* ====================================================================
 * Timer: periodic notify every 10s
 * ==================================================================== */
static gboolean demo_timer(gpointer unused)
{
    if (!g_connected) {
        printf(TAG_TIMER " skip (no client)\n");
        return G_SOURCE_CONTINUE;
    }
    g_counter++;
    char buf[128];
    int n = snprintf(buf, sizeof(buf),
        "{\"type\":\"periodic\",\"idx\":%d,\"enc\":%s,\"ts\":%ld}",
        g_counter, g_encrypted ? "true" : "false", time(NULL));
    rk_ble_send_notify(DEMO_CHAR_NOTIFY_UUID, buf, n);
    printf(TAG_TIMER " ⏰ notify #%d (enc=%s)\n", g_counter,
           g_encrypted ? "yes" : "no");
    return G_SOURCE_CONTINUE;
}

/* ====================================================================
 * Vendor Callback
 * ==================================================================== */
static bool demo_vendor_cb(bool enable)
{
    printf(TAG " vendor_cb(%s)\n", enable ? "enable" : "disable");
    if (!enable) {
        exec_command_system("killall bluetoothd 2>/dev/null; "
                            "/etc/init.d/S40bluetooth stop 2>/dev/null");
        return true;
    }

    /* 1. Kill stale daemons */
    exec_command_system("killall bluetoothd obexd 2>/dev/null");

    /* The OS has already initialized the Bluetooth hardware. 
       We only need to clear BlueZ cache and restart bluetoothd, 
       just like bt_test_app does. 
       Bond clearance from the controller NVRAM is handled by 
       rk_bt_unpair_by_addr during the POWER_ON event. */
    /* 4. Reset adapter state to avoid "Rejected (0x0b)" when setting privacy */
    exec_command_system("hciconfig hci0 down 2>/dev/null");

    /* 5. Generate config and start bluetoothd */
    FILE *fp = fopen("/data/demo_main.conf", "wt+");
    if (fp) {
        fputs("[General]\n"
              "DiscoverableTimeout = 0\n"
              "BleName = rkble_demo\n"
              "Class = 0x240414\n"
              "SSP = on\n"
              "ControllerMode = dual\n"
              "JustWorksRepairing = always\n"
              "SecureConnections = on\n"
              "Privacy = on\n\n"
              "[GATT]\n"
              "Cache = no\n", fp);
        fclose(fp);
    }
    char cmd[512];
    snprintf(cmd, sizeof(cmd),
        "/usr/libexec/bluetooth/bluetoothd -C -n -E "
        "-P profile,battery,hostname,gap,wiimote,network "
        "-f /data/demo_main.conf &");
    exec_command_system(cmd);

    int cnt = 50;
    while (cnt-- > 0 && !get_ps_pid("bluetoothd")) usleep(200000);
    printf(TAG " bluetoothd ready: %s\n", get_ps_pid("bluetoothd")?"yes":"NO");
    return true;
}

/* ====================================================================
 * Init
 * ==================================================================== */
static int demo_init(void)
{
    printf(TAG " starting...\n");

    memset(&g_bt, 0, sizeof(g_bt));
    snprintf(g_bt.bt_name, sizeof(g_bt.bt_name)-1, "rkbt_demo");
    snprintf(g_bt.ble_content.ble_name,
             sizeof(g_bt.ble_content.ble_name)-1, "rkble_demo");
    g_bt.io_capability = IO_CAPABILITY_DISPLAYYESNO;
    g_bt.profile |= PROFILE_BLE;

    /* GATT service */
    static char *w_props[] = {"write","write-without-response","encrypt-write",NULL};
    static char *n_props[] = {"read","notify","encrypt-read",NULL};
    RkBleGattService *g = &g_bt.ble_content.gatt_instance[0];
    g->server_uuid.uuid       = DEMO_SERVICE_UUID;
    g->chr_uuid[0].uuid       = DEMO_CHAR_WRITE_UUID;
    g->chr_uuid[0].chr_props  = w_props;
    g->chr_uuid[1].uuid       = DEMO_CHAR_NOTIFY_UUID;
    g->chr_uuid[1].chr_props  = n_props;
    g->chr_cnt = 2;
    g_bt.ble_content.srv_cnt  = 1;
    g_bt.ble_content.cb_ble_recv_fun = demo_gatt_cb;
    g_bt.cb_auth_func = demo_auth_func;

    rk_bt_register_state_callback(demo_state_cb);
    rk_bt_register_vendor_callback(demo_vendor_cb);
    rk_debug_init(false);

    if (rk_bt_init(&g_bt) || !g_bt.init) {
        printf(TAG " ❌ init FAILED\n"); return -1;
    }
    printf(TAG " init OK\n");

    g_timer_id = g_timeout_add_seconds(10, demo_timer, NULL);
    printf(TAG " ready (timer=10s, waiting for POWER_ON to start adv)\n");
    return 0;
}

static void demo_deinit(void)
{
    if (g_timer_id) { g_source_remove(g_timer_id); g_timer_id = 0; }
    rk_bt_deinit();
}

/* ====================================================================
 * main
 * ==================================================================== */
static GMainLoop *main_loop = NULL;
static void sig_handler(int s) { 
    if (main_loop) {
        g_main_loop_quit(main_loop);
    }
}

int main(int argc, char *argv[])
{
    setbuf(stdout, NULL);
    signal(SIGTERM, sig_handler);
    signal(SIGINT, sig_handler);

    printf(TAG " ╔════════════════════════╗\n"
           TAG " ║ BLE Encrypt Demo v2.0 ║\n"
           TAG " ║ rkble_demo / ABCD     ║\n"
           TAG " ╚════════════════════════╝\n\n");

    main_loop = g_main_loop_new(NULL, FALSE);

    if (demo_init() < 0) return 1;
    
    g_main_loop_run(main_loop);
    
    demo_deinit();
    if (main_loop) {
        g_main_loop_unref(main_loop);
    }
    return 0;
}
