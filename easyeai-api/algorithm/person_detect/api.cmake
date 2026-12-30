include(${CMAKE_CURRENT_LIST_DIR}/../../env.cmake)

# static Library paths
set(PERSON_DETECT_LIBS_DIRS
    ${CMAKE_CURRENT_LIST_DIR}/${CMAKE_BOARDSYS}
    ${CMAKE_CURRENT_LIST_DIR}/../image_utils/${CMAKE_BOARDSYS}
)

# headfile path
set(PERSON_DETECT_INCLUDE_DIRS
    ${CMAKE_CURRENT_LIST_DIR}
    ${CMAKE_CURRENT_LIST_DIR}/../image_utils
)

# c/c++ flags
set(PERSON_DETECT_LIBS
    person_detect
    image_utils
    rknnmrt
    pthread
    rga
)
