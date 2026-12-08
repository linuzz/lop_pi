# Toolchain do OpenCPN Android arm64-v8a, API 21.
# O NDK entra por NDK_HOME; na falta dele, /opt/android/ndk.
# O wxQt estático e o libgorp.so da API 1.18 vêm de bdbcat/OCPNAndroidCommon.

set(CMAKE_SYSTEM_NAME Android)
set(CMAKE_SYSTEM_VERSION 21)
set(CMAKE_ANDROID_ARCH_ABI arm64-v8a)
set(CMAKE_ANDROID_STL_TYPE c++_shared)

if(DEFINED ENV{NDK_HOME} AND NOT "$ENV{NDK_HOME}" STREQUAL "")
  set(CMAKE_ANDROID_NDK "$ENV{NDK_HOME}")
else()
  set(CMAKE_ANDROID_NDK /opt/android/ndk)
endif()
