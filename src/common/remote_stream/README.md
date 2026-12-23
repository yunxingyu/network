# remote_stream

割草远程音视频推流节点。基于厂商中立的接口层 + 后端注册表实现实时音视频推流，
支持四套后端（agora / kvs / p2p / self_webrtc / zego），运行期按 `remote_stream.yaml` 切换。

**CBB 架构**：全部运行时逻辑封装在 `RsDaemon` facade（`include/rs_daemon.h`）中，`main()` 只是薄壳；
`rs_core` 静态库可被 network 宿主直接链接嵌入（注入视频源 / 控制下沉 / 日志下沉）。

## 功能

- **视频采集**：共享内存读取 HALF 队列（carrier 已 90° 旋转的 640×544 NV21，rk3576 RGA / mr527 G2D；未旋转的旧帧由 rs 兜底 RGA 旋转），Rockchip MPP 硬件 H.264 编码（RK3576）/ Cedar 硬件 H.264 编码（MR527，可切 x264 软编兜底）
- **下行音频**：App→设备单向语音播放（ALSA，PCM S16LE）
- **遥控界面**：`p2p` / `self_webrtc` 内嵌 HTTP server 托管 web 资源（`POST /webrtc/offer` 信令 + 静态页），手机浏览器即开即用
- **双摄融合**（rk3576 / mr527）：L1 重叠交叉淡入 + L2 差分门控融合（OpenCV ORB 自动标定 homography）
- **按需推流**：IoT 下发配置启停 / 命令行 `-e` 强制推流
- **无客户端超时自动停推**：`no_client_timeout_sec` 秒无观看者后自动写 `enable=false` 并停推，避免长连云网浪费在线费
- **厂商中立传输层**：`StreamTransport` 纯虚接口 + `TransportBackend` 注册表（静态初始化自注册），各后端共享同一流水线
- **后端热切换**：运行期改 `remote_transport_type` 自动 Stop+Fini+Init+Start（TokenProvider 同步重建）
- **凭证双模式**：Push（yaml 下发）与 Pull（`*_token_server_url` / `kvs_credential_url` 启动拉取，到期前时间驱动提前刷新，SDK 回调触发静默续期/重建）
- **配置热加载**：`remote_stream.yaml` 每秒轮询，运行时字段（enable / transport_type / token / audio_volume 等）即时生效
- **配置安全写入**：`WriteConfig()` 原子写（写 `.tmp` → 回读校验 → rename 覆盖），自动停推写盘时从磁盘重载后只改 `enable`，防止把 Pull 临时凭证持久化

## 传输后端

| 后端名                    | CMake 开关                            | 说明                                                                                                       | SDK                                                                            |
| ------------------------- | ------------------------------------- | ---------------------------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------ |
| `agora`                 | `ENABLE_TRANSPORT_AGORA` (默认 ON)  | 声网 RTSA Lite 推流，P2P 直连 / 云通道，RTM 遥控通道                                                       | `libagora-rtc-sdk.so`（transport/agora/lib，随模块）                         |
| `kvs`                   | `ENABLE_TRANSPORT_KVS` (默认 ON)    | AWS KVS WebRTC 推流，跨网 TURN 兜底                                                                        | 静态库（kvsWebrtcClient / libwebsockets / libsrtp2 / OpenSSL 1.1，按平台分库） |
| `p2p` / `self_webrtc` | `ENABLE_TRANSPORT_WEBRTC` (默认 ON) | 自研 WebRTC（libdatachannel）：`p2p`=局域网 HTTP 信令直连；`self_webrtc`=云端 WS 信令 + STUN/TURN 跨网 | `libdatachannel.so.0.24`（按平台分库）                                       |
| `zego`                  | `ENABLE_TRANSPORT_ZEGO` (默认 ON)   | 即构 Zego ExpressVideo 推流，编码帧注入（复用 MPP/Cedar 硬编码）+ IM 遥控通道                              | `libZegoExpressEngine.so`（transport/zego/lib，随模块）                      |

### Agora 后端特有

- RTM 遥控通道（Web SDK 4.x → RTM 发控制消息 → 设备 `on_rtm_data` → `OnControlMessage`）
- BWE 自适应码率、抖动缓冲 + PLC、LAN P2P 加速（`agora_lan_accelerate`，需 appid 后台开通）
- Token 鉴权：融合模式（`agora_token` 同时用于 RTC + RTM）/ 拆分模式（`agora_rtc_token` + `agora_rtm_token`），拆分字段优先

### KVS 后端特有

- 凭证三种来源：AKSK 直配、AWS STS Pull（`kvs_credential_url`）、IoT Core 证书（`kvs_iot_*`）
- TWCC 拥塞控制、ICE restart 重连、TURN 兜底

### 自研 WebRTC 后端特有

- 双模式：`p2p`（零云端，设备内嵌 HTTP 信令）+ `self_webrtc`（云端 WS 信令，依赖 `signal.makerzoon.com` coturn 部署）
- ICE server 动态获取（`/ice-servers` REST API）
- DataChannel 控制消息（Web → 设备）

### Zego 后端特有

