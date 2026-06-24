/*
 * ble_ni_demo.c — Notify vs Indicate 共存测试
 *
 * 测试目标：
 *   验证 BlueZ 是否允许同一 Characteristic 同时声明 notify + indicate，
 *   以及 rk_ble_send_notify() 在不同 CCCD 值下的实际行为。
 *
 * GATT 布局：
 *   Service  : 0000BEEF-0000-1000-8000-00805F9B34FB
 *   ├─ BE01  : [R, notify]          — 仅 Notify
 *   ├─ BE02  : [R, indicate]        — 仅 Indicate
 *   ├─ BE03  : [R, notify, indicate]— Notify + Indicate 共存
 *   └─ BE04  : [W, WWR]             — 写入触发手动推送
 *
 * nRF Connect 操作步骤：
 *   1. 连接设备 "rkni_demo"
 *   2. 在 BE01 上点 ▶ (Enable Notify)  → 应收到每 5s 一条 Notification
 *   3. 在 BE02 上点 ▶ (Enable Indicate)→ 应收到每 5s 一条 Indication
 *   4. 在 BE03 上点 ▶ (Enable Notify)  → 应收到 Notification（CCCD=0x0100）
 *   5. 在 BE03 上再点旁边 Indicate 按钮→ CCCD 变为 0x0200，切换为 Indication
 *   6. 向 BE04 写入 "T" → 立即触发三条特征值各推一条
 *   7. 向 BE04 写入 "0" → 停止定时推送
 *   8. 向 BE04 写入 "1" → 恢复定时推送
 *
 * Build:
 *   ./mm -p rk3576
 * Deploy:
 *   adb push ble_ni_demo /root/
 * Run:
 *   ./ble_ni_demo
 * Filter:
 *   ./ble_ni_demo 2>/dev/null
 */

#include <unistd.h>
#include <stdio.h>
#include <string.h>
#include <signal.h>
#include <stdbool.h>
#include <pthread.h>

#include <RkBtBase.h>
#include <RkBle.h>
#include "utility.h"

/* ====================================================================
 * Log Tags
 * ==================================================================== */
#define TAG      "[NI_DEMO]"
#define TAG_GATT "[NI_DEMO:GATT]"
#define TAG_PAIR "[NI_DEMO:PAIR]"
#define TAG_TMR  "[NI_DEMO:TIMER]"

/* ====================================================================
 * UUIDs
 *   Service : BEEF
 *   BE01    : notify only
 *   BE02    : indicate only
 *   BE03    : notify + indicate (the key test char)
 *   BE04    : write (trigger / control)
 * ==================================================================== */
#define SVC_UUID  ((char *)"0000BEEF-0000-1000-8000-00805F9B34FB")
#define C_NOTIFY  ((char *)"0000BE01-0000-1000-8000-00805F9B34FB")
#define C_INDICAT ((char *)"0000BE02-0000-1000-8000-00805F9B34FB")
#define C_BOTH    ((char *)"0000BE03-0000-1000-8000-00805F9B34FB")
#define C_WRITE   ((char *)"0000BE04-0000-1000-8000-00805F9B34FB")

/* ====================================================================
 * Globals
 * ==================================================================== */
static RkBtContent   g_bt;
static volatile bool g_connected = false;
static volatile int  g_seq       = 0;
static volatile bool g_timer_run = true;
static volatile bool g_run       = true;

static pthread_t     g_timer_tid;
static volatile bool g_timer_started = false;

extern void rkbt_send_confirm(uint8_t *confirm, uint32_t *code);

/* ====================================================================
 * Send helpers — print what we're sending and to which char
 * ==================================================================== */
static void send_all(const char *reason)
{
    char buf[128];
    int  n;

    /* BE01: notify only */
    n = snprintf(buf, sizeof(buf),
                 "{\"char\":\"BE01(N)\",\"seq\":%d,\"trigger\":\"%s\"}",
                 g_seq, reason);
    rk_ble_send_notify(C_NOTIFY, buf, n);
    printf(TAG_TMR " → BE01 [notify-only]   seq=%d trigger=%s\n", g_seq, reason);

    /* BE02: indicate only */
    n = snprintf(buf, sizeof(buf),
                 "{\"char\":\"BE02(I)\",\"seq\":%d,\"trigger\":\"%s\"}",
                 g_seq, reason);
    rk_ble_send_notify(C_INDICAT, buf, n);
    printf(TAG_TMR " → BE02 [indicate-only] seq=%d trigger=%s\n", g_seq, reason);

    /* BE03: both — client decides via CCCD which channel to receive on */
    n = snprintf(buf, sizeof(buf),
                 "{\"char\":\"BE03(N+I)\",\"seq\":%d,\"trigger\":\"%s\"}",
                 g_seq, reason);
    rk_ble_send_notify(C_BOTH, buf, n);
    printf(TAG_TMR " → BE03 [notify+indicate] seq=%d trigger=%s\n", g_seq, reason);

    g_seq++;
}

