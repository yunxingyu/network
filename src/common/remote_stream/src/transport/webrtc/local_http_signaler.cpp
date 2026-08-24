/**
 * @file local_http_signaler.cpp
 * @author fangshijian (fangshijian@ldrobot.com)
 * @brief 极简 HTTP/1.1 server 实现：仅支持 POST + Content-Length，单端点路由。
 *        不依赖任何第三方 HTTP 库（局域网信令场景足够，避免外部代码引入）。
 * @version 0.1
 * @date 2026-07-06
 * @copyright Copyright (c) {2026} 深圳乐动机器人版权所有
 */

#include "local_http_signaler.h"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cerrno>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>

#include "ld_log.h"

namespace remote_stream {

    namespace {

        constexpr int kBacklog = 4;
        constexpr size_t kMaxBodyBytes = 1 << 20;

        const std::string kTestPageHtml = R"rawhtml(<!DOCTYPE html>
<html lang="zh-CN">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width,initial-scale=1.0">
<title>WebRTC P2P</title>
<style>
*{margin:0;padding:0;box-sizing:border-box}
body{font-family:-apple-system,BlinkMacSystemFont,'Segoe UI',sans-serif;background:#1a1a2e;color:#e0e0e0}
.container{max-width:900px;margin:0 auto;padding:20px}
h1{text-align:center;margin-bottom:20px;font-size:1.5em;color:#00d4ff}
.panel{background:#16213e;border-radius:12px;padding:20px;margin-bottom:16px}
.panel h2{font-size:1.1em;color:#00d4ff;margin-bottom:12px}
.row{display:flex;gap:12px;align-items:center;margin-bottom:10px;flex-wrap:wrap}
label{min-width:80px;font-size:.9em;color:#aaa}
input,select{flex:1;min-width:180px;padding:8px 12px;border-radius:6px;border:1px solid #333;background:#0f3460;color:#e0e0e0;font-size:.9em}
button{padding:10px 24px;border-radius:8px;border:none;font-size:.95em;cursor:pointer;transition:all .2s}
.bp{background:#00d4ff;color:#1a1a2e;font-weight:600}
.bp:hover{background:#00b8d9}
.bp:disabled{background:#555;cursor:not-allowed}
.bd{background:#e74c3c;color:#fff}
.bd:hover{background:#c0392b}
#vc{position:relative;background:#000;border-radius:12px;overflow:hidden;aspect-ratio:16/9;max-height:70vh;margin:0 auto}
#rv{width:100%;height:100%;object-fit:contain}
#vo{position:absolute;top:10px;left:10px;display:flex;gap:8px}
.bg{padding:4px 10px;border-radius:4px;font-size:.75em;font-weight:600}
.gg{background:rgba(0,200,83,.3);color:#00c853}
.gr{background:rgba(231,76,60,.3);color:#e74c3c}
.gy{background:rgba(255,193,7,.3);color:#ffc107}
#st{font-size:.8em;color:#888;margin-top:8px}
#lg{background:#0a0a1a;border-radius:8px;padding:12px;max-height:200px;overflow-y:auto;font-family:'Fira Code',monospace;font-size:.78em;line-height:1.6}
.li{color:#00d4ff}.lo{color:#00c853}.le{color:#e74c3c}.lw{color:#ffc107}
</style>
</head>
<body>
<div class="container">
<h1>WebRTC P2P 视频推流测试</h1>
<div class="panel">
<h2>连接配置</h2>
<div class="row"><label>设备地址</label><input id="du" type="text" value="" placeholder="http://IP:PORT"></div>
<div class="row"><label>ICE 模式</label><select id="im"><option value="lan">局域网(仅host)</option><option value="stun">STUN穿透</option></select></div>
<div class="row"><label>STUN</label><input id="su" type="text" value="stun:stun.l.google.com:19302" disabled></div>
<div class="row" style="justify-content:flex-end;gap:10px"><button id="bc" class="bp" onclick="doConnect()">连接设备</button><button id="bd" class="bd" onclick="doDisconnect()" disabled>断开</button></div>
</div>
<div class="panel">
<h2>视频画面</h2>
<div id="vc"><video id="rv" autoplay playsinline muted></video><div id="vo"><span id="bs" class="bg gr">未连接</span><span id="bc2" class="bg gy" style="display:none">H264</span></div></div>
<div id="st"></div>
</div>
<div class="panel"><h2>日志</h2><div id="lg"></div></div>
</div>
<script>
var L=document.getElementById('lg'),V=document.getElementById('rv'),BS=document.getElementById('bs'),BC=document.getElementById('bc2'),ST=document.getElementById('st'),BCn=document.getElementById('bc'),BD=document.getElementById('bd'),IM=document.getElementById('im'),SU=document.getElementById('su');
IM.onchange=function(){SU.disabled=IM.value==='lan'};
var pc=null,si=null,micStream=null;
function lg(m,c){var t=new Date().toLocaleTimeString('zh-CN',{hour12:false});L.innerHTML+='<div class="l'+(c==='ok'?'o':c==='err'?'e':c==='warn'?'w':'i')+'">['+t+'] '+m+'</div>';L.scrollTop=L.scrollHeight}
function ss(t,c){BS.textContent=t;BS.className='bg bg-'+c}
function doConnect(){
var b=du.value.replace(/\/+$/,''),im=IM.value;
BCn.disabled=true;ss('连接中...','y');
try{pc=new RTCPeerConnection({iceServers:im==='stun'?[{urls:SU.value}]:[]});
pc.ontrack=function(e){lg('track: '+e.track.kind,'ok');if(e.track.kind==='video'){V.srcObject=e.streams[0];BC.style.display=''}};
pc.oniceconnectionstatechange=function(){var s=pc.iceConnectionState;lg('ICE: '+s,s==='connected'||s==='completed'?'ok':s==='failed'?'err':'info');if(s==='connected'||s==='completed'){ss('已连接','g');BD.disabled=false;startSt()}else if(s==='failed'||s==='disconnected'){ss('断开','r');stopSt()}};
pc.onconnectionstatechange=function(){lg('PC: '+pc.connectionState,'info')};
pc.addTransceiver('video',{direction:'recvonly'});
var at=pc.addTransceiver('audio',{direction:'sendrecv'});
try{var caps=RTCRtpSender.getCapabilities('audio');var pcmu=caps.codecs.find(function(c){return c.mimeType==='audio/PCMU'});if(pcmu){at.setCodecPreferences([pcmu]);lg('audio codec=PCMU','ok')}else{lg('no PCMU in capabilities','warn')}}catch(e){lg('setCodecPreferences fail: '+e.message,'warn')}
if(navigator.mediaDevices&&navigator.mediaDevices.getUserMedia){navigator.mediaDevices.getUserMedia({audio:true,video:false}).then(function(s){if(micStream){micStream.getTracks().forEach(function(t){t.stop()})}micStream=s;var t=s.getAudioTracks()[0];if(t){at.sender.replaceTrack(t);lg('mic on: '+(t.label||''),'ok')}}).catch(function(e){lg('mic fail: '+e.message,'err')})}else{lg('mic skip: non-secure context (need localhost/HTTPS), video unaffected','warn')};
pc.createOffer().then(function(o){return pc.setLocalDescription(o)}).then(function(){lg('offer created','info');return wig(pc,5000)}).then(function(){lg('send offer...','info');return fetch(b+'/webrtc/offer',{method:'POST',headers:{'Content-Type':'application/sdp'},body:pc.localDescription.sdp})}).then(function(r){if(!r.ok)throw new Error('HTTP '+r.status);return r.text()}).then(function(a){lg('answer len='+a.length,'ok');return pc.setRemoteDescription({type:'answer',sdp:a})}).then(function(){lg('answer set OK','ok')}).catch(function(e){lg('ERR: '+e.message,'err');ss('失败','r');BCn.disabled=false;cleanup()})
}catch(e){lg('ERR: '+e.message,'err');ss('失败','r');BCn.disabled=false;cleanup()}}
function wig(p,t){return new Promise(function(r){if(p.iceGatheringState==='complete'){r();return}var s=Date.now(),c=function(){if(p.iceGatheringState==='complete'||Date.now()-s>t)r();else setTimeout(c,100)};p.onicegatheringstatechange=c;c()})}
function doDisconnect(){cleanup();ss('未连接','r');BCn.disabled=false;BD.disabled=true;BC.style.display='none';stopSt();lg('disconnected','warn')}
function cleanup(){if(pc){pc.ontrack=null;pc.oniceconnectionstatechange=null;pc.onconnectionstatechange=null;pc.close();pc=null}if(micStream){micStream.getTracks().forEach(function(t){t.stop()});micStream=null}V.srcObject=null}
function startSt(){stopSt();si=setInterval(function(){if(!pc)return;pc.getStats().then(function(s){var b=0,f=0,fp=0;s.forEach(function(r){if(r.type==='inbound-rtp'&&r.kind==='video'){b=r.bytesReceived||0;f=r.framesDecoded||0;fp=r.framesPerSecond||0}});ST.textContent='Recv: '+(b/1024).toFixed(0)+'KB | Frames: '+f+' | FPS: '+fp.toFixed(1)})},1000)}
function stopSt(){if(si){clearInterval(si);si=null}ST.textContent=''}
du.value=location.protocol+'//'+location.host;
lg('Ready. Click connect.','info');
</script>
</body>
</html>)rawhtml";

        // 从 fd 精确读取 need 字节（body 续读用）。返回实际读到字节数，<=0 失败。
        ssize_t RecvExact(int fd, char *buf, size_t need) {
            size_t got = 0;
            while (got < need) {
                ssize_t n = recv(fd, buf + got, need - got, 0);
                if (n > 0) {
                    got += static_cast<size_t>(n);
                    continue;
                }
                if (n == 0) break; // peer 关闭
                if (errno == EINTR) continue;
                return -1;
            }
            return static_cast<ssize_t>(got);
        }

        void SendAll(int fd, const char *data, size_t len) {
            size_t sent = 0;
            while (sent < len) {
                ssize_t n = send(fd, data + sent, len - sent, 0);
                if (n > 0) {
                    sent += static_cast<size_t>(n);
                    continue;
                }
                if (errno == EINTR) continue;
                break;
            }
        }

        void SendResponse(int fd, int code, const std::string &status,
                          const std::string &content_type, const std::string &body) {
            std::string resp = "HTTP/1.1 " + std::to_string(code) + " " + status + "\r\n";
            resp += "Content-Type: " + content_type + "\r\n";
            resp += "Content-Length: " + std::to_string(body.size()) + "\r\n";
            resp += "Access-Control-Allow-Origin: *\r\n";
            resp += "Connection: close\r\n\r\n";
            resp += body;
            SendAll(fd, resp.data(), resp.size());
        }

        // 大小写不敏感查 Content-Length 头并解析。返回解析到的字节数，0 表示缺失。
        size_t FindContentLength(const std::string &headers) {
            const std::string needle = "content-length:";
            for (size_t i = 0; i + needle.size() <= headers.size(); ++i) {
                bool match = true;
                for (size_t j = 0; j < needle.size(); ++j) {
                    if (std::tolower(static_cast<unsigned char>(headers[i + j])) !=
                        needle[j]) {
                        match = false;
                        break;
                    }
                }
                if (!match) continue;
                size_t colon = i + needle.size() - 1; // 指向 ':'
                size_t eol = headers.find("\r\n", colon);
                if (eol == std::string::npos) return 0;
                std::string num = headers.substr(colon + 1, eol - colon - 1);
                return static_cast<size_t>(strtoul(num.c_str(), nullptr, 10));
            }
            return 0;
        }

        // 按扩展名给 MIME（web 资源：html/svg/js/css/图片）。
        std::string MimeOf(const std::string &path) {
            auto dot = path.find_last_of('.');
            if (dot == std::string::npos) return "application/octet-stream";
            std::string ext = path.substr(dot);
            if (ext == ".html" || ext == ".htm") return "text/html; charset=utf-8";
            if (ext == ".svg") return "image/svg+xml";
            if (ext == ".js") return "application/javascript";
            if (ext == ".css") return "text/css";
            if (ext == ".json") return "application/json";
            if (ext == ".png") return "image/png";
            if (ext == ".jpg" || ext == ".jpeg") return "image/jpeg";
            return "application/octet-stream";
        }
    } // namespace

    LocalHttpSignaler::LocalHttpSignaler() = default;

    LocalHttpSignaler::~LocalHttpSignaler() { Stop(); }

    int LocalHttpSignaler::Start(uint16_t port, std::string web_root, OfferHandler handler) {
        if (running_.load()) return 0;
        if (!handler) return -1;

        handler_ = std::move(handler);
        port_ = port;
        web_root_ = std::move(web_root);

        listen_fd_ = socket(AF_INET, SOCK_STREAM, 0);
        if (listen_fd_ < 0) {
            LOGE("[HttpSignal] socket failed: %s", std::strerror(errno));
            return -2;
        }
        int yes = 1;
        setsockopt(listen_fd_, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));

        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_addr.s_addr = htonl(INADDR_ANY);
        addr.sin_port = htons(port);
        if (bind(listen_fd_, reinterpret_cast<sockaddr *>(&addr), sizeof(addr)) < 0) {
            LOGE("[HttpSignal] bind :%u failed: %s", port, std::strerror(errno));
            close(listen_fd_);
            listen_fd_ = -1;
            return -3;
        }
        if (listen(listen_fd_, kBacklog) < 0) {
            LOGE("[HttpSignal] listen failed: %s", std::strerror(errno));
            close(listen_fd_);
            listen_fd_ = -1;
            return -4;
        }

        running_.store(true);
        thread_ = std::thread(&LocalHttpSignaler::ServerLoop, this);
        LOGI("[HttpSignal] listening on 0.0.0.0:%u (POST /webrtc/offer, web_root=%s)",
             port, web_root_.empty() ? "(off)" : web_root_.c_str());
        return 0;
    }

    void LocalHttpSignaler::Stop() {
        if (!running_.exchange(false)) return;
        if (listen_fd_ >= 0) {
            shutdown(listen_fd_, SHUT_RDWR);
            close(listen_fd_);
            listen_fd_ = -1;
        }
        if (thread_.joinable()) thread_.join();
        LOGI("[HttpSignal] stopped");
    }

    void LocalHttpSignaler::ServerLoop() {
        while (running_.load()) {
            // select 带 200ms 超时，让循环周期检查 running_，保证 Stop 时及时退出。
            fd_set rfds;
            FD_ZERO(&rfds);
            FD_SET(listen_fd_, &rfds);
            timeval tv{};
            tv.tv_sec = 0;
            tv.tv_usec = 200 * 1000;
            int sr = select(listen_fd_ + 1, &rfds, nullptr, nullptr, &tv);
            if (sr <= 0) continue; // 超时 / 信号
            if (!FD_ISSET(listen_fd_, &rfds)) continue;

            sockaddr_in cli{};
            socklen_t clilen = sizeof(cli);
            int fd = accept(listen_fd_, reinterpret_cast<sockaddr *>(&cli), &clilen);
            if (fd < 0) {
                if (errno == EINTR) continue;
                if (!running_.load()) break;
                continue;
            }
            HandleConnection(fd);
            close(fd);
        }
    }

    bool LocalHttpSignaler::HandleConnection(int fd) {
        // 1. 读到 \r\n\r\n 拿到完整 headers
        std::string req;
        char buf[2048];
        size_t header_end = std::string::npos;
        while (header_end == std::string::npos) {
            ssize_t n = recv(fd, buf, sizeof(buf), 0);
            if (n <= 0) return false;
            req.append(buf, static_cast<size_t>(n));
            if (req.size() > kMaxBodyBytes) {
                SendResponse(fd, 413, "Payload Too Large", "text/plain", "headers too big\n");
                return false;
            }
            header_end = req.find("\r\n\r\n");
        }

        // 2. 解析 request line
        size_t eol0 = req.find("\r\n");
        std::string line = req.substr(0, eol0);

        // CORS preflight: 浏览器先发 OPTIONS，直接回 204
        if (line.compare(0, 8, "OPTIONS ") == 0) {
            std::string resp = "HTTP/1.1 204 No Content\r\n";
            resp += "Access-Control-Allow-Origin: *\r\n";
            resp += "Access-Control-Allow-Methods: POST, OPTIONS\r\n";
            resp += "Access-Control-Allow-Headers: Content-Type\r\n";
            resp += "Access-Control-Max-Age: 86400\r\n";
            resp += "Content-Length: 0\r\n\r\n";
            SendAll(fd, resp.data(), resp.size());
            return true;
        }

        size_t sp1 = line.find(' ');
        size_t sp2 = line.find(' ', sp1 + 1);
        std::string method = line.substr(0, sp1);
        std::string path = line.substr(sp1 + 1, sp2 - sp1 - 1);

        // GET：web_root 非空时托管遥控界面（remote_control.html + icons/...），否则回退内嵌测试页。
        // 路径穿越防护：拒绝含 ".." 的路径。
        if (method == "GET") {
            std::string rel = path;
            if (rel == "/" || rel == "/index.html") rel = "/remote_control.html";
            if (rel == "/center") rel = "/remote_control_center.html"; // 跨网遥控统一页（p2p/agora/kvs）
            if (!web_root_.empty() && rel.find("..") == std::string::npos) {
                std::ifstream f(web_root_ + rel, std::ios::binary);
                if (f) {
                    std::string content((std::istreambuf_iterator<char>(f)),
                                        std::istreambuf_iterator<char>());
                    SendResponse(fd, 200, "OK", MimeOf(rel), content);
                    return true;
                }
                // 文件缺失落到下方 404
            }
            if (path == "/" || path == "/index.html") {
                SendResponse(fd, 200, "OK", "text/html; charset=utf-8", kTestPageHtml);
                return true;
            }
            SendResponse(fd, 404, "Not Found", "text/plain", "not found\n");
            return false;
        }

        if (method != "POST") {
            SendResponse(fd, 405, "Method Not Allowed", "text/plain", "POST only\n");
            return false;
        }
        if (path != "/webrtc/offer") {
            SendResponse(fd, 404, "Not Found", "text/plain", "unknown path\n");
            return false;
        }

        // 3. Content-Length
        std::string headers = req.substr(0, header_end);
        size_t cl = FindContentLength(headers);
        if (cl == 0) {
            SendResponse(fd, 411, "Length Required", "text/plain", "need Content-Length\n");
            return false;
        }
        if (cl > kMaxBodyBytes) {
            SendResponse(fd, 413, "Payload Too Large", "text/plain", "body too big\n");
            return false;
        }

        // 4. 续读 body 到 cl 字节（首次 recv 可能已带部分 body）
        std::string body = req.substr(header_end + 4);
        if (body.size() < cl) {
            size_t need = cl - body.size();
            std::string rest(need, '\0');
            ssize_t got = RecvExact(fd, &rest[0], need);
            if (got <= 0 || static_cast<size_t>(got) < need) {
                SendResponse(fd, 400, "Bad Request", "text/plain", "incomplete body\n");
                return false;
            }
            body.append(rest, 0, static_cast<size_t>(got));
        } else if (body.size() > cl) {
            body.resize(cl);
        }

        // 5. 调业务 handler 协商
        std::string answer;
        int hr = handler_(body, &answer);
        if (hr != 0) {
            SendResponse(fd, 500, "Internal Error", "text/plain",
                         "webrtc negotiation failed\n");
            return false;
        }
        SendResponse(fd, 200, "OK", "application/sdp", answer);
        return true;
    }

} // namespace remote_stream