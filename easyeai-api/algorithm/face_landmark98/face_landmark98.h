#ifndef __RKNN_FACE_LANDMARK_H__
#define __RKNN_FACE_LANDMARK_H__

/**
 * @file  face_landmark98.h
 * @brief PIPNet 98 点人脸关键点：上下文、初始化、推理与释放。
 */

#include <vector>

#include "rga/im2d.h"
#include "rknn_api.h"

#include "image_utils.h"

/** @brief 关键点个数（PIPNet 98 点）。 */
#define FACE_LANDMARK98_POINT_NUM 98

/** @brief face_landmark 模型上下文（张量内存在 init 阶段一次性分配并绑定）。 */
typedef struct {
    rknn_context rknn_ctx;
    rknn_input_output_num io_num;
    rknn_tensor_mem *input_mem;     /**< 输入张量内存（零拷贝，letterbox 直接写入）。 */
    rknn_tensor_mem **output_mems;  /**< 输出张量内存数组（零拷贝）。 */
    rknn_tensor_attr *output_attrs; /**< 输出张量属性数组（原生 dtype + 量化参数）。 */
    float *output_f32;              /**< 反量化 float 缓冲池，按各输出 n_elems 依次切分。 */
    size_t output_f32_size;         /**< 缓冲池字节数。 */
    rga_buffer_t canvas;            /**< 已包装的 NPU 输入缓冲，作为 letterbox 画布。 */
    int model_input_width;          /**< 模型输入宽度（像素）。 */
    int model_input_height;         /**< 模型输入高度（像素）。 */
    int model_input_stride;         /**< 模型输入行宽（像素）。 */
    int input_image_width;          /**< 输入图像宽度（像素）。 */
    int input_image_height;         /**< 输入图像高度（像素）。 */
} rknn_face_landmark_context_t;

#ifdef __cplusplus
extern "C" {
#endif

/* face_detect 的 generator.h 里也有同名的 landmark_t，用同一个宏做一次性定义，
 * 这样两个模块的头文件可以同时包含。 */
#ifndef FACE_LANDMARK_T_DEFINED
#define FACE_LANDMARK_T_DEFINED
/** @brief 人脸关键点坐标（像素坐标）。 */
struct landmark_t {
    float x; /**< X 坐标。 */
    float y; /**< Y 坐标。 */
};
#endif

/**
 * @brief  face_landmark98_init
 *
 * @param[i/o]		p_face_landmark			face_landmark模型上下文
 * @param[in]		p_model_path			face_landmark rknn模型地址
 * @return									模型初始化结果，0成功，负值失败
 */
int face_landmark98_init(rknn_face_landmark_context_t *p_face_landmark, const char *p_model_path);

/**
 * @brief 人脸关键点推理：整幅拉伸到模型输入后跑 PIPNet，返回 98 个点的像素坐标。
 * @param[in] p_face_landmark 模型上下文。
 * @param[in] image           人脸区域图像（由 rga_image_* 申请，本函数只借用不释放）。
 * @return 98 个关键点（相对 image 左上角的像素坐标）；失败返回空 vector。
 */
std::vector<landmark_t> face_landmark98_run(
    rknn_face_landmark_context_t *p_face_landmark, const rga_image_t *image);

/**
 * @brief face_landmark_release
 *
 * @param[i/o]		p_face_landmark			face_landmark模型上下文
 * @return									模型释放结果
 */
int face_landmark98_release(rknn_face_landmark_context_t *p_face_landmark);

#ifdef __cplusplus
}
#endif

#endif  //__RKNN_FACE_LANDMARK_H__