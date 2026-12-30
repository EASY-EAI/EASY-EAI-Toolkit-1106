#ifndef DECODE_H
#define DECODE_H

/**
 * @file  decode.h
 * @brief 人脸检测的后处理：解码检测框/关键点并做 NMS。
 */

#include <vector>

#include "face_detect.h"

/**
 * @brief 解码模型输出：置信度过滤、框与关键点还原、NMS。
 * @param[in]  confident        置信度输出（float32）。
 * @param[in]  loc              人脸框回归输出（float32）。
 * @param[in]  predict          关键点回归输出（float32）。
 * @param[in]  score_threshold  置信度阈值。
 * @param[in]  nms_threshold    NMS 的 IOU 阈值。
 * @param[in]  prior_data       先验框数据。
 * @param[out] outputs          检测结果。
 */
void decode_box_and_landmark(float *confident, float *loc, float *predict, float score_threshold, float nms_threshold,
    std::vector<std::vector<float>> &prior_data, std::vector<det> &outputs);

#endif