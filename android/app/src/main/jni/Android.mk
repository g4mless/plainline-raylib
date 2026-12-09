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
LOCAL_SRC_FILES := main.c menu.c songselect.c
LOCAL_C_INCLUDES := $(LOCAL_PATH)/raylib/include
LOCAL_CFLAGS := -std=c99 -O2 -Wall -Wextra
# raylib + NativeActivity glue (module name from NDK is "android_native_app_glue";
# it also exports -u ANativeActivity_onCreate so the glue object gets linked).
LOCAL_STATIC_LIBRARIES := raylib android_native_app_glue
LOCAL_LDFLAGS := -Wl,--wrap=fopen
LOCAL_LDLIBS := -llog -landroid -lEGL -lGLESv2 -lOpenSLES -lm -ldl
include $(BUILD_SHARED_LIBRARY)

$(call import-module,android/native_app_glue)
