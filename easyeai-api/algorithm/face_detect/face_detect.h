#ifndef FACE_DETECT_H
#define FACE_DETECT_H

/**
 * @file  face_detect.h
 * @brief 人脸检测算法接口：上下文的初始化、推理与释放。
 */

#include <vector>

#include "rga/im2d.h"
#include "rknn_api.h"

#include "generator.h"
#include "image_utils.h"

/**
 * @brief 单个人脸检测结果。
 */
class det {
public:
    det() { landmarks.resize(5); }
    ~det() {}

    bool operator<(const det &t) const { return score < t.score; }

    bool operator>(const det &t) const { return score > t.score; }

    box_f box;                      /**< 人脸框（原图坐标系）。 */
    std::vector<landmark_t> landmarks; /**< 5 个关键点（原图坐标系）。 */
    float score;                    /**< 置信度。 */

};

/**
 * @brief 人脸检测上下文：模型、张量内存与查询结果均在 init 阶段准备完成，
 *        run 阶段只做预处理、推理与后处理，不再分配 NPU 内存。
 */
typedef struct {
    rknn_context rknn_ctx;         /**< rknn 上下文句柄。 */
    rknn_input_output_num io_num;  /**< 输入输出张量数量。 */
    rknn_tensor_mem *input_mem;      /**< 输入张量内存（零拷贝，letterbox 直接写入）。 */
    rknn_tensor_attr input_attr;     /**< 输入张量属性副本。 */
    rknn_tensor_mem **output_mems;   /**< 输出张量内存数组（零拷贝）。 */
    rknn_tensor_attr *output_attrs;  /**< 输出张量属性数组（原生 dtype + 量化参数）。 */
    float *output_f32;               /**< 反量化 float 缓冲池，按各输出 n_elems 依次切分。 */
    size_t output_f32_size;          /**< 缓冲池字节数。 */
    rga_buffer_t canvas;           /**< 已包装的 NPU 输入缓冲，作为 letterbox 画布。 */
    int model_input_width;         /**< 模型输入宽度（像素）。 */
    int model_input_height;        /**< 模型输入高度（像素）。 */
    int model_input_stride;        /**< 模型输入行宽（像素）。 */
} face_detect_ctx;

/**
 * @brief 人脸检测初始化：加载加密模型，一次性分配并绑定输入/输出张量内存。
 * @param[out] ctx  人脸检测上下文。
 * @param[in]  path 加密模型文件路径。
 * @return 0 成功，-1 失败。
 */
int face_detect_init(face_detect_ctx *ctx, const char *path);

/**
 * @brief 对单张图像执行人脸检测。
 * @param[in]  ctx         人脸检测上下文。
 * @param[in]  input_image 输入图像（由 rga_image_* 申请，本函数只借用不释放）。
 * @param[out] result      检测结果。
 * @return 检测到的人脸数量，失败返回 -1。
 */
int face_detect_run(face_detect_ctx *ctx, const rga_image_t *input_image, std::vector<det> &result);

/**
 * @brief 释放张量内存与 rknn 上下文，可重复调用。
 * @param[in] ctx 人脸检测上下文。
 * @return 0 成功，-1 失败。
 */
int face_detect_release(face_detect_ctx *ctx);

#endif