/* ====================================================================
 * Timer thread (every 5s, POSIX替代 glib)
 * ==================================================================== */
static void *timer_thread(void *arg)
{
    (void)arg;
    while (g_run) {
        sleep(5);
        if (!g_run) break;
        if (!g_connected) {
            printf(TAG_TMR " skip (no client)\n");
            continue;
        }
        if (!g_timer_run) {
            printf(TAG_TMR " paused (write '1' to BE04 to resume)\n");
            continue;
        }
        printf(TAG_TMR " ─────────────── tick #%d ───────────────\n", g_seq);
        send_all("timer");
    }
    return NULL;
}

/* ====================================================================
 * GATT callback
 * ==================================================================== */
static void demo_gatt_cb(const char *uuid, char *data, int *len,
                          RK_BLE_GATT_STATE state)
{
    switch (state) {

    case RK_BLE_GATT_SERVER_WRITE_BY_REMOTE:
        printf(TAG_GATT " ← WRITE [%s] len=%d data=%.*s\n",
               uuid, *len, *len, data);

        /* 向 BE04 写入控制命令 */
        if (strncmp(uuid, "0000be04", 8) == 0 ||
            strncmp(uuid, "0000BE04", 8) == 0) {

            char cmd = (*len > 0) ? data[0] : '?';
            if (cmd == 'T' || cmd == 't') {
                printf(TAG_GATT " ▶ manual TRIGGER — sending to all 3 chars NOW\n");
                send_all("manual");
            } else if (cmd == '0') {
                g_timer_run = false;
                printf(TAG_GATT " ⏸ timer PAUSED\n");
            } else if (cmd == '1') {
                g_timer_run = true;
                printf(TAG_GATT " ▶ timer RESUMED\n");
            } else {
                printf(TAG_GATT " ? unknown cmd '%c' (T=trigger, 0=pause, 1=resume)\n", cmd);
            }
        }
        break;

    case RK_BLE_GATT_SERVER_READ_BY_REMOTE:
        printf(TAG_GATT " ← READ  [%s]\n", uuid);
        {
            /* 返回当前序号，方便验证 */
            char r[32];
            int  n = snprintf(r, sizeof(r), "seq=%d", g_seq);
            if (n > *len) n = *len;
            memcpy(data, r, n);
            *len = n;
        }
        break;

    case RK_BLE_GATT_SERVER_ENABLE_NOTIFY_BY_REMOTE:
        /* nRF Connect 写 CCCD 订阅（notify 或 indicate）时触发 */
        printf(TAG_GATT " ← SUBSCRIBE [%s]\n", uuid);
        printf(TAG_GATT "   (check nRF log: CCCD=0x0100→notify / 0x0200→indicate / 0x0300→both)\n");
        /* 防御：若状态回调未触发 CONNECTED，通过 SUBSCRIBE 事件补救 */
        if (!g_connected) {
            g_connected = true;
            printf(TAG_GATT " ⚠ g_connected patched via SUBSCRIBE (state cb missed)\n");
        }
        break;

    case RK_BLE_GATT_SERVER_DISABLE_NOTIFY_BY_REMOTE:
        printf(TAG_GATT " ← UNSUBSCRIBE [%s]\n", uuid);
        break;

    default:
        break;
    }
}

/* ====================================================================
 * State callback
 * ==================================================================== */
