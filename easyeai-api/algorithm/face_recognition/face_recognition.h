#ifndef FACE_RECOGNITION_H
#define FACE_RECOGNITION_H

/**
 * @file  face_recognition.h
 * @brief 人脸识别算法接口：特征的初始化、提取、比对与释放。
 */

#include "rknn_api.h"
#include "image_utils.h"

typedef struct {
    rknn_context rknn_ctx;          /**< rknn 上下文句柄。 */
    rknn_input_output_num io_num;   /**< 输入输出张量数量。 */
    rknn_tensor_mem *input_mem;     /**< 输入张量内存（零拷贝，RGA 直接写入）。 */
    rknn_tensor_attr input_attr;    /**< 输入张量属性副本。 */
    rknn_tensor_mem **output_mems;  /**< 输出张量内存数组（零拷贝）。 */
    rknn_tensor_attr *output_attrs; /**< 输出张量属性数组（原生 dtype + 量化参数）。 */
    rga_buffer_t canvas;            /**< 已包装的 NPU 输入缓冲，作为缩放画布。 */
    int model_input_width;          /**< 模型输入宽度（像素）。 */
    int model_input_height;         /**< 模型输入高度（像素）。 */
    int model_input_stride;         /**< 模型输入行宽（像素）。 */
} face_recognition_ctx;

/**
 * @brief 人脸识别初始化：加载加密模型，一次性分配并绑定输入/输出张量内存。
 * @param[out] ctx  人脸识别上下文。
 * @param[in]  path 加密模型文件路径。
 * @return 0 成功，-1 失败。
 */
int face_recognition_init(face_recognition_ctx *ctx, const char *path);

/**
 * @brief 提取单张人脸的特征向量。
 * @param[in]  ctx         人脸识别上下文。
 * @param[in]  input_image 已对齐的人脸图像（通常由 face_alignment 输出 112x112；
 *                         识别阶段与 face_detect 的模型输入尺寸无关）。
 *                         （由 rga_image_* 申请，函数内只借用不释放）。
 * @param[out] feature     输出特征，长度固定 512。
 * @return 0 成功，-1 失败。
 */
int face_recognition_run(face_recognition_ctx *ctx, const rga_image_t *input_image, float *feature);

/**
 * @brief 计算两个特征向量的余弦相似度。
 * @param[in] feature_1  特征向量 1。
 * @param[in] feature_2  特征向量 2。
 * @param[in] output_len 特征维度。
 * @return 相似度（越接近 1 越相似）。
 */
float face_recognition_comparison(float *feature_1, float *feature_2, int output_len);

/**
 * @brief 释放张量内存与 rknn 上下文，可重复调用。
 * @param[in] ctx 人脸识别上下文。
 * @return 0 成功，-1 失败。
 */
int face_recognition_release(face_recognition_ctx *ctx);

#endif
