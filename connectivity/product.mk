# HIDL registration and hardware backends for the Vee3 userdebug port.
ifeq ($(TARGET_PRODUCT):$(TARGET_BUILD_VARIANT),lineage_vee3:userdebug)
ifndef LGE_VEE3_CONNECTIVITY_PRODUCT_INCLUDED
LGE_VEE3_CONNECTIVITY_PRODUCT_INCLUDED := true
PRODUCT_PACKAGES += \
    libbt-vendor \
    android.hardware.bluetooth@1.0-impl \
    android.hardware.bluetooth@1.0-service \
    rild

# The common radio product selects the legacy adapter.

# Supplicant configuration and init are selected by the common tree.

endif
endif
