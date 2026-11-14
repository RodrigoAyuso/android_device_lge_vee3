# Inherited only by device/lge/vee3/device.mk. TARGET_DEVICE may still be empty
# during product inheritance, so do not guard this fragment with that variable.
PRODUCT_PACKAGES += libril_vee3_compat
PRODUCT_COPY_FILES += \
    device/lge/vee3/radio-compat/init.vee3-ril-compat.rc:system/etc/init/init.vee3-ril-compat.rc