- ExpressVideo 编码帧注入（`sendCustomVideoCaptureEncodedData`）：复用设备 MPP/Cedar 硬编码输出，Zego 只负责传输；首帧必须 SPS+PPS+I 合一（设备侧已做缓存拼接防御）
- 按需推流语义：`onRoomOnlineUserCountUpdate` 人数 > 1（除自己外有观众）才认为已连接，杜绝空推
- 鉴权三选一：AppSign（`zego_app_sign`）/ Token（`zego_token`，2.17.3+ 官方推荐，Pull 模式经 `zego_token_server_url` 拉取）/ License（`zego_license`，仅计费功能）；**app_sign 与 token 互斥**，混用实测导致 SDK 登录静默挂起，两者都配时代码按 Token 处理
- 房间/流 ID：`zego_room_id` 默认复用设备 SN（按设备天然隔离），`zego_stream_id` 默认 `"mower_" + sn`
- IM 遥控通道：`onIMRecvBroadcastMessage` / `onIMRecvCustomCommand` → `OnControlMessage` 透传（业务语义在宿主侧解析）
- **mr527 兼容**：vendored `libZegoExpressEngine.so` 已用 `src/transport/zego/tools/strip-alsa-symbol-versions.sh` 去掉 ALSA 符号版本绑定（`@ALSA_0.9` / `@ALSA_0.9.0rc4`）。mr527(OpenWrt) 的 libasound 无符号版本，原版 .so 链接报 `undefined reference to 'snd_pcm_open@ALSA_0.9'`，运行期 ld.so 也会拒绝绑定；去版本后 rk3576（有版本）与 mr527（无版本）均可正常加载。**升级 Zego SDK 后需重新执行该脚本并提交 .so**

## 架构

### 分层总览

```mermaid
graph TB
    subgraph L0["① 入口（薄壳）"]
        A["main() / network 宿主<br/>RsDaemon facade"]
    end

    subgraph L1["② 接口层 — include/（纯虚，零厂商 SDK 依赖）"]
        B1["ITokenProvider<br/>凭证提供者"]
        B2["IVideoSource<br/>视频源"]
        B3["StreamTransport<br/>传输引擎"]
        B4["VideoEncoder<br/>视频编码器"]
        B5["AudioPlayer<br/>音频播放器"]
        B6["IControlSink / ILogSink<br/>控制下沉 / 日志下沉"]
    end

    subgraph L2["③ 核心层 — src/"]
        C1["app/AppConfig<br/>配置 Load/Reload/WriteConfig"]
        C2["app/AppController<br/>主轮询循环 1s"]
        C3["pipeline/StreamPipeline<br/>推流流水线"]
        C4["pipeline/ShmVideoSource<br/>共享内存视频源"]
        C5["pipeline/DualCamMerger<br/>双摄融合 L1/L2"]
    end

    subgraph L3["④ 传输层 — src/transport/（各厂商 SDK 封装）"]
        D1["agora/<br/>AgoraTransport + RTM 通道 + token_fetcher"]
        D2["kvs/<br/>KvsTransport + STS/IoT 凭证"]
        D3["webrtc/<br/>P2P / SelfWebRTC + 信令 + ICE"]
        D4["zego/<br/>ZegoTransport + IM 通道 + 凭证"]
        D5["token_provider_factory<br/>按后端名建凭证提供者"]
    end

    subgraph L4["⑤ 适配层 — src/adapters/"]
        E1["ShmVideoSourceAdapter<br/>共享内存 → IVideoSource"]
        E2["EventBusControlSink<br/>控制消息 → IPC"]
        E3["LdLogSink<br/>日志 → 宿主 ld_log"]
    end

    subgraph L5["⑥ 平台层 — src/audio/ + src/video/"]
        F1["rk3576<br/>MPP 硬编 · ALSA"]
        F2["mr527<br/>Cedar/x264 · ALSA"]
        F3["host<br/>Stub 编解码"]
    end

    subgraph L6["⑦ 基础设施"]
        G1["registry/<br/>静态自注册 · 按名查找"]
        G2["yaml-cpp<br/>内嵌静态库"]
    end

    A --> L1
    L1 --> L2
    L2 --> L3
    L2 --> L4
    L2 --> L5
    L2 --> L6

    style L0 fill:#e1f5fe,stroke:#0288d1
    style L1 fill:#fff3e0,stroke:#f57c00
    style L2 fill:#e8f5e9,stroke:#388e3c
    style L3 fill:#fce4ec,stroke:#c2185b
    style L4 fill:#fff8e1,stroke:#f9a825
    style L5 fill:#e0f2f1,stroke:#00796b
    style L6 fill:#eceff1,stroke:#546e7a
```

### 推流数据流

```mermaid
sequenceDiagram
    participant C as Carrier
    participant S as ShmVideo<br/>Source
    participant P as Stream<br/>Pipeline
    participant E as Video<br/>Encoder
    participant T as Stream<br/>Transport
    participant R as 云端/App

    C->>S: NV21 帧 (IMU ts)
    P->>S: Pop()
    S-->>P: VideoFrame

    Note over P: 双摄融合 L1/L2<br/>尺寸自适应

    P->>E: Encode(yuv,pts)
    E-->>P: H.264 帧

    Note over P: PTS 兜底<br/>IMU 无效→本地时钟

    P->>T: SendVideo(pkt)
    T->>R: RTP / WebRTC

    R-->>T: 下行 PCM / REMB
    T-->>P: OnDownstreamAudio
    P->>P: EnqueuePcm → ALSA

    R-->>T: DataChannel / RTM / IM ctrl
    T-->>P: OnControlMessage
    P->>P: IControlSink → EventBus
```

