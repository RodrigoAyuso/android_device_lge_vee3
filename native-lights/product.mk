# Inherited only from device/lge/vee3/device.mk.
ifeq ($(TARGET_BUILD_VARIANT),userdebug)
PRODUCT_PACKAGES += lights.vee3
PRODUCT_PROPERTY_OVERRIDES += ro.hardware.lights=vee3
PRODUCT_COPY_FILES += \
    device/lge/vee3/native-lights/init.vee3-lights.rc:system/etc/init/init.vee3-lights.rc
endif

# Vee3 RGB/battery capabilities belong to LineageSDK, not framework-res.
ifeq ($(TARGET_BUILD_VARIANT),userdebug)
DEVICE_PACKAGE_OVERLAYS := device/lge/vee3/native-lights/overlay $(filter-out device/lge/vee3/native-lights/overlay,$(DEVICE_PACKAGE_OVERLAYS))
endif
