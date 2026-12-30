##
## 说明：
## 本子模块(api.pri)用于：用户针对easyeai_api的拓展封装，或者自定义补充封装
##

## Qt工程  针对easyapi_api目录与库的引用
## ========================== easyeai_api ========================== ##
INCLUDEPATH += \
    ../../easyeai-api/common/ \

SOURCES += \
    ../../easyeai-api/common/system_opt/system_opt.cpp \

#LIBS += -L../../easyeai-api/common/codec_api/ -lcodec_api -lrockit -lrockchip_mpp -lrga -lavcodec -lavutil -lswresample -ldrm -lpthread -lfunc_none -lrt -ldl
## ================================================================= ##



## Qt工程  针对用户自定义的拓展模块文件管理
## (模块命名建议：使用easyeai_api库对应的驼峰命名法。如：system_opt -> SystemOpt)
## ============================= custom ============================ ##
INCLUDEPATH += \
    $$PWD/ \

SOURCES += \
    $$PWD/SystemOpt/SystemOpt.cpp \

HEADERS += \
    $$PWD/SystemOpt/SystemOpt.h \
## ================================================================= ##
