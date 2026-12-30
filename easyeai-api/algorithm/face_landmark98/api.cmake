include(${CMAKE_CURRENT_LIST_DIR}/../../env.cmake)

# static Library paths
set(FACE_LANDMARK98_LIBS_DIRS
    ${CMAKE_CURRENT_LIST_DIR}/${CMAKE_BOARDSYS}
    ${CMAKE_CURRENT_LIST_DIR}/../image_utils/${CMAKE_BOARDSYS}
)

# headfile path
set(FACE_LANDMARK98_INCLUDE_DIRS
    ${CMAKE_CURRENT_LIST_DIR}
    ${CMAKE_CURRENT_LIST_DIR}/../image_utils
)

# c/c++ flags
set(FACE_LANDMARK98_LIBS
    face_landmark98
    image_utils
    rknnmrt
    pthread
    rga
)