### 凭证生命周期

凭证来源两模式（按后端 `CanFetch` 判断）：

- **Push 模式**（无 Pull 地址）：token 由 IoT 下发到 yaml，直接用，不请求 Token 服务
- **Pull 模式**（`agora_token_server_url` / `kvs_credential_url` / `zego_token_server_url` 已配）：启动即拉取，此后由 AppController 主循环驱动刷新

```mermaid
stateDiagram-v2
    [*] --> check_cfg

    check_cfg: 检查配置
    push: Push 模式<br/>yaml 凭证直接可用
    pull: Pull 模式<br/>启动即拉取
    running: 运行中
    expiring: 即将到期
    expired: 已过期
    renew: 静默续期
    restart: 重建连接

    check_cfg --> push: 有配置凭证且无 Pull 地址
    check_cfg --> pull: Pull 地址已配

    push --> running: 凭证入内存

    pull --> running: Fetch() 成功
    pull --> pull: 失败，5s 退避重试（限流 60s/10 次）

    running --> expiring: 时间驱动：剩余 < 提前量<br/>（KVS STS 等无回调后端）
    running --> expiring: SDK 回调 TokenPrivilegeWillExpire
    running --> expired: SDK 回调 ERR_TOKEN_EXPIRED

    expiring --> renew: Fetch → UpdateToken（2s 节流，3 次失败停止）
    expired --> restart: Fetch → Stop → Fini → 自动重启

    renew --> running: 续期成功
    restart --> running: 重建成功

    running --> changed: Reload 检测凭证指纹变化
    changed --> renew: 仅 token 变更（静默续期）
    changed --> restart: 多字段变更 → 重启
```

凭证刷新失败按 5s/10s/20s/40s/60s 指数退避，防止打爆云凭证接口限流。

### 后端热切换

改 `remote_transport_type` 后下一轮 Reload（1s）生效：先同步重建 TokenProvider（防止旧 provider 拿旧凭证放行新后端 Init），再 Stop+Fini+Init+Start。切换动作计入"无客户端超时豁免"——新后端首个客户端连上之前不计时，避免 Init + 客户端重连超时误触发自动停推。

### 无客户端超时自动停推

`no_client_timeout_sec`（默认 10s，0=禁用）：pipeline 已运行且无客户端（`IsConnected()=false`）持续超过该时长时：

1. 从磁盘重载配置，仅改 `enable=false` 后 `WriteConfig()` 原子写盘（不整份写回内存配置——内存可能有 Pull 拉取的临时凭证，写回会持久化过期 token）
2. 停推；`-e` 强制推流下跳过（写盘无效会形成停→立即重启循环）

## 设计原则

| 层级               | 原则                                                | 验收标准                                      |
| ------------------ | --------------------------------------------------- | --------------------------------------------- |
| `include/`       | 纯虚接口，零厂商依赖                                | 头文件不`#include` 任何厂商 SDK 头文件      |
| `src/app/`       | 仅依赖接口层，不感知具体后端                        | 编译不链接厂商 SDK`.so`                     |
| `src/transport/` | 每厂商一个子目录，自包含 SDK 头文件+封装+凭证提供者 | `#ifdef ENABLE_TRANSPORT_*` 控制编译        |
| `src/adapters/`  | 宿主环境适配（共享内存 / EventBus / 日志）          | network 嵌入只需替换 adapter 注入             |
| `src/audio         | video/`                                             | 按芯片平台封装编码器/声卡差异                 |
| `registry/`      | 静态初始化自注册，运行时按名查找                    | 新增后端只需加目录并调用`RegisterBackend()` |

## 编译

在 mowerpack_all 根目录下编译：

```bash
mkdir build && cd build

# RK3576 平台（MPP 硬编）
cmake .. -DPLATFORM_rk3576=ON
make remote_stream -j

# MR527 平台（cedar 硬编，默认；可切 x264 软编兜底）
cmake .. -DPLATFORM_mr527=ON -DMR527_USE_CEDAR_ENCODER=OFF
make remote_stream -j

# 本地调试（stub 编码器，host 动态链 yaml-cpp）
cmake .. -DPLATFORM_NAME=host
make remote_stream -j
```

构建说明：

- **rs_core 静态库**：平台无关核心编进 `rs_core`，可执行 `remote_stream` 只含 `src/main.cpp` 薄壳
- **`--whole-archive`**：静态库内后端自注册代码无人直接引用，链接时强制全部拉入
- **POST_BUILD 自动部署**：各平台 SDK `.so`（agora / datachannel / cedar / OpenCV）+ `remote_stream.yaml` 模板自动拷到输出目录
- **KVS 静态库按平台分库**：`transport/kvs/lib/aarch64/{rk3576,mr527}`（buildroot GCC13 与 mr527 GCC12.3 ABI 不兼容，libdatachannel 同理）
- **静态 OpenSSL/srtp2/usrsctp 符号隐藏**：`--exclude-libs` 限制在可执行内部——否则会与 libdatachannel 自带的 OpenSSL 3 / libsrtp 互相 interpose，导致 DTLS 握手失败（`SSL local private key check failed`）或 `srtp_init` 状态错乱
- **mr527 需 OpenSSL 3**：libdatachannel 依赖 `libssl.so.3` / `libcrypto.so.3`，mr527 sysroot 仅 1.1，从 `../third_party/openssl/output/mr527/lib` 显式带入
- **yaml-cpp 内嵌**：`src/yaml-cpp/`（设备静态链 `libyaml-cpp.a`，host 动态链系统库）

