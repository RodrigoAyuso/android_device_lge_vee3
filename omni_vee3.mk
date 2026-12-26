# TWRP (OmniROM) product for the LG Optimus L3 II family.
$(call inherit-product, vendor/omni/config/common.mk)
$(call inherit-product, device/lge/vee3/full_vee3.mk)
PRODUCT_NAME := omni_vee3
PRODUCT_RELEASE_NAME := L3II

# vendor/omni/charger has no ldpi assets and fails to parse with device.mk's
# "ldpi". Must stay after the inherits to override it. The TWRP GUI is not
# affected: it uses TW_CUSTOM_THEME (msm7x27a-common/recovery/twrp.mk).
PRODUCT_AAPT_PREF_CONFIG := 480dpi

# FunctionFS in the 3.4 kernel has no AIO support. Without this, Android 9's
# adbd fails every transfer and the device stays "offline".
PRODUCT_DEFAULT_PROPERTY_OVERRIDES += sys.usb.ffs.aio_compat=1
