#!/system/bin/sh
# SPDX-License-Identifier: GPL-2.0
uname -r
getprop init.svc.fpsgo
grep -E '^(cpufreq_sugov_ext|scheduler|mtk_core_ctl|mtk_perf_ioctl|mtk_fpsgo|fpsgo|kernelsu) ' /proc/modules
ls /proc/perfmgr
for f in /sys/devices/system/cpu/cpufreq/policy*/scaling_governor \
 /sys/devices/system/cpu/cpufreq/policy*/sugov_ext/*rate_limit_us \
 /sys/devices/system/cpu/cpu*/core_ctl/* /sys/module/scheduler/parameters/* \
 /sys/kernel/fpsgo/common/fpsgo_enable /sys/kernel/fpsgo/composer/fpsgo_control \
 /sys/kernel/fpsgo/composer/control_hwui /sys/kernel/fpsgo/composer/is_fpsgo_boosting \
 /sys/module/fpsgo/parameters/{frames,edges,power_frames,predictions}; do
 printf '%s = ' "$f"
 cat "$f"
done
