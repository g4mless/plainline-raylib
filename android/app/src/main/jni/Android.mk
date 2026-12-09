# PlainLine - Android native build (ndk-build)
#
# raylib static lib + headers are produced by the CI workflow and copied to
#   jni/raylib/lib/<abi>/libraylib.a
#   jni/raylib/include/*.h
# The game source is copied from the repo root into jni/main.c before building.

LOCAL_PATH := $(call my-dir)

# --- Prebuilt raylib (static) ---
include $(CLEAR_VARS)
LOCAL_MODULE := raylib
LOCAL_SRC_FILES := raylib/lib/$(TARGET_ARCH_ABI)/libraylib.a
LOCAL_EXPORT_C_INCLUDES := $(LOCAL_PATH)/raylib/include
include $(PREBUILT_STATIC_LIBRARY)

# --- Game native library: libmain.so ---
include $(CLEAR_VARS)
LOCAL_MODULE := main
LOCAL_SRC_FILES := main.c
LOCAL_C_INCLUDES := $(LOCAL_PATH)/raylib/include
LOCAL_CFLAGS := -std=c99 -O2 -Wall -Wextra
LOCAL_STATIC_LIBRARIES := raylib
# Pull in native_app_glue so ANativeActivity_onCreate is linked.
LOCAL_WHOLE_STATIC_LIBRARIES := native_app_glue
LOCAL_LDLIBS := -llog -landroid -lEGL -lGLESv2 -lOpenSLES -lm -ldl
include $(BUILD_SHARED_LIBRARY)

$(call import-module,android/native_app_glue)