传输后端开关（按需裁减，节省 flash）：

```bash
cmake .. -DPLATFORM_rk3576=ON \
  -DENABLE_TRANSPORT_AGORA=ON \
  -DENABLE_TRANSPORT_KVS=ON \
  -DENABLE_TRANSPORT_WEBRTC=ON \
  -DENABLE_TRANSPORT_ZEGO=ON
```

## CA 证书部署

`kvs` 和 `self_webrtc` 后端需要 Amazon Root CA 1 证书用于 TLS 校验。
mr527 / rk3576 设备没有系统 CA 包，需手动部署到 `/etc/ssl/certs/`。

将仓库内 `config/certs/Amazon_Root_CA_1.pem` 推送到设备：

```bash
scp config/certs/Amazon_Root_CA_1.pem \
  root@<设备IP>:/etc/ssl/certs/Amazon_Root_CA_1.pem
```

验证：

```bash
openssl x509 -in /etc/ssl/certs/Amazon_Root_CA_1.pem -noout -subject
# 预期输出: subject=C = US, O = Amazon, CN = Amazon Root CA 1
```

> 证书同时被 KVS SDK（`AWS_KVS_CACERT_PATH`，main.cpp `InitEnv()` 自动探测）和 libdatachannel
> WebSocket 信令（`caCertificatePemFile`）使用，部署到该目录后无需额外配置。

## 配置

配置文件 `/userdata/mp_data/remote_stream.yaml`，独立于 `mowpack_config.json` / ShmCfg。
**缺失即报错退出**，不迁移、不兜底默认值。

配置下发建议用 `WriteConfig()`（原子写：写 `.tmp` → 回读校验 → `rename` 覆盖），勿直接覆写文件。

完整模版：[config/remote_stream.yaml](config/remote_stream.yaml)。**以下为核心配置说明**。

### 通用配置

| 字段                      | 类型   | 默认      | 说明                                                                                                                   |
| ------------------------- | ------ | --------- | ---------------------------------------------------------------------------------------------------------------------- |
| `remote_transport_type` | string | `agora` | 传输后端：`agora` / `kvs` / `p2p` / `self_webrtc` / `zego`                                                   |
| `sn`                    | string | `""`    | 设备 SN（凭证拉取鉴权凭据主体；设备端接口用设备证书私钥签名 `LD-DEVICE-SIG-V1`，见下文）。宿主注入（MachineInfo::dev_sn）优先，未注入时读此值 |
| `device_key_path`       | string | `""`    | 设备证书私钥路径（凭证接口签名用，与 AWS IoT MQTT 同一把 `aws_mqtt.key`）。宿主注入（MachineInfo::aws_key_path）优先，未注入时读此值（独立部署用） |
| `enable`                | bool   | `false` | 推流总开关。改值触发后端重建                                                                                           |
| `log_level`             | int    | `1`     | 0=DEBUG / 1=INFO / 2=WARN / 3=ERROR                                                                                    |
| `no_client_timeout_sec` | int    | `10`    | 无客户端超时自动停推（秒），0=禁用                                                                                     |

### 视频配置

| 字段                  | 类型 | 默认        | 说明                                           |
| --------------------- | ---- | ----------- | ---------------------------------------------- |
| `video_width`       | int  | `544`     | 编码宽（双摄融合开启后被实际源尺寸覆盖）       |
| `video_height`      | int  | `640`     | 编码高                                         |
| `video_fps`         | int  | `25`      | 帧率                                           |
| `video_bitrate_bps` | int  | `1000000` | 编码码率。双摄融合时画布 ≈ 2× 像素，建议翻倍 |
| `video_gop`         | int  | `40`      | GOP 间隔（25fps≈1.6s / 20fps=2s 一个关键帧）   |

### 双摄融合配置

rk3576 / mr527 将左+右两路相机合成为单帧推流（L1 或 L2 算法，二选一）。
开启后覆盖上层 `video_width` / `video_height`，以实际源尺寸为准。

**双摄融合为「后端重建生效」字段**：改值后需触发后端重建（切换 `enable` 或 `remote_transport_type`）。

| 字段                         | 类型 | 默认      | 说明                                                                                                                                                                                             |
| ---------------------------- | ---- | --------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| `video_merge_enable`       | bool | `false` | 双摄融合总开关。条件不满足时自动回落单路                                                                                                                                                         |
| `video_merge_overlap_px`   | int  | `0`     | **L1 重叠交叉淡入**：两路重叠区像素宽（旋转后坐标系），代码向上取整到 16 的倍数。`>0` 启用 L1，`=0` 不融合（硬拼接 1280×544）。建议填 16 的倍数（如 192/256/320）。输出宽 = 1280 − O |
| `video_merge_vshift_px`    | int  | `0`     | L1 右路相对左路垂直偏移（+向下），补偿安装位差                                                                                                                                                   |
| `video_merge_align`        | bool | `false` | **L2 差分门控融合**：`true` 启用 L2（`overlap_px` 被忽略）。输出单幅 640×544 居中画面                                                                                                 |
| `video_merge_align_thresh` | int  | `30`    | L2 差分门限（0-255）。亮度差 ≥ 此值的像素退回纯左路。越小越保守，越大融合越激进。建议 20-40                                                                                                     |

