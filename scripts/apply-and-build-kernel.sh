#!/usr/bin/bash
# Apply all 9 kernel patches to a clean Linux 7.4 (Fedora 7.4.0-59) source tree
# and compile the kernel, modules, DTB, and nm14_ec.ko standby driver.
set -euo pipefail

if [[ $# -lt 1 ]]; then
    echo "Aufruf: bash $0 /pfad/zu/linux-7.4-quellbaum [ausgabe-obj-ordner]" >&2
    exit 2
fi

REPO_ROOT="$(cd "$(dirname "$0")/.." && pwd)"
LINUX_SRC="$(cd "$1" && pwd)"
OBJ_DIR="${2:-$PWD/obj-medion-nm14qx4}"
SERIES_DIR="$REPO_ROOT/patches/full-against-fedora-7.4.0-59"

echo "=== 1. Wende 9 Themen-Patches auf $LINUX_SRC an ==="
while read -r pfile; do
    [[ -n "$pfile" ]] || continue
    echo "  -> $pfile"
    patch --forward --batch -p1 -d "$LINUX_SRC" -i "$SERIES_DIR/$pfile"
done < "$SERIES_DIR/series"

echo "=== 2. Bereite Kernel-Konfiguration vor ($OBJ_DIR) ==="
mkdir -p "$OBJ_DIR"
cp "$REPO_ROOT/configs-and-dtb/kernel-7.4.0-medion-nm14qx4.config" "$OBJ_DIR/.config"
make -C "$LINUX_SRC" O="$OBJ_DIR" ARCH=arm64 olddefconfig

echo "=== 3. Kompiliere Kernel, Module & Device-Tree ==="
JOBS="$(nproc)"
nice -n 10 make -C "$LINUX_SRC" O="$OBJ_DIR" ARCH=arm64 -j"$JOBS" \
    Image modules qcom/x1e80100-medion-sprchrgd-14-s1.dtb

echo "=== 4. Kompiliere Embedded-Controller-Modul (nm14_ec.ko) ==="
make -C "$LINUX_SRC" O="$OBJ_DIR" ARCH=arm64 M="$REPO_ROOT/ec-driver" modules

echo "=== FERTIG ==="
echo "Kernel-Image : $OBJ_DIR/arch/arm64/boot/Image"
echo "Device-Tree  : $OBJ_DIR/arch/arm64/boot/dts/qcom/x1e80100-medion-sprchrgd-14-s1.dtb"
echo "EC-Treiber   : $REPO_ROOT/ec-driver/nm14_ec.ko"
