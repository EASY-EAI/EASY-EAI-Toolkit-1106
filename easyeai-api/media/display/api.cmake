# Pro版窗口管理和RGA合成
set(DISPLAY_PRO_SOURCE_DIRS
    ${CMAKE_CURRENT_LIST_DIR}/src/display_pro.c
    ${CMAKE_CURRENT_LIST_DIR}/src/display_pro_win.c
    )

# 普通内存接口与Pro版共用主图层
set(DISPLAY_SOURCE_DIRS
    ${CMAKE_CURRENT_LIST_DIR}/src/display_primary.c
    ${CMAKE_CURRENT_LIST_DIR}/../rga/rga_wrapper.c
    ${DISPLAY_PRO_SOURCE_DIRS}
    )

# 头文件
set(DISPLAY_INCLUDE_DIRS
    ${CMAKE_CURRENT_LIST_DIR}
    ${CMAKE_CURRENT_LIST_DIR}/../rga
    ${CMAKE_SYSROOT}/usr/include/libdrm
    )

# 依赖库
set(DISPLAY_LIBS
    drm
    rga
    pthread
    )