#### L1 重叠交叉淡入

两路重叠区按列 alpha（1→0）渐变叠加矩形拼接，合成无缝 panorama。
需设备实测标定抓两路静态帧，看同一物体横向错位量确定重叠宽 `overlap_px`。
视差大时重叠带会重影，如需更好效果可升级到 L2。

#### L2 差分门控融合（OpenCV ORB 自动标定）

1. 启动时 OpenCV ORB + RANSAC 自动标定两路 homography（结果缓存到进程退出）
2. 每帧将右路 warp 到左路坐标系，逐像素比较 |左 − warp右|
3. 吻合处（地面/远景）：0.5 均值融合去噪
4. 偏移大处（近景）：自动退回纯左路，消除重影/分裂

- 标定失败（低纹理草地）自动回落单路
- **需设备部署** `libopencv_*.so`（`third_party/opencv-4.8.0/lib/<平台>/`，POST_BUILD 自动拷贝）
- **mr527 注意**：cedar 不可用时走 x264 软编，L2 warp + 软编 CPU 偏高，必要时只用 L1

### 音频配置

| 字段                  | 类型   | 默认          | 说明                                               |
| --------------------- | ------ | ------------- | -------------------------------------------------- |
| `audio_enable`      | bool   | `true`      | 下行语音播放开关（App→设备单向）                  |
| `audio_sample_rate` | int    | `48000`     | 采样率                                             |
| `audio_channels`    | int    | `1`         | 声道数                                             |
| `audio_volume`      | int    | `80`        | 音量 0-100，运行时可调                             |
| `audio_device`      | string | `"default"` | ALSA 设备名（`hw:X,Y` / `dmix` / `default`） |

### Agora 后端配置

| 字段                                                  | 类型   | 说明                                                                                                                |
| ----------------------------------------------------- | ------ | ------------------------------------------------------------------------------------------------------------------- |
| `agora_app_id`                                      | string | App ID（换 appid 须配套重签`agora_token` / 重绑 `agora_license`，三者一套；appid 不支持热加载，改后须重启进程） |
| `agora_channel`                                     | string | 频道名                                                                                                              |
| `agora_uid`                                         | int    | 用户 ID                                                                                                             |
| `agora_token`                                       | string | Token（融合模式：RTC + RTM 共用；拆分字段非空时被覆盖）                                                             |
| `agora_rtc_token`                                   | string | 拆分模式 RTC Token（非空则 RTC 用它，否则 fallback 到`agora_token`）                                              |
| `agora_rtm_token`                                   | string | RTM Token（独立）                                                                                                   |
| `agora_token_server_url`                            | string | Pull 模式：token 服务地址（POST 获取 AccessToken2）。**仅启动 Load 时读取，改后须重启进程**；留空则 Push      |
| `agora_license`                                     | string | RTSA 商用授权码（32 字符），试用期为空                                                                              |
| `agora_sdk_log_dir`                                 | string | SDK 日志目录                                                                                                        |
| `agora_area_code`                                   | int    | 区域码位掩码，`4294967295` = 全球                                                                                 |
| `agora_bwe_min_bps` / `_max_bps` / `_start_bps` | int    | BWE 码率范围，声网按网络自动调整                                                                                    |
| `agora_audio_jitter_buffer`                         | bool   | 抖动缓冲 + PLC，弱网改善断音                                                                                        |
| `agora_audio_decode`                                | bool   | SDK 是否解码下行音频为 PCM（诊断开关）                                                                              |
| `agora_lan_accelerate`                              | bool   | P2P 局域网直连（需 appid 后台开通；当前连接类型看设备`on_rtc_stats` 日志 `lan_accelerate_state`）               |
| `agora_rtm_uid`                                     | string | RTM 遥控通道用户 ID（≤64B），空则不启用                                                                            |

### KVS 后端配置

| 字段                                    | 类型   | 说明                                                                                                                                                                                |
| --------------------------------------- | ------ | ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `kvs_credential_url`                  | string | **STS Pull 模式**：临时凭证服务地址。配置后启动即拉取（覆盖 yaml 旧值）；留空则用下面静态配置。**仅启动 Load 时读取，改后须重启进程**                                   |
| `kvs_access_key` / `kvs_secret_key` | string | AWS 静态凭证（与 Pull / IoT 证书模式三选一）                                                                                                                                        |
| `kvs_session_token`                   | string | 临时会话 token（短期凭证才需，可空）                                                                                                                                                |
| `kvs_region`                          | string | AWS 区域（默认`us-east-1`；中国区 `cn-north-1`）                                                                                                                                |
| `kvs_channel_name`                    | string | Signaling Channel 名                                                                                                                                                                |
| `kvs_cognito_pool_id`                 | string | Cognito 身份池 ID                                                                                                                                                                   |
| `kvs_iot_*`                           | string | IoT Core 证书模式（`iot_endpoint` / `iot_role_alias` / `iot_cert_path` / `iot_private_key_path` / `iot_ca_cert_path`；配齐 endpoint+cert+key 即启用，无需 AKSK/STS Pull） |
| `kvs_enable_turn`                     | bool   | 启用 TURN                                                                                                                                                                           |
| `kvs_enable_twcc`                     | bool   | TWCC 拥塞控制                                                                                                                                                                       |
| `kvs_max/min/start_bitrate_bps`       | int    | 码率范围                                                                                                                                                                            |

