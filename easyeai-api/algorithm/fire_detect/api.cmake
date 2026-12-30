include(${CMAKE_CURRENT_LIST_DIR}/../../env.cmake)

set(FIREDETECT_LIBS_DIRS
    ${CMAKE_CURRENT_LIST_DIR}/${CMAKE_BOARDSYS}
    ${CMAKE_CURRENT_LIST_DIR}/../image_utils/${CMAKE_BOARDSYS}
)

set(FIREDETECT_INCLUDE_DIRS
    ${CMAKE_CURRENT_LIST_DIR}
    ${CMAKE_CURRENT_LIST_DIR}/../image_utils
)

set(FIREDETECT_LIBS
    fire_detect
    image_utils
    rknnmrt
    pthread
    rga
)