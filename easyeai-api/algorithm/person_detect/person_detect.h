#ifndef PERSON_DETECT_H
#define PERSON_DETECT_H

#include <stdint.h>

#include "postprocess.h"
#include "rknn_api.h"
#include "rga/im2d.h"

#include "image_utils.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief 人员检测上下文：模型、张量内存与查询结果均在 init 阶段准备完成，
 *        run 阶段只做预处理、推理与后处理，不再分配 NPU 内存。
 */
typedef struct {
    rknn_context rknn_ctx;          /**< rknn 上下文句柄。 */
    rknn_input_output_num io_num;   /**< 输入输出张量数量。 */
    rknn_tensor_mem **input_mems;   /**< 输入张量内存数组。 */
    rknn_tensor_mem **output_mems;  /**< 输出张量内存数组。 */
    rknn_tensor_attr *output_attrs; /**< 输出张量属性副本（含量化参数）。 */
    rga_buffer_t canvas;            /**< 已包装的 NPU 输入缓冲，作为 letterbox 画布。 */
    int model_input_width;          /**< 模型输入宽度（像素）。 */
    int model_input_height;         /**< 模型输入高度（像素）。 */
    int model_input_stride;         /**< 模型输入行宽（像素）。 */
} person_detect_ctx;

/**
 * @brief 人员检测初始化：加载加密模型，并一次性分配输入输出张量内存。
 * @param[out] ctx  人员检测上下文。
 * @param[in]  path 加密模型文件路径。
 * @return 0 成功，-1 失败。
 */
int person_detect_init(person_detect_ctx *ctx, const char *path);

/**
 * @brief 对单张图像执行人员检测。
 * @param[in]  ctx                 人员检测上下文。
 * @param[in]  input_image         输入图像（由 rga_image_* 申请，本函数只借用不释放）。
 * @param[out] detect_result_group 检测结果。
 * @return 0 成功，-1 失败。
 */
int person_detect_run(
    person_detect_ctx *ctx, const rga_image_t *input_image, detect_result_group_t *detect_result_group);

/**
 * @brief 释放张量内存与 rknn 上下文，可重复调用。
 * @param[in] ctx 人员检测上下文。
 * @return 0 成功，-1 失败。
 */
int person_detect_release(person_detect_ctx *ctx);

#ifdef __cplusplus
}
#endif

#endif
