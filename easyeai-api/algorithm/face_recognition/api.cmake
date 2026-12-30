include(${CMAKE_CURRENT_LIST_DIR}/../../env.cmake)

# static Library paths
set(FACE_RECOGNITION_LIBS_DIRS
    ${CMAKE_CURRENT_LIST_DIR}/${CMAKE_BOARDSYS}
    ${CMAKE_CURRENT_LIST_DIR}/../image_utils/${CMAKE_BOARDSYS}
)

# headfile path
set(FACE_RECOGNITION_INCLUDE_DIRS
    ${CMAKE_CURRENT_LIST_DIR}
    ${CMAKE_CURRENT_LIST_DIR}/../image_utils
)

# c/c++ flags
set(FACE_RECOGNITION_LIBS
    face_recognition
    image_utils
    rknnmrt
    pthread
    rga
)
