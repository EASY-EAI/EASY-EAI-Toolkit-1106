<br/>
<br/>


[English](README_EN.md)

<br />
<br />

如果您初次接触本项目，您可以：  
[查阅入门(快速上手)指南](https://www.easy-eai.com/document_details/21/680)

如果您具备丰富的嵌入式C语言开发经验，您可以：  
[查阅EASYEAI开发实例](https://www.easy-eai.com/document_details/21/699)  
[查阅API开发手册](https://www.easy-eai.com/document_details/21/731)


使用方法：  
[1] - 克隆本GitHub仓库   
[2] - 进入具体的(demo/solution)目录执行：./build.sh   
[3] - 则会在具体的(demo/solution)目录的Release/下生成相关的可执行程序

重要更新：
---
> 2026-12-30 :
> * 发布 EASY-EAI-Toolkit-1106-0.0.12
> * 更新 easyeai-api
>     * 算法组件api
>         * [新增] car_detect
>         * [新增] face_detect
>         * [新增] face_landmark98
>         * [新增] face_recognition
>         * [新增] helmet_detect
>         * [新增] image_utils
>         * [新增] ocr
>         * [新增] qrdecode
>         * [更新] fire_detect
>         * [更新] person_detect
>     * 通用组件api
>         * [新增] ini_wrapper
>         * [更新] base64
>         * [更新] font_engine
>         * [更新] log_manager
>         * [更新] qrcode
>         * [更新] system_opt
>         * [移除] codec_api
>         * [移除] framequeue
>         * [移除] gst_opt
>         * [移除] http
>         * [移除] ini
>         * [移除] modbus
>         * [移除] rtsp
>     * 媒体组件api
>         * [新增] display
>         * [新增] rga
>     * 网络协议组件api
>         * [新增] http
>         * [新增] modbus
>         * [新增] mqtt
> * 新增【Api单例】
>     * [新增] algorithm-car
>     * [新增] algorithm-face_detect
>     * [新增] algorithm-face_landmark98
>     * [新增] algorithm-face_recognition
>     * [新增] algorithm-helmet
>     * [新增] algorithm-ocr
>     * [新增] algorithm-qrdecode
>     * [新增] media-display
>     * [新增] media-rga
>     * [新增] netProtocol-http
>     * [新增] netProtocol-modbus
>     * [新增] netProtocol-mqtt
>     * [更新] algorithm-fire
>     * [更新] algorithm-person
>     * [更新] common-base64
>     * [更新] common-font_engine
>     * [更新] common-ini
>     * [更新] common-qrcode
>     * [更新] common-system_opt
>     * [更新] build_all_demo.sh
>     * [移除] common-encoder
>     * [移除] common-http
>     * [移除] common-modbus
> * 更新【开发实例】
>     * [更新] rtspIPCamera
> * 更新【UI实例】
>     * [新增] lvgl_demo
>     * [新增] qDemo
>
> 2024-12-19 :
> * 发布 EASY-EAI-Toolkit-1106-0.0.2
> * 更新 easyeai-api
>     * 算法组件api
>         * [新增] fire_detect
>         * [新增] person_detect
> * 新增【Api单例】
>     * [新增] algorithm-fire
>     * [新增] algorithm-person
>
> 2024-12-05 :
> * 发布 EASY-EAI-Toolkit-1106-0.0.1
> * 更新 easyeai-api
>     * 通用组件api
>         * [新增] http
>         * [新增] modbus
> * 新增【Api单例】
>     * [新增] common-http
>     * [新增] common-modbus
>     * [更新] common-ini
>
> 2024-10-22 :
> * 发布 EASY-EAI-Toolkit-1106-0.0.0
> * 更新 easyeai-api
>     * 通用组件api
>         * [新增] base64
>         * [新增] font_engine
>         * [新增] ini
>         * [新增] qrcode
>         * [新增] system_opt
> * 新增【Api单例】
>     * [新增] common-base64
>     * [新增] common-font_engine
>     * [新增] common-ini
>     * [新增] common-qrcode
>     * [新增] common-system_opt
> * 新增【开发实例】
>     * [新增] rtspIPCamera
>
> 2024-10-22 : 
> * 创建本项目