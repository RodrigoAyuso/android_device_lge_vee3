ifeq ($(TARGET_DEVICE),vee3)
ifndef VEE3_RIL_COMPAT_MODULE_INCLUDED
VEE3_RIL_COMPAT_MODULE_INCLUDED := true
LOCAL_PATH := $(call my-dir)
include $(CLEAR_VARS)
LOCAL_MODULE := libril_vee3_compat
LOCAL_MODULE_TAGS := optional
LOCAL_SRC_FILES := ril_compat.cpp
LOCAL_C_INCLUDES := hardware/ril/include
LOCAL_CFLAGS := -DRIL_SHLIB
LOCAL_CLANG := true
LOCAL_SHARED_LIBRARIES := libdl liblog libcutils
include $(BUILD_SHARED_LIBRARY)
endif
endif
