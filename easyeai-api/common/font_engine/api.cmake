find_package(Freetype REQUIRED)

file(GLOB FONTENGINE_SOURCE_DIRS
    ${CMAKE_CURRENT_LIST_DIR}/*.c
    ${CMAKE_CURRENT_LIST_DIR}/*.cpp
)

set(FONTENGINE_INCLUDE_DIRS
    ${FREETYPE_INCLUDE_DIRS}
    ${CMAKE_CURRENT_LIST_DIR}
)

set(FONTENGINE_LIBS
    ${FREETYPE_LIBRARIES}
    iconv
    stdc++
    m
)
