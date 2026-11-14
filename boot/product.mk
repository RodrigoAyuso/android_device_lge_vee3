# Vee3: request the native boot animation in post-fs, before normal core startup.
ifeq ($(TARGET_BUILD_VARIANT),userdebug)
PRODUCT_COPY_FILES += \
    device/lge/vee3/boot/init.vee3.bootanimation-early.rc:system/etc/init/init.vee3.bootanimation-early.rc
endif

# Normal e2fsck checks for Vee3; dirty/error filesystems still get checked.
# Other products keep the init rule's original -fy default.
ifeq ($(TARGET_BUILD_VARIANT),userdebug)
PRODUCT_DEFAULT_PROPERTY_OVERRIDES += ro.lge.boot.fsck_flags=-y
endif

# Vee3 userdebug: compile SystemUI methods on the host, preserving raw DEX fallback.
ifeq ($(TARGET_BUILD_VARIANT),userdebug)
PRODUCT_DEXPREOPT_SPEED_APPS += SystemUI
endif

# Vee3 single-core ART experiment, using Oreo's native product option.
# Rebuild and install the complete ROM: libart and every OAT must agree.
ifeq ($(TARGET_BUILD_VARIANT),userdebug)
ifneq ($(filter cm_vee3 lineage_vee3,$(TARGET_PRODUCT)),)
PRODUCT_ART_USE_READ_BARRIER := false
PRODUCT_PROPERTY_OVERRIDES += ro.lge.art.profile=vee3-cms-v1
endif
endif

# Vee3 v7: host preopt and an early graphics request on the existing services.
ifeq ($(TARGET_BUILD_VARIANT),userdebug)
PRODUCT_DEXPREOPT_SPEED_APPS += Settings Trebuchet
# This property must be in the ramdisk: post-fs is queued before build.prop loads.
PRODUCT_DEFAULT_PROPERTY_OVERRIDES += ro.lge.boot.graphics_early=1
PRODUCT_PROPERTY_OVERRIDES += ro.lge.boot.profile=host-preopt-v7
endif