### 自研 WebRTC 后端配置

| 字段                                                  | 类型   | 说明                                                                             |
| ----------------------------------------------------- | ------ | -------------------------------------------------------------------------------- |
| `webrtc_listen_port`                                | int    | `p2p` 模式内嵌 HTTP 信令端口（`POST /webrtc/offer` + web 静态资源）          |
| `webrtc_enable_mdns`                                | bool   | mDNS 广播（预留，依赖 avahi，默认关）                                            |
| `webrtc_signaling_url`                              | string | `self_webrtc` 信令 WS 地址（已部署：`wss://signal.makerzoon.com/ws`）        |
| `webrtc_device_id`                                  | string | 设备标识 = 信令房间号（必填，viewer 端同值）                                     |
| `webrtc_stun_url`                                   | string | STUN 服务器（跨网 srflx 打洞）                                                   |
| `webrtc_turn_url` / `_username` / `_credential` | string | TURN relay（预留，动态凭证待接入）                                               |
| `webrtc_web_root`                                   | string | web 资源根目录，空使用`<可执行目录>/web`（设备需外部部署 remote_control.html） |

### Zego 后端配置

| 字段                      | 类型   | 说明                                                                                                               |
| ------------------------- | ------ | ------------------------------------------------------------------------------------------------------------------ |
| `zego_app_id`           | int    | 即构 App ID                                                                                                        |
| `zego_app_sign`         | string | AppSign 鉴权（与 Token 互斥，两者都配时代码按 Token 处理）                                                         |
| `zego_token`            | string | 临时 Token 鉴权（2.17.3+ 官方推荐）                                                                                |
| `zego_license`          | string | License 鉴权串（仅计费功能需要；setLicense 仅 createEngine 前生效，变更需引擎重建）                                |
| `zego_room_id`          | string | 房间 ID（默认复用设备 SN；仅`[0-9A-Za-z_-]`，≤128B，与 Web 互通禁用 `%`）                                     |
| `zego_stream_id`        | string | 推流 streamID（默认`"mower_" + sn`，每设备唯一）                                                                 |
| `zego_sdk_log_dir`      | string | SDK 日志/状态目录（**必须指向持久分区**：rootfs overlay 仅 60MB 会打爆；默认 `/userdata/mp_data/zegolog`） |
| `zego_token_server_url` | string | Pull 模式：token 服务地址（约定同`agora_token_server_url`），留空则 Push                                         |

## Token 拉取（token_fetcher）

### 概述

`src/transport/agora/token_fetcher.cpp` 负责向 Token 服务拉取声网 AccessToken2 (007 格式) Token，供 Agora 后端使用。设计原则：**纯 C++ 标准库 + 原生 socket，零外部 HTTP/JSON 依赖**。KVS / Zego 的 Pull 走各自 provider 内的 HTTP 实现（约定同 `*_token_server_url`）。

### 抽象分层

`ITokenProvider`（`include/token_provider.h`）屏蔽各后端凭证差异，`token_provider_factory.cpp` 按 `transport_type` 返回对应实现；各实现已迁入 `transport/<backend>/` 目录：

```
┌──────────────────────────────────────────────────────────────────┐
│  AppController（主循环）                                          │
│  token_provider_->CanFetch(cfg) → Fetch(cfg, &cred)              │
│  ApplyCredentials(cred, cfg) / CredentialFingerprint(cfg)        │
│  （不依赖任何具体后端）                                            │
└──────────────┬───────────────────────────────────────────────────┘
               │ ITokenProvider (include/token_provider.h)
               ▼
┌──────────────────────────────────────────────────────────────────┐
│  src/transport/（按后端分目录）                                    │
│  agora/AgoraTokenProvider   → token_fetcher.cpp (HTTP Pull)      │
│  kvs/KvsTokenProvider       → kvs_credential_url STS Pull        │
│  zego/ZegoTokenProvider     → zego_token_server_url Pull         │
│  kvs/null_token_provider    → p2p/self_webrtc 无需凭证（恒就绪）  │
└──────────────────────────────────────────────────────────────────┘
```

### 数据流（Agora 后端示例）

