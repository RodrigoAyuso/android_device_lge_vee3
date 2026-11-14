# HIDL registration and hardware backends for the Vee3 userdebug port.
ifeq ($(TARGET_PRODUCT):$(TARGET_BUILD_VARIANT),lineage_vee3:userdebug)
ifndef LGE_VEE3_CONNECTIVITY_PRODUCT_INCLUDED
LGE_VEE3_CONNECTIVITY_PRODUCT_INCLUDED := true
PRODUCT_PACKAGES += \
    libbt-vendor \
    android.hardware.bluetooth@1.0-impl \
    android.hardware.bluetooth@1.0-service \
    wpa_supplicant \
    wificond \
    rild \
    android.hardware.media.omx@1.0-service \
    lge-wlan-loader \
    audio.primary.lge_msm7x27a

PRODUCT_PROPERTY_OVERRIDES += \
    wifi.interface=wlan0 \
    rild.libpath=/system/lib/libril-qc-qmi-1.so

PRODUCT_COPY_FILES += \
    device/lge/vee3/connectivity/init.vee3-connectivity.rc:system/etc/init/init.vee3-connectivity.rc \
    device/lge/vee3/connectivity/wpa_supplicant.conf:vendor/etc/wifi/wpa_supplicant.conf

$(call inherit-product, device/lge/vee3/audio.mk)
endif
endif
