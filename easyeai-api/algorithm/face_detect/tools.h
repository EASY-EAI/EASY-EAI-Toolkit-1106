#ifndef TOOLS_H
#define TOOLS_H

/**
 * @file  tools.h
 * @brief 人脸检测的通用工具：NMS 与 letterbox。
 */

#include <vector>

#include "face_detect.h"

/** @brief letterbox 变换信息，用于把模型坐标还原到原图坐标。 */
struct Transform_info {
    int left;     /**< 左侧补边像素数（模型坐标系）。 */
    int top;      /**< 顶部补边像素数（模型坐标系）。 */
    float ratio;  /**< 缩放比（模型尺寸 / 原图尺寸）。 */
};

/**
 * @brief 非极大值抑制。
 * @param[in,out] boxes           待处理的检测框，函数内按置信度排序。
 * @param[in]     threshold       IOU 阈值。
 * @param[out]    filtered_output 抑制后的检测框。
 */
void nms_cpu(std::vector<det> &boxes, float threshold, std::vector<det> &filtered_output);

/**
 * @brief 将源图像等比缩放后居中贴到方形画布上，空白处填充白色。
 * @param[in]  rgb_image        源图像（RGA 缓冲）。
 * @param[out] letter_image     目标画布。
 * @param[in]  input_width      源图像宽度。
 * @param[in]  input_height     源图像高度。
 * @param[in]  model_input_size 模型输入边长，目前仅支持正方形。
 * @param[out] t_info           变换信息，用于后续坐标还原。
 * @return 0 成功，-1 失败。
 */
int letter_box(rga_buffer_t rgb_image, rga_buffer_t letter_image, int input_width, int input_height,
    int model_input_size, struct Transform_info *t_info);

#endif