```
┌──────────────────────────────────────────────────────────────────┐
│  AppController (调用方)                                           │
│  ITokenProvider::Fetch(cfg, &cred)                               │
└──────────────┬───────────────────────────────────────────────────┘
               │ AgoraTokenProvider::Fetch()
               ▼
┌──────────────────────────────────────────────────────────────────┐
│  token_fetcher.cpp（零依赖 HTTP 实现）                             │
│                                                                  │
│  1. ParseUrl(server_url)  → host, port, path                     │
│  2. BuildDeviceAuthBody() → LD-DEVICE-SIG-V1 设备私钥签名         │
│  3. TCP connect (非阻塞+select超时) → send HTTP POST              │
│  4. recv → 解析状态行 → Content-Length → 读 body                  │
│  5. 解析 data：token/channel_name/uid/rtm_user_id/expires_*      │
│  6. 返回 AgoraTokenResponse → 包装为 TokenCredentials            │
└──────────────┬───────────────────────────────────────────────────┘
               │ HTTP POST /api/dev/device/agora/token
               ▼
┌──────────────────────────────────────────────────────────────────┐
│  后台凭证服务                                                     │
│  验签 LD-DEVICE-SIG-V1 → 签发 AccessToken2 (RTC + RTM, 900s)     │
└──────────────────────────────────────────────────────────────────┘
```

### 设备端签名鉴权（LD-DEVICE-SIG-V1）

Agora Token 与 KVS STS 凭证接口统一使用设备证书私钥（与 AWS IoT MQTT 同一把
`aws_mqtt.key`）签名，不再使用 `verification_token`。实现见 `src/transport/device_sig.cpp`。

- 待签串（5 行 `\n` 连接，最后一行后无换行，UTF-8）：
  ```
  LD-DEVICE-SIG-V1
  <接口路由路径：/device/agora/token 或 /device/kvs/webrtc/credentials>
  <sn>
  <timestamp，Unix 秒>
  <nonce，16 字节随机数 → 32 位小写 hex>
  ```
- 签名：SHA-256；RSA 证书 → PKCS#1 v1.5；EC 证书 → DER ECDSA；结果标准 Base64（含 `=`）
- 签名路径**不含**网关前缀（如 `/api/dev`），由代码按接口写死常量
- `timestamp` 与服务器偏差需 ≤300s（设备需完成 NTP 校时）；服务器返回 `30010` 表示过期
- 请求体只允许以下 4 个字段（其他字段会被后台拒绝）：

```json
{
    "sn":        "设备序列号",
    "timestamp": 1796720092,
    "nonce":     "8f3a1c9e0b7d4e2fa6c51d3b9e07f824",
    "signature": "Base64 编码的签名"
}
```

### 零依赖实现

| 组件      | 实现方式                                 | 代码位置                                       |
| --------- | ---------------------------------------- | ---------------------------------------------- |
| URL 解析  | 手工解析`http://host[:port][/path]`    | `ParseUrl()`                                 |
| 设备签名  | OpenSSL EVP（SHA-256 + RSA/EC 私钥）     | `device_sig.cpp` `BuildDeviceSig()`           |
| JSON 构造 | 固定 4 字段拼接                           | `BuildDeviceAuthBody()`                       |
| JSON 解析 | 手工状态机提取字符串/整数值              | `JsonExtractInt()` / `JsonExtractString()` |
| HTTP      | 原生 socket +`gethostbyname` DNS       | `TcpConnect()`                               |
| 超时控制  | 非阻塞 connect +`select()` + 阻塞 recv | `TcpConnect()` / `RecvTimeout()`           |

### 响应处理

成功时提取 `data` 下以下字段：

| 字段                  | 用途                         |
| --------------------- | ---------------------------- |
| `data.token`        | AccessToken2（RTC + RTM 共用）；**不打印明文** |
| `data.channel_name` | RTC 频道名（服务端固定为 SN），回写 `agora_channel` |
| `data.uid`          | RTC 用户 ID（服务端固定为 `"0"`），回写 `agora_uid` |
| `data.rtm_user_id`  | RTM 用户 ID（服务端固定为 SN），回写 `agora_rtm_uid` |
| `data.expires_in`   | 有效期秒数（900） |
| `data.expires_at`   | 过期 Unix 秒时间戳，用于到期前 120s 静默刷新 |

审计日志示例（不包含 token 明文）：

```
[TokenFetch] 成功获取 token (len=XXX, expires_in=900s, expires_at=..., channel=xxx, uid=0, rtm_user=xxx)
```

### 调用方式

```cpp
remote_stream::TokenFetchRequest tfr;
tfr.server_url = cfg.agora.token_server_url;  // http://host:port/api/dev/device/agora/token
tfr.sn          = cfg.sn;                     // 设备序列号（MachineInfo::dev_sn 注入，同 KVS）
tfr.key_path    = cfg.device_key_path;        // 设备证书私钥（MachineInfo::aws_key_path 注入）

remote_stream::AgoraTokenResponse rsp;
if (remote_stream::FetchAgoraToken(tfr, &rsp, /*timeout_ms=*/5000) != 0) {
    // 失败处理：签名/时间未同步 / DNS 解析失败 / 连接超时 / HTTP 非 200 / code != 0
}
// rsp.token / rsp.channel_name / rsp.uid / rsp.rtm_user_id / rsp.expires_at
```

## 使用

设备上启动：

```bash
# 前台运行
/oem/mowpack_1/bin/remote_stream

# 调试：强制推流（忽略配置 enable=false）
/oem/mowpack_1/bin/remote_stream -e

# 后端热切换：改 remote_stream.yaml 中 remote_transport_type → p2p，下一轮 Reload(1s) 自动生效
```

命令行选项：

| 参数                 | 说明                              |
| -------------------- | --------------------------------- |
| `-e`, `--enable` | 强制推流（忽略配置 enable=false） |
| `-h`, `--help`   | 帮助                              |

