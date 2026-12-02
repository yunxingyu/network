#!/bin/bash
# 去掉 Zego SDK 对 ALSA 符号版本（@ALSA_0.9 / @ALSA_0.9.0rc4）的依赖。
#
# 背景：官方 libZegoExpressEngine.so 是在带符号版本的 libasound（Debian/Buildroot）上链接的，
# 而 mr527(OpenWrt) rootfs 的 libasound 没有符号版本信息：
#   - 链接期：ld 报 undefined reference to `snd_pcm_open@ALSA_0.9`
#   - 运行期：ld.so 拒绝把带版本引用绑定到无版本符号（Inconsistency detected ... check_match）
# 把 .gnu.version 中相关符号的版本索引清为 global（文件仅变动对应字节，布局不变）后：
#   - mr527 无版本 libasound：按名字正常绑定（仅打印 no version information available 警告）
#   - rk3576/host 有版本 libasound：绑定默认版本，行为不变
#
# 用法（升级 Zego SDK 后重新执行并提交）：
#   ./tools/strip-alsa-symbol-versions.sh [libZegoExpressEngine.so]
# 依赖：patchelf（Ubuntu: apt install patchelf）
set -euo pipefail

SO="${1:-$(cd "$(dirname "$0")/.." && pwd)/lib/aarch64/libZegoExpressEngine.so}"
command -v patchelf >/dev/null || { echo "patchelf not found"; exit 1; }

symbols=$(readelf --dyn-syms -W "$SO" | awk '/ALSA_/ {sub(/@.*/, "", $8); print $8}' | sort -u)
if [ -z "$symbols" ]; then
    echo "no ALSA versioned symbols in $SO"
    exit 0
fi

for s in $symbols; do
    patchelf --clear-symbol-version "$s" "$SO"
done

remain=$(readelf --dyn-syms -W "$SO" | grep -c 'ALSA_' || true)
echo "cleared $(echo "$symbols" | wc -l) symbols, $remain versioned refs remain"
[ "$remain" -eq 0 ]
