include(${CMAKE_CURRENT_LIST_DIR}/../../env.cmake)
#find_package(PkgConfig)
#pkg_search_module(GST1.0 REQUIRED gstreamer-1.0)
#pkg_check_modules(GST1.0_VIDEO REQUIRED gstreamer-video-1.0)

# static Library paths
file(GLOB LOGMANAGER_LIBS_DIRS
    ${CMAKE_CURRENT_LIST_DIR}/${CMAKE_BOARDSYS}
    )

# headfile path
set(LOGMANAGER_INCLUDE_DIRS
    ${CMAKE_CURRENT_LIST_DIR} 
    ${CMAKE_CURRENT_LIST_DIR}/include 
    ${CMAKE_CURRENT_LIST_DIR}/include_internal 
    )

# c/c++ flags
set(LOGMANAGER_LIBS 
    log_manager
    ini
    )
