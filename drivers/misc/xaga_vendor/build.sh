#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0
# Run from kernel root after building 7.3 in out/. Argument: original xaga module directory.
set -euo pipefail
base=$(realpath "${1:?supply the existing vendor_dlkm lib/modules directory}")
stage=$(mktemp -d "$PWD/out/xaga-vendor.XXXXXX")
echo "$stage"
mkdir "$stage/build" "$stage/signed"
cp drivers/misc/xaga_vendor/{Kbuild,*.c,*.h} "$stage/build/"
cp -a drivers/misc/mediatek/connectivity/gps "$stage/gps"
drm=drivers/gpu/drm/mediatek/mediatek_v2/mediatek-drm
/usr/sbin/modprobe --show-exports "$base/mediatek-drm.ko" |
 awk -v m="$drm" 'BEGIN{OFS="\t"}
 $2=="mtk_drm_get_target_fps_fp" && $1=="0x89a5008c" ||
 $2=="mtk_sync_multi_te_level_decision_fp" && $1=="0x4f0e28ab" {
 print $1,$2,m,"EXPORT_SYMBOL",""; n++} END {exit n!=2}' >"$stage/early.symvers"
make ARCH=arm64 LLVM=1 O=out M="$stage/gps" MODULE_NAME=gps_drv_dl_v050 -j12 modules
make ARCH=arm64 LLVM=1 O=out M="$stage/build" KBUILD_EXTRA_SYMBOLS="$stage/early.symvers" -j8 modules
for f in "$stage"/{build,gps}/*.ko; do
  m="$stage/signed/${f##*/}"
  llvm-strip --strip-debug "$f" -o "$m"
  out/scripts/sign-file sha256 out/certs/signing_key.pem out/certs/signing_key.x509 "$m"
done
