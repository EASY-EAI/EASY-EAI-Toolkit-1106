cmake_minimum_required(VERSION 3.10.2)

STRING(REGEX REPLACE ".*/(.*)" "\\1" CURRENT_FOLDER ${CMAKE_CURRENT_SOURCE_DIR})
MESSAGE("current project: " ${CURRENT_FOLDER})

set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_CROSSCOMPILING TRUE)
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

cmake_host_system_information(RESULT arch_value QUERY OS_PLATFORM)
message(STATUS "architecture: " ${arch_value})

if((NOT "${arch_value}" STREQUAL "armv7l") AND (NOT "${arch_value}" STREQUAL "aarch64"))
    if(EXISTS "$ENV{HOME}/configs/cross.cmake")
        include($ENV{HOME}/configs/cross.cmake)
    else()
        include(${CMAKE_CURRENT_LIST_DIR}/../../easyeai-api/cross.cmake)
    endif()
endif()

#若要使用${CMAKE_SYSROOT}变量，project必须要在set(CMAKE_TOOLCHAIN_FILE "${HOST_DIR}/share/buildroot/toolchainfile.cmake")后面设置
project(${CURRENT_FOLDER})
add_definitions(-Wall -Wpointer-arith)
# use c++ 11
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -std=gnu11 -fPIC -Wall -Wextra -Wformat=2 -mfpu=neon -mfloat-abi=hard -ffunction-sections -fdata-sections")
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -std=c++11 -fPIC -Wall")
add_definitions(-D_POSIX_C_SOURCE=200809L)

set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -Wl,--gc-sections")
set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -Wl,--as-needed")
set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -Wl,-rpath-link,${CMAKE_SYSROOT}/usr/lib:${CMAKE_SYSROOT}/lib")

# ======================== easyeai_api =========================
set(toolkit_root ${CMAKE_CURRENT_SOURCE_DIR}/../../easyeai-api)
set(algorithm_root ${toolkit_root}/algorithm)
set(common_root    ${toolkit_root}/common)

include (${common_root}/system_opt/api.cmake)
include (${common_root}/log_manager/api.cmake)
## api头文件路径
set(api_inc
    ${SYSOPT_INCLUDE_DIRS}
    ${LOGMANAGER_INCLUDE_DIRS}
    )
## api源文件路径
file(GLOB api_srcs
    ${SYSOPT_SOURCE_DIRS}
    )
## api静态库文件路径
link_directories(
    ${LOGMANAGER_LIBS_DIRS}
)
## api所依赖的库参数
set(sysLib_list
    #${LOGMANAGER_LIBS}
    #${SYSOPT_LIBS}
    )
# ======================== easyeai_api =========================

# ========================== custom ============================
# solution project
## 通过CMake的Find模块或库提供的Config文件查找第三方库
#find_package(OpenCV REQUIRED)

## 通过PkgConfig读取目标sysroot中的.pc文件
## .pc搜索目录由PKG_CONFIG_LIBDIR配置
## 用法：
## find_package(PkgConfig)
## pkg_search_module(<prefix> REQUIRED [xxxx])
## pkg_search_module(<prefix1> REQUIRED [xxxx])
## pkg_search_module(<prefix2> REQUIRED [xxxx] [xxxxxxxxxxx])
## 备注：
##   <prefix>_FOUND：如果找到模块，此变量为1
##   <prefix>_LIBRARIES：模块的链接库名称（不包含-l）
##   <prefix>_LINK_LIBRARIES：模块的链接库名称（包含绝对路径）
##   <prefix>_LIBRARY_DIRS：模块的链接库路径（不包含-L）
##   <prefix>_INCLUDE_DIRS：模块的头文件路径（不包含-I）
##   <prefix>_LDFLAGS：链接flags
##   <prefix>_LDFLAGS_OTHER：额外的链接flags
##   <prefix>_CFLAGS：所有的编译器cflags
##   <prefix>_CFLAGS_OTHER：其他的编译器cflags
## pkg_check_modules 和 pkg_search_module 的异/同：
##   同：功能都是相同的，而且都能搜索多个模块，如：pkg_check_modules(AAAAA REQUIRED libxml-2.0 libxml2 libxml>=2)
##   异：
##       pkg_check_modules: 必须所有模块都存在，才能生效
##       pkg_search_module: 只要第一个模块存在，就能生效

# find_package(PkgConfig)
# pkg_check_modules(GTK3 REQUIRED gtk+-3.0)
## pkg_search_module(GST1.0 REQUIRED gstreamer-1.0)
## pkg_check_modules(GST1.0_VIDEO REQUIRED gstreamer-video-1.0)

# 使用sysroot中可重定位的.pc文件，避免查到主机库或重复添加sysroot前缀。
set(PKG_CONFIG_USE_CMAKE_PREFIX_PATH FALSE)
set(ENV{PKG_CONFIG_PATH} "")
set(ENV{PKG_CONFIG_LIBDIR} "${CMAKE_SYSROOT}/usr/lib/pkgconfig:${CMAKE_SYSROOT}/usr/share/pkgconfig:${CMAKE_SYSROOT}/lib/pkgconfig")
set(ENV{PKG_CONFIG_SYSROOT_DIR} "")
find_package(PkgConfig REQUIRED)
pkg_check_modules(LVGL REQUIRED lvgl)
add_compile_options(${LVGL_CFLAGS_OTHER})

# -I
set(custom_inc
    ./src
    ./commonApi
    ${LVGL_INCLUDE_DIRS}
    #${OpenCV_INCLUDE_DIRS}
    #${GTK3_INCLUDE_DIRS}
    #${GST1.0_INCLUDE_DIRS}
    #${GST1.0_VIDEO_INCLUDE_DIRS}
    ${PROJECT_SOURCE_DIR}/include
)
# -L
link_directories(
    ${LVGL_LIBRARY_DIRS}
    ${CMAKE_SYSROOT}/lib
    #${PROJECT_SOURCE_DIR}/libs
)
# -l
set(custom_libs
    ${LVGL_LIBRARIES}
    #${OpenCV_LIBS}
    #${GTK3_LIBRARIES}
    #${GST1.0_LIBRARIES}
    #${GST1.0_VIDEO_LIBRARIES}
)
# source code
aux_source_directory(./src dir_srcs)
aux_source_directory(./commonApi dir_srcs)
# ========================== custom ============================


#--------------------------
# execute file
#--------------------------
add_executable(${CURRENT_FOLDER} ${dir_srcs} ${api_srcs})   #-o
target_include_directories(${CURRENT_FOLDER} PRIVATE ${custom_inc} ${api_inc})
target_link_libraries(${CURRENT_FOLDER} ${custom_libs} ${sysLib_list})