static void demo_state_cb(RkBtRemoteDev *rdev, RK_BT_STATE state)
{
    switch (state) {

    case RK_BT_STATE_INIT_ON:
        printf(TAG " [STATE] init complete\n"); break;

    case RK_BT_STATE_ADAPTER_POWER_ON:
        printf(TAG " [STATE] power ON → start adv\n");
        rk_ble_adv_start();
        break;

    case RK_BT_STATE_ADAPTER_BLE_ADV_START:
        printf(TAG " 📡 advertising STARTED (rkni_demo)\n"); break;
    case RK_BT_STATE_ADAPTER_BLE_ADV_STOP:
        printf(TAG " 📡 advertising STOPPED\n"); break;

    case RK_BT_STATE_BLE_CONNECTED:
        g_connected = true;
        printf(TAG " [STATE] ╔═══════════════════════════════╗\n");
        printf(TAG " [STATE] ║ 🔵 CONNECTED                  ║\n");
        if (rdev) {
            printf(TAG " [STATE] ║ addr: %-24s║\n", rdev->remote_address);
            printf(TAG " [STATE] ║ name: %-24s║\n", rdev->remote_alias);
        }
        printf(TAG " [STATE] ╠═══════════════════════════════╣\n");
        printf(TAG " [STATE] ║ nRF Connect 操作提示:         ║\n");
        printf(TAG " [STATE] ║ BE01 ▶ → notify               ║\n");
        printf(TAG " [STATE] ║ BE02 ▶ → indicate             ║\n");
        printf(TAG " [STATE] ║ BE03 ▶ → notify OR indicate   ║\n");
        printf(TAG " [STATE] ║ BE04 写 T → 立即推送          ║\n");
        printf(TAG " [STATE] ║ BE04 写 0 → 暂停定时          ║\n");
        printf(TAG " [STATE] ║ BE04 写 1 → 恢复定时          ║\n");
        printf(TAG " [STATE] ╚═══════════════════════════════╝\n");
        break;

    case RK_BT_STATE_BLE_DISCONN:
        g_connected = false;
        if (rdev)
            printf(TAG " [STATE] DISCONNECTED [%s] reason=0x%02x\n",
                   rdev->remote_address, rdev->discon_reason);
        else
            printf(TAG " [STATE] DISCONNECTED\n");
        break;

    case RK_BT_STATE_BLE_BONDED:
        if (rdev)
            printf(TAG_PAIR " 🔒 BONDED [%s]\n", rdev->remote_address);
        break;

    case RK_BT_STATE_SCAN_NEW_REMOTE_DEV:
        if (rdev && rdev->paired)
            printf(TAG " [STATE] known device [%s] bonded=%d/%d\n",
                   rdev->remote_address, rdev->br_bonded, rdev->ble_bonded);
        break;

    default:
        break;
    }
}

/* ====================================================================
 * Auth callback
 * ==================================================================== */
static void demo_auth_cb(uint8_t *confirm, uint32_t *code)
{
    int val = *confirm;
    if (val == RKBT_AUTH_CONFIRM) {
        printf(TAG_PAIR " pairing request → auto-accept");
        if (code && *code)
            printf(" (Numeric=%06u)", *code);
        printf("\n");
        uint8_t v = RKBT_AUTH_CONFIRM;
        rkbt_send_confirm(&v, NULL);
    } else if (val == RKBT_AUTH_CANCEL) {
        printf(TAG_PAIR " pairing CANCELLED by peer\n");
    }
}

/* ====================================================================
 * Vendor callback (bluetoothd setup)
 * ==================================================================== */
