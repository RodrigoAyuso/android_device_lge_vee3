# Select the working CAD audio HAL for the Oreo userdebug product.
VEE3_NATIVE_AUDIO_ENABLED := true
ifeq ($(TARGET_BUILD_VARIANT),userdebug)
ifeq ($(VEE3_NATIVE_AUDIO_ENABLED),true)
PRODUCT_PACKAGES += audio.primary.lge_msm7x27a
PRODUCT_PROPERTY_OVERRIDES += ro.hardware.audio.primary=lge_msm7x27a
endif
endif
