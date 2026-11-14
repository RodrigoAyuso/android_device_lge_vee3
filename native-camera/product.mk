# HAL1 and the upstream Oreo HIDL bridge. No application/framework patches.
ifeq ($(TARGET_BUILD_VARIANT),userdebug)
PRODUCT_PACKAGES += \
    camera.msm7x27a \
    libmmcamera_interface2 \
    android.hardware.camera.provider@2.4-impl \
    android.hardware.camera.provider@2.4-service
endif
