include(${CMAKE_CURRENT_LIST_DIR}/../../env.cmake)

# source code path
file(GLOB QRDECODE_SOURCE_DIRS
    ${CMAKE_CURRENT_LIST_DIR}/*.cpp
    )

# static Library paths
set(QRDECODE_LIBS_DIRS
    ${CMAKE_CURRENT_LIST_DIR}/${CMAKE_BOARDSYS}
    ${CMAKE_CURRENT_LIST_DIR}/../image_utils/${CMAKE_BOARDSYS}
    )

# headfile path
set(QRDECODE_INCLUDE_DIRS
    ${CMAKE_CURRENT_LIST_DIR}
    ${CMAKE_CURRENT_LIST_DIR}/../image_utils
    )

# c/c++ flags
set(QRDECODE_LIBS
    zbar
    iconv
    image_utils
    rga
    pthread
    stdc++
    )
