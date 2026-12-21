LOCAL_PATH := $(call my-dir)
include $(CLEAR_VARS)
LOCAL_MODULE := vee3_fm_probe
LOCAL_MODULE_TAGS := optional
LOCAL_SRC_FILES := fm_probe.c
LOCAL_CFLAGS := -Wall -Wextra -Werror
# Use the device kernel's exported MSM audio ABI.
LOCAL_C_INCLUDES += $(TARGET_OUT_INTERMEDIATES)/KERNEL_OBJ/usr/include
LOCAL_ADDITIONAL_DEPENDENCIES := $(TARGET_OUT_INTERMEDIATES)/KERNEL_OBJ/usr
include $(BUILD_EXECUTABLE)