static bool demo_vendor_cb(bool enable)
{
    printf(TAG " vendor_cb(%s)\n", enable ? "enable" : "disable");
    if (!enable) {
        exec_command_system("killall bluetoothd 2>/dev/null");
        return true;
    }

    exec_command_system("killall bluetoothd obexd 2>/dev/null");
    exec_command_system("hciconfig hci0 down 2>/dev/null");

    /* 清除旧 bonding 数据，避免重连时 BlueZ 状态混乱 */
    exec_command_system("rm -rf /var/lib/bluetooth/hci0/* 2>/dev/null");
    printf(TAG " bonding cache cleared\n");

    FILE *fp = fopen("/data/ni_demo.conf", "wt+");
    if (fp) {
        fputs("[General]\n"
              "DiscoverableTimeout = 0\n"
              "BleName = rkni_demo\n"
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
        "-f /data/ni_demo.conf &");
    exec_command_system(cmd);

    int cnt = 50;
    while (cnt-- > 0 && !get_ps_pid("bluetoothd")) usleep(200000);
    printf(TAG " bluetoothd ready: %s\n",
           get_ps_pid("bluetoothd") ? "yes" : "NO");
    return true;
}

/* ====================================================================
 * Init
 * ==================================================================== */
static int demo_init(void)
{
    printf(TAG " starting...\n");

    memset(&g_bt, 0, sizeof(g_bt));
    snprintf(g_bt.bt_name,            sizeof(g_bt.bt_name)-1,            "rkbt_demo");
    snprintf(g_bt.ble_content.ble_name, sizeof(g_bt.ble_content.ble_name)-1, "rkni_demo");
    g_bt.io_capability = IO_CAPABILITY_DISPLAYYESNO;
    g_bt.profile |= PROFILE_BLE;

    /* ----------------------------------------------------------------
     * GATT Characteristics
     * ---------------------------------------------------------------- */
    static char *props_notify[]   = {"read", "notify",           NULL};
    static char *props_indicate[] = {"read", "indicate",         NULL};
    static char *props_both[]     = {"read", "notify", "indicate", NULL};
    static char *props_write[]    = {"write", "write-without-response", NULL};

    RkBleGattService *g = &g_bt.ble_content.gatt_instance[0];
    g->server_uuid.uuid = SVC_UUID;

    /* BE01: notify only */
    g->chr_uuid[0].uuid       = C_NOTIFY;
    g->chr_uuid[0].chr_props  = props_notify;

    /* BE02: indicate only */
    g->chr_uuid[1].uuid       = C_INDICAT;
    g->chr_uuid[1].chr_props  = props_indicate;

    /* BE03: notify + indicate — THE key test characteristic */
    g->chr_uuid[2].uuid       = C_BOTH;
    g->chr_uuid[2].chr_props  = props_both;

    /* BE04: write (control) */
    g->chr_uuid[3].uuid       = C_WRITE;
    g->chr_uuid[3].chr_props  = props_write;

    g->chr_cnt = 4;
    g_bt.ble_content.srv_cnt          = 1;
    g_bt.ble_content.cb_ble_recv_fun  = demo_gatt_cb;
    g_bt.cb_auth_func                 = demo_auth_cb;

    rk_bt_register_state_callback(demo_state_cb);
    rk_bt_register_vendor_callback(demo_vendor_cb);
    rk_debug_init(false);

    if (rk_bt_init(&g_bt) || !g_bt.init) {
        printf(TAG " ❌ init FAILED\n");
        return -1;
    }
    printf(TAG " init OK\n");

    /* Print GATT layout summary */
    printf(TAG "\n");
    printf(TAG " ┌─────────────────────────────────────────────────────┐\n");
    printf(TAG " │ GATT Service: 0000BEEF-...                          │\n");
    printf(TAG " ├──────┬──────────────────────────────────────────────┤\n");
    printf(TAG " │ BE01 │ [R, notify]           — 仅 Notify            │\n");
    printf(TAG " │ BE02 │ [R, indicate]         — 仅 Indicate          │\n");
    printf(TAG " │ BE03 │ [R, notify, indicate] — 共存（测试目标）     │\n");
    printf(TAG " │ BE04 │ [W, WWR]              — 控制写入             │\n");
    printf(TAG " │      │   写 'T' → 立即推送   写 '0/1' → 暂停/恢复  │\n");
    printf(TAG " └──────┴──────────────────────────────────────────────┘\n");
    printf(TAG "\n");

    /* 启动定时推送线程（替代 glib g_timeout_add_seconds） */
    pthread_create(&g_timer_tid, NULL, timer_thread, NULL);
    g_timer_started = true;
    printf(TAG " ready (timer=5s), waiting for BLE client...\n");
    return 0;
}

static void demo_deinit(void)
{
    g_run = false;
    if (g_timer_started) {
        pthread_join(g_timer_tid, NULL);
        g_timer_started = false;
    }
    rk_bt_deinit();
}

/* ====================================================================
 * main
 * ==================================================================== */
static void sig_handler(int s) { (void)s; g_run = false; }

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    setbuf(stdout, NULL);
    signal(SIGTERM, sig_handler);
    signal(SIGINT,  sig_handler);

    printf(TAG " ╔══════════════════════════════════════╗\n");
    printf(TAG " ║  BLE Notify/Indicate Coexist Demo   ║\n");
    printf(TAG " ║  rkni_demo                          ║\n");
    printf(TAG " ╚══════════════════════════════════════╝\n\n");

    if (demo_init() < 0) return 1;
    while (g_run) sleep(1);
    demo_deinit();
    return 0;
}
