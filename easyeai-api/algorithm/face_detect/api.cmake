include(${CMAKE_CURRENT_LIST_DIR}/../../env.cmake)

set(FACEDETECT_LIBS_DIRS
    ${CMAKE_CURRENT_LIST_DIR}/${CMAKE_BOARDSYS}
    ${CMAKE_CURRENT_LIST_DIR}/../image_utils/${CMAKE_BOARDSYS}
)

set(FACEDETECT_INCLUDE_DIRS
    ${CMAKE_CURRENT_LIST_DIR}
    ${CMAKE_CURRENT_LIST_DIR}/../image_utils
)

set(FACEDETECT_LIBS
    face_detect
    image_utils
    rknnmrt
    pthread
    rga
)