# Vee3-specific light HAL; the module name avoids collisions with the shared HAL.
ifndef VEE3_NATIVE_LIGHTS_INCLUDED
VEE3_NATIVE_LIGHTS_INCLUDED := true
ifeq ($(TARGET_DEVICE),vee3)
ifeq ($(TARGET_BUILD_VARIANT),userdebug)
LOCAL_PATH := $(call my-dir)
include $(CLEAR_VARS)
LOCAL_MODULE := lights.vee3
LOCAL_MODULE_RELATIVE_PATH := hw
LOCAL_MODULE_TAGS := optional
LOCAL_MULTILIB := 32
LOCAL_SRC_FILES := lights.c
LOCAL_SHARED_LIBRARIES := liblog
LOCAL_HEADER_LIBRARIES := libhardware_headers
LOCAL_CFLAGS := -Wall -Wextra -Werror
include $(BUILD_SHARED_LIBRARY)
endif
endif
endif
