ifndef LGE_VEE3_WLAN_LOADER_INCLUDED
LGE_VEE3_WLAN_LOADER_INCLUDED := true
LOCAL_PATH := $(call my-dir)
include $(CLEAR_VARS)
LOCAL_MODULE := lge-wlan-loader
LOCAL_MODULE_TAGS := optional
LOCAL_MULTILIB := 32
LOCAL_SRC_FILES := wlan_loader.c
LOCAL_SHARED_LIBRARIES := libcutils liblog
LOCAL_CFLAGS := -Wall -Wextra -Werror
include $(BUILD_EXECUTABLE)
endif
