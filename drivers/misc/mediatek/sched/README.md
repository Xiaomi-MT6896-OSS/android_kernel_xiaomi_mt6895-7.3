# Xaga 7.3 frame scheduling

cpufreq_sugov_ext.ko registers a separate fast-switch governor for MT6895.
It uses per-policy tunables, PELT, utilization estimates, I/O wait boost and
uclamp. The stock kernel only recognizes schedutil for EAS. Selecting
sugov_ext loses EAS eligibility. Switch back to schedutil to restore it.
Its initial up/down delays are 1000/2000 microseconds.
The vendor PowerHAL can change them through the per-policy sugov_ext group.
The original schedutil governor remains selectable. The Xaga implementation
does not use Chagall private SRAM tables, DSU control, VIP or FLT.

Load mtk_perf_ioctl and the other FPSGO dependencies before mtk_fpsgo,
then cpufreq_sugov_ext, then scheduler, then mtk_core_ctl. Android init separately loads fpsgo.ko.
The composer defaults fpsgo_control and control_hwui to 1 for this build.
PowerHAL can still override them. scheduler.ko subscribes to FPSGO boost
transitions and assists idle placement of uclamped fair tasks. Its restricted
Android hook is resident. Setting /sys/module/scheduler/parameters/enabled
to 0 suppresses its wakeup overrides.

Core control samples runnable demand and PELT utilization every 50 ms while
awake. It expands immediately and reduces the preferred count one at a time
after 250 ms of sustained lower demand. The per-domain core_ctl groups are on
cpu0, cpu4 and cpu7. active_cpus counts preferred CPUs, not CPU hotplug state.
Tasks can use other cores when needed. RT tasks and task CPU masks are preserved.

Run tests/check.sh on the build host. After boot, run tests/status.sh from
a root shell on the device. Record idle and active samples separately.
Load the three modules against the matching kernel and FPSGO ABI.
Select sugov_ext via scaling_governor on each policy after loading.
The scheduler hook pins the governor module until reboot.
No boot image changes are needed.