network 宿主内嵌（不跑独立进程）：

```cpp
remote_stream::RsDaemon daemon;
daemon.SetConfigPath("/userdata/mp_data/remote_stream.yaml");
daemon.SetVideoSource(std::make_shared<remote_stream::ShmVideoSourceAdapter>());
daemon.SetControlSink(std::make_shared<remote_stream::EventBusControlSink>());
daemon.SetLogSink(std::make_shared<remote_stream::LdLogSink>());
daemon.SetSn(machine_info.dev_sn);   // 宿主注入 SN，优先于 yaml
daemon.RunAsync();                   // 后台轮询线程；也可直接 Run() 阻塞
```

### 遥控界面

WebRTC 后端（p2p / self_webrtc）启动后，同局域网浏览器访问：

```
http://<设备IP>:8080/
```

web 资源（`remote_control.html`）需部署到 `webrtc_web_root` 指定目录（空则 `<可执行目录>/web`），页面通过 `POST /webrtc/offer` 信令建连。

## 目录结构

```
remote_stream/
├── CMakeLists.txt               # rs_core 静态库 + 独立可执行 + 后端开关 + 平台分支
├── config/
│   ├── remote_stream.yaml       # 配置模板（POST_BUILD 自动拷到输出目录）
│   └── certs/                   # CA 证书（Amazon_Root_CA_1.pem，设备端部署到 /etc/ssl/certs/）
├── cmake/
│   ├── platform_rk3576.cmake    # MPP 硬编 + RGA 兜底旋转 + OpenCV
│   ├── platform_mr527.cmake     # cedar/x264 编码 + OpenCV
│   ├── platform_host.cmake      # host stub
│   └── post_build.cmake         # SDK .so + yaml 模板部署
├── include/                     # 对外接口层（纯虚，零厂商依赖）
│   ├── rs_daemon.h              #   RsDaemon facade（CBB 嵌入入口）
│   ├── stream_transport.h       #   传输引擎接口 + VideoPacket/AudioFrame
│   ├── video_source.h           #   视频源接口（IVideoSource）
│   ├── video_encoder.h          #   编码器接口
│   ├── audio_player.h           #   音频播放接口
│   ├── token_provider.h         #   凭证提供者接口
│   ├── control_channel.h        #   控制通道接口（RTM/IM/DataChannel 统一）
│   ├── control_sink.h           #   控制指令下沉接口
│   ├── log_sink.h               #   日志下沉接口
│   └── ...                      #   transport_config / transport_backend / result 等
└── src/
    ├── main.cpp                 # 入口薄壳（CLI 解析 → RsDaemon）
    ├── rs_daemon.cpp            # RsDaemon facade 实现
    ├── log_sink.cpp             # StdioLogSink
    ├── app/                     # AppConfig（Load/Reload/WriteConfig）+ AppController（主循环）
    ├── pipeline/                # StreamPipeline / ShmVideoSource / DualCamMerger / CamAligner / FrameRotator
    ├── registry/                # TransportBackend / AudioPlayer / VideoEncoder 注册表（静态自注册）
    ├── transport/               # 传输后端（每厂商一个子目录，含各自凭证提供者）
    │   ├── agora/               #   声网 RTSA（+ RTM 通道 + token_fetcher）
    │   ├── kvs/                 #   AWS KVS WebRTC（+ STS/IoT 凭证）
    │   ├── webrtc/              #   自研 WebRTC / libdatachannel（p2p / self_webrtc）
    │   └── zego/                #   即构 Zego（+ IM 通道 + 凭证）
    ├── adapters/                # 宿主环境适配：ShmVideoSourceAdapter / EventBusControlSink / LdLogSink
    ├── audio/                   # 平台音频实现（rk3576 ALSA / mr527 ALSA / host stub）
    ├── video/                   # 平台编码实现（rk3576 MPP / mr527 cedar+x264 / host stub）
    └── yaml-cpp/                # 内嵌 yaml-cpp（设备静态链）
```

## 平台支持

| 平台                             | 编码器                                  | 音频                  | 双摄融合                                              | 状态     |
| -------------------------------- | --------------------------------------- | --------------------- | ----------------------------------------------------- | -------- |
| **rk3576** (Rockchip)      | MPP 硬件 H.264                          | ALSA (asound)         | L1 + L2（carrier RGA 已旋转，rs 端直接解释 640×544）  | 生产就绪 |
| **mr527** (Allwinner T527) | Cedar 硬件 H.264（默认）/ x264 软件兜底 | ALSA (asound)         | L1 + L2（carrier G2D 已旋转，rs 端直接解释 640×544） | 生产就绪 |

## 关键依赖

- **yaml-cpp**：配置文件解析（内嵌 `src/yaml-cpp/`，设备静态链 / host 动态链）
- **OpenCV 4.8**：双摄融合 L2 特征对齐（`third_party/opencv-4.8.0` 预编 .so，POST_BUILD 自动部署）
- **libmpc / mpsdk**：共享内存视频源、IMU 姿态、EventBus 控制下沉（`libs/libmpc`，`libs/mpsdk`）
- **各后端 SDK**：见传输后端表格（Agora / KVS 静态库 / libdatachannel / Zego，均随模块 vendoring）
