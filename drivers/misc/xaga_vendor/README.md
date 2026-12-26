# Xaga HyperOS 7.3 vendor modules

These external modules target the MT6895 xaga ROM with the early-loaded
e952658b7 display driver. The newer in-tree DRM stack has different callbacks.
Use the existing device-compatible mediatek-drm.ko when building. The script
checks the two legacy symbol versions before running modpost.

## Build

Start with a configured and built ARM64 7.3 tree in out/, including Module.symvers,
the module signing key and certificate, LLVM and kmod. From the kernel root run

    drivers/misc/xaga_vendor/build.sh /path/to/extracted/vendor_dlkm/lib/modules

The first output line gives the temporary build directory. Its signed/
subdirectory contains four modules. Keep signing keys private.

## Install into a copy of the matching vendor_dlkm filesystem

1. Replace gps_drv.ko with gps_drv_dl_v050.ko. This builds the existing
   MediaTek GPS driver with the name requested by ro.vendor.gps.chrdev.
   Keep only one copy of the driver.
2. Add sla.ko, msync2_dms.ko and msync2_frd.ko to lib/modules. Keep the
   existing modules.load. Xaga init loads SLA at post-fs-data, DMS before
   FRD at boot, and GPS when connectivity is ready. FRD requires mtk_fpsgo.
3. Update the staging modules.order with the GPS rename and three additions.
   Run depmod against the full staged set with the matching modules.builtin
   and modules.builtin.modinfo. Copy modules.alias and modules.softdep and
   prefix each path in modules.dep with /vendor_dlkm/lib/modules/.
4. Rebuild EROFS with the original file contexts and owner IDs. Regenerate
   the vendor_dlkm AVB hashtree using the original partition size and AVB
   settings. Verify AVB and compare the extracted filesystem with the staging
   directory. Leave boot and vendor_boot unchanged.

## Runtime checks

Check /sys/module/<name>/initstate, /dev/gpsdl0, /dev/gpsdl1 and
/proc/sla/config. SLA reports IPv4 traffic and VoIP endpoints to slad.
Collection stays disabled until requested. MSync2 splits multi-TE selection
and delayed descent (DMS) from FPSGO frame-rate decisions (FRD). Both modules
stay resident because the callbacks have no synchronized unregister path.
Loading alone does not establish a satellite fix or panel refresh behavior.
