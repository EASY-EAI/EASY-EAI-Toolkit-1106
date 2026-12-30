/**
*
* Copyright 2022 by Guangzhou Easy EAI Technologny Co.,Ltd.
* website: www.easy-eai.com
*
* Author: Jiehao.Zhong <zhongjiehao@easy-eai.com>
* 
* This program is distributed in the hope that it will be useful,
* but WITHOUT ANY WARRANTY; without even the implied warranty of
* MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
* License file for more details.
* 
*/

#include "system.h"

#include "rtspServer.h"

//#define OUT_VIDEO
//#define OUT_AUDIO

#ifdef OUT_VIDEO
FILE *fp_video_output = NULL;
#endif
void VideoStreamConnect(void *pCustomData)
{
    int *queueChnId = (int *)pCustomData;

    flush_video_channel(*queueChnId);
    
#ifdef OUT_VIDEO
    fp_video_output = fopen("./cameraVideo.h264", "w+b");
#endif
}

int32_t VideoStreamDataIn(void *pCustomData, RTSPVideoDesc_t *pDesc, uint8_t *pData)
{
    int ret = -1;
    
    int *queueChnId = (int *)pCustomData;
    
    VideoNodeDesc node;
    memset(&node, 0, sizeof(node));
    ret = get_node_from_video_channel(*queueChnId, &node, pData);
    if(0 != ret){
        return ret;
    }
    pDesc->frameType  = node.bySubType;
    pDesc->frameIndex = node.dwFrameIndex;
    pDesc->dataLen    = node.dwDataLen;
    pDesc->timeStamp  = node.ddwTimeStamp;
    
#ifdef OUT_VIDEO
    static bool bStart2Write = false;
    if(fp_video_output){
        if(1 == pDesc->frameType)
            bStart2Write = true;
        
        if(bStart2Write){
            fwrite(pData, 1, pDesc->dataLen, fp_video_output);
        }
    }
#endif
    
    return 0;
}

#ifdef OUT_AUDIO
FILE *fp_audio_output = NULL;
#endif
void AudioStreamConnect(void *pCustomData)
{
    int *queueChnId = (int *)pCustomData;
    
    flush_audio_channel(*queueChnId);
    
#ifdef OUT_AUDIO
    fp_audio_output = fopen("./cameraAudio.aac", "w+b");
#endif
}
int32_t AudioStreamDataIn(void *pCustomData, RTSPAudioDesc_t *pDesc, uint8_t *pData)
{   
    int *queueChnId = (int *)pCustomData;

    AudioNodeDesc node;
    memset(&node, 0, sizeof(node));
    
    static uint8_t *pTempBuff = NULL;
    if(NULL == pTempBuff){
        pTempBuff = (uint8_t *)malloc(MEM_BLOCK_SIZE_64K);
    }
    int ret = get_node_from_audio_channel(*queueChnId, &node, pTempBuff);
    if(0 != ret){
        return ret;
    }
    
    // 写入ADTS头
    memcpy(pData, node.byAACHeader, node.wAACHeaderLen);
    // 写入AAC ES数据
    memcpy(pData+node.wAACHeaderLen, pTempBuff, node.dwDataLen);
    pDesc->dataLen    = node.wAACHeaderLen + node.dwDataLen;
    pDesc->timeStamp  = node.ddwTimeStamp;
    
#ifdef OUT_AUDIO
    if(fp_audio_output){
        fwrite(pData, 1, pDesc->dataLen, fp_audio_output);
    }
#endif
    
    return 0;
}

int rtspServerInit(const char *moduleName)
{
    int queueChnId;
    
    log_manager_init(LOGCONFIG_PATH, moduleName);
    
    RtspServer_t srv;
    memset(&srv, 0, sizeof(RtspServer_t));
    srv.port = 554;
    queueChnId = CHANNEL_0;
    srv.stream[0].bEnable = true;
    srv.stream[0].videoHooks.eDateFmt = VDEC_FORMAT_H264;
    srv.stream[0].videoHooks.pConnectHook = VideoStreamConnect;
    srv.stream[0].videoHooks.pDataInHook = VideoStreamDataIn;
    srv.stream[0].videoHooks.pCustomData = &queueChnId;
    srv.stream[0].audioHooks.eDateFmt = AUDIO_TYPE_AAC_ADTS;
    srv.stream[0].audioHooks.pConnectHook = AudioStreamConnect;
    srv.stream[0].audioHooks.pDataInHook = AudioStreamDataIn;
    srv.stream[0].audioHooks.pCustomData = &queueChnId;
    strcpy(srv.stream[0].strName, "aabb");

    create_video_frame_queue_pool(CHANNEL_Max);
    create_audio_frame_queue_pool(CHANNEL_Max);

    create_rtsp_Server(srv);

    // 正常情况下不会走到这里
    PRINT_ERROR("Fatal Error! RtspServer loop exited!");

    return -1;
}

