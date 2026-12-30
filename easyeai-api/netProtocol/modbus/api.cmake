# source code path
file(GLOB MODBUS_SOURCE_DIRS
    ${CMAKE_CURRENT_LIST_DIR}/*.c 
    ${CMAKE_CURRENT_LIST_DIR}/*.cpp 
    )

# headfile path
set(MODBUS_INCLUDE_DIRS
    ${CMAKE_CURRENT_LIST_DIR} 
    )

# Modbus源码直接参与编译，无额外链接库
set(MODBUS_LIBS)
