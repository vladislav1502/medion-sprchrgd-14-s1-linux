#!/usr/bin/bash
# Extract board-specific Qualcomm X1E80100 kernel firmware (/usr/lib/firmware/...)
# AND Hexagon CDSP FastRPC unsigned-PD shell runtime (/usr/lib/dsp/cdsp/...)
# locally from either:
#   a) the laptop's mounted Windows partition (Windows/System32/DriverStore/FileRepository), or
#   b) an unpacked MEDION Windows driver archive directory passed as $1.
set -euo pipefail

if [[ $EUID -ne 0 ]]; then
    echo "Please run as root: sudo bash $0 [/path/to/windows-mount-or-unpacked-driver-dir]" >&2
    exit 1
fi

SRC_ROOT="${1:-}"
if [[ -z "$SRC_ROOT" ]]; then
    for cand in /run/media/*/* /mnt/*; do
        if [[ -d "$cand/Windows/System32/DriverStore/FileRepository" ]]; then
            SRC_ROOT="$cand/Windows/System32/DriverStore/FileRepository"
            break
        fi
    done
elif [[ -d "$SRC_ROOT/Windows/System32/DriverStore/FileRepository" ]]; then
    SRC_ROOT="$SRC_ROOT/Windows/System32/DriverStore/FileRepository"
fi

if [[ -z "$SRC_ROOT" || ! -d "$SRC_ROOT" ]]; then
    echo "No mounted Windows DriverStore or unpacked driver directory found." >&2
    echo "Usage: mount your Windows partition (or unpack the official MEDION Windows driver archive) and run:" >&2
    echo "  sudo bash $0 /mnt/windows" >&2
    exit 1
fi

FW_DST="/usr/lib/firmware/qcom/x1e80100/Medion/sprchrgd-14-s1"
DSP_DST="/usr/lib/dsp/cdsp"
install -d -m 0755 "$FW_DST" "$DSP_DST"

copy_first() {
    local dst_dir="$1" pattern="$2" out="$3"
    local found
    found=$(find "$SRC_ROOT" -iname "$pattern" -print -quit)
    if [[ -n "$found" ]]; then
        install -m 0644 "$found" "$dst_dir/$out"
        echo "OK: $dst_dir/$out <- $found"
    else
        echo "WARNING: $pattern not found under $SRC_ROOT" >&2
    fi
}

echo "=== 1. Extracting board-signed kernel firmware into $FW_DST ==="
# Hexagon V73 CDSP / HTP NPU
copy_first "$FW_DST" "qccdsp8380.mbn"   "qccdsp8380.mbn"
copy_first "$FW_DST" "cdsp_dtbs.elf"    "cdsp_dtbs.elf"
copy_first "$FW_DST" "cdspr.jsn"        "cdspr.jsn"

# ADSP AudioReach & PMIC Battery Manager
copy_first "$FW_DST" "qcadsp8380.mbn"   "qcadsp8380.mbn"
copy_first "$FW_DST" "adsp_dtbs.elf"    "adsp_dtbs.elf"
copy_first "$FW_DST" "adspr.jsn"        "adspr.jsn"
copy_first "$FW_DST" "adsps.jsn"        "adsps.jsn"
copy_first "$FW_DST" "adspua.jsn"       "adspua.jsn"
copy_first "$FW_DST" "battmgr.jsn"      "battmgr.jsn"

# Adreno X1-85 GPU Zap Shader & Iris V4L2 Video Decoder
copy_first "$FW_DST" "qcdxkmsuc8380.mbn" "qcdxkmsuc8380.mbn"
copy_first "$FW_DST" "qcvss8380.mbn"     "qcvss8380.mbn"
copy_first "$FW_DST" "qcav1e8380.mbn"    "qcav1e8380.mbn"

echo "=== 2. Extracting FastRPC CDSP shell & Hexagon C++ runtime into $DSP_DST ==="
copy_first "$DSP_DST" "fastrpc_shell_3"          "fastrpc_shell_3"
copy_first "$DSP_DST" "fastrpc_shell_unsigned_3" "fastrpc_shell_unsigned_3"
copy_first "$DSP_DST" "libc++.so.1"              "libc++.so.1"
copy_first "$DSP_DST" "libc++abi.so.1"           "libc++abi.so.1"
copy_first "$DSP_DST" "version.so"               "version.so"

echo "Done: Firmware installed in $FW_DST and DSP runtime installed in $DSP_DST"
