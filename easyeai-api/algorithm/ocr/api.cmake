include(${CMAKE_CURRENT_LIST_DIR}/../../env.cmake)

# static Library paths
set(OCR_LIBS_DIRS
    ${CMAKE_CURRENT_LIST_DIR}/${CMAKE_BOARDSYS}
    ${CMAKE_CURRENT_LIST_DIR}/../image_utils/${CMAKE_BOARDSYS}
)

# headfile path
set(OCR_INCLUDE_DIRS
    ${CMAKE_CURRENT_LIST_DIR}
    ${CMAKE_CURRENT_LIST_DIR}/../image_utils
)

# c/c++ flags
set(OCR_LIBS
    ocr
    image_utils
    rknnmrt
    pthread
    rga
)
