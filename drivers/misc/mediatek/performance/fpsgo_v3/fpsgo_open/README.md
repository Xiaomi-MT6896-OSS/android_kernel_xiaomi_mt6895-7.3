# FPSGO Open for Xaga 7.3

This experimental GPL-2.0 provider builds as fpsgo.ko alongside mtk_fpsgo.ko.
It uses the FPSGO trace record format from fbt/include/xgf.h. No shipped XGF
objects are linked. Use fpsgo.ko, mtk_fpsgo.ko and touch_boost.ko from the same build. The provider requires
xgf_register_provider from the updated mtk_fpsgo. Android's init.mt6895.rc
already loads fpsgo.ko on boot. Do not add a second load or mix providers.

## Build and test

From the configured kernel tree with the Xaga 7.3 config and MTK_FPSGO_V3=m

    make ARCH=arm64 LLVM=1 O=out -j20 'KO_CODE_PATH=$(src)' modules
    CC=clang drivers/misc/mediatek/performance/fpsgo_v3/fpsgo_open/tests/replay.sh

The host replay compiles the estimator with synthetic scheduler records and
mock task lookups under ASan and UBSan. It does not exercise kernel tracepoints,
concurrent writers, module lifetime or Android userspace.

## Algorithm and scope

For each render TID and buffer, follow a single chain of same-process wakeups
backwards through the current frame. Count nonoverlapping scheduled intervals,
track dequeue and enqueue overlap, and fall back to the change in render-thread
CPU time when larger. Apply the FPSGO EMA dividend in tenths. Include validated
SPID and MAGT hints. The limits are 4096 records and 16 hops per frame, with
64 history slots. First frames use at most 16.67 ms of history. Missing records,
interrupts and concurrent writes can bias estimates. This version does not
implement adaptive EMA2, multi-frame dependency retention, the proprietary target-time RL or the proprietary FSTB extensions.

## Device validation

Check the following as root before and after interacting with a rendering app

    cat /sys/kernel/fpsgo/common/fpsgo_enable
    cat /sys/module/fpsgo/parameters/{frames,edges,fallbacks}
    cat /sys/kernel/fpsgo/xgf/xgf_runtime
    dmesg | grep -Ei 'fpsgo|xgf|CFI failure|Unknown symbol'

Frames counts accepted estimates, edges counts same-process wakeup hops,
and fallbacks counts frames where the task runtime delta exceeded traced time.
Trace registration follows the FPSGO boost transition. An idle display may
produce no events. The provider is resident until reboot. Restore the previous
matched vendor_dlkm image to revert. No performance gain is established yet.


## Open power and touch policies

Run tests/control.sh for a synthetic integration test in addition to tests/replay.sh.
The provider enables both FBT switches at initialization. The existing per-PID
overrides still apply. To disable either policy as root, write 0 to the
corresponding node under /sys/kernel/fpsgo/fbt (powerRL_enable or rl_l2q_enable).
These settings are volatile.

Power uses three capacity ceilings, by default 100, 90 and 80 percent.
During discharge it samples battery current and voltage at most every 200 ms
and scores actions over half-second windows using normalized charge per frame.
This is a whole-device proxy; it cannot isolate CPU energy. It backs off on
missed deadlines, high demand or touch. Rescue ceilings and stricter app
limits are preserved. It does not change voltage, thermal or charging controls.

The touch path retains the latest multitouch BTN_TOUCH down timestamp only.
It correlates a subsequent UI/render wakeup and predicts the time to queue
from elapsed time plus a smoothed dequeue-to-queue duration. A half-frame
prior is used before observations exist. Concurrent apps can produce false
matches. This is not a display or touch-to-photon measurement.

Inspect /sys/module/fpsgo/parameters/ as root. power_frames and capped_frames
count eligible callbacks and limited frames. last_cap is the last suggested
ceiling. predictions and observations count matches and completed pairs.
predicted_us and observed_us are latest values and may come from different
frames. For paired mean absolute error use the change in total_abs_error_us
divided by the change in observations when the latter is positive.
No live battery saving or latency reduction has been established.
