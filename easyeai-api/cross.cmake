## ============================================================================
## 交叉编译工具链默认配置（放在 easyeai-api 下，随 toolkit 一起分发）
##
## 优先级：~/configs/cross.cmake（构建机本地配置） > 本文件
## 开发者若本机工具链路径不同，只需在 ~/configs/cross.cmake 放一份覆盖即可。
## ============================================================================

## compiler
set(COMPLIER_PATH "/opt/rv1106_toolchain_uclib/arm-rockchip830-linux-uclibcgnueabihf/bin/")
set(CMAKE_C_COMPILER "${COMPLIER_PATH}/arm-rockchip830-linux-uclibcgnueabihf-gcc")
set(CMAKE_CXX_COMPILER "${COMPLIER_PATH}/arm-rockchip830-linux-uclibcgnueabihf-g++")

# rootfs
set(SYSROOT_PATH "/opt/rv1106_uclibc_sysroot/sysroot/")
set(CMAKE_SYSROOT ${SYSROOT_PATH})
set(CMAKE_FIND_ROOT_PATH ${SYSROOT_PATH})
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
