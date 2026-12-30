#ifndef _OCR_H_
#define _OCR_H_

/**
 * @file  ocr.h
 * @brief OCR（DBNet 文本检测 + CTC 文本识别）。
 *
 * 输入输出全部走 rga_image_t / im2d，不依赖 OpenCV；
 * 模型均为加密文件，由 decrypte_init() / decrypte_model() 解密后加载。
 */

#include <string>

#include "rga/im2d.h"
#include "rknn_api.h"

#include "image_utils.h"

/** @brief DBNet 输出通道数（1 通道概率图，按模型输出上限预留）。 */
#define MODEL_OUT_CHANNEL 6625

/** @brief OCR 模型上下文：检测和识别各用自己的一个实例。 */
typedef struct {
    rknn_context rknn_ctx;             /**< rknn 上下文句柄。 */
    rknn_input_output_num io_num;      /**< 输入输出张量数量。 */
    rknn_tensor_mem **input_mems;      /**< 输入张量内存数组（零拷贝）。 */
    rknn_tensor_mem **output_mems;     /**< 输出张量内存数组（零拷贝）。 */
    rknn_tensor_attr *input_attrs;     /**< 输入张量属性副本。 */
    rknn_tensor_attr *output_attrs;    /**< 输出张量属性副本（原生 dtype + 量化参数）。 */
    rga_buffer_t canvas;               /**< 已包装的 NPU 输入缓冲，作为 letterbox 画布。 */
    int model_input_channel;           /**< 模型输入通道数。 */
    int model_input_width;             /**< 模型输入宽度（像素）。 */
    int model_input_height;            /**< 模型输入高度（像素）。 */
    int model_input_stride;            /**< 模型输入行宽（像素）。 */
} ocr_ctx;

/** @brief 整型二维点。 */
typedef struct point2i_t {
    int x; /**< X 坐标。 */
    int y; /**< Y 坐标。 */
} point2i_t;

/** @brief 浮点二维点。 */
typedef struct point2f_t {
    float x; /**< X 坐标。 */
    float y; /**< Y 坐标。 */
} point2f_t;

/** @brief 文本四点框（左上、右上、左下、右下）。 */
typedef struct box4i_t {
    point2i_t left_top;     /**< 左上角。 */
    point2i_t right_top;    /**< 右上角。 */
    point2i_t left_bottom;  /**< 左下角。 */
    point2i_t right_bottom; /**< 右下角。 */
    float score;            /**< 该文本框的置信度。 */
} box4i_t;

/** @brief 文本检测结果：最多 1000 个四点框。 */
typedef struct {
    box4i_t box[1000]; /**< 文本框数组（原图坐标）。 */
    int count;         /**< 实际文本框个数。 */
} ocr_det_result;

/** @brief DBNet 后处理参数。 */
typedef struct ocr_det_postprocess_params {
    float threshold;       /**< 概率图二值化阈值（0~1）。 */
    float box_threshold;   /**< 文本框得分阈值（0~1）。 */
    bool use_dilate;       /**< 是否对二值图做膨胀，断开/粘连时用。 */
    char *db_score_mode;   /**< @deprecated 当前实现忽略该参数，打分统一用多边形区域均值。 */
    char *db_box_type;     /**< 框类型："rect" 输出外接矩形，"quad" 输出四点框。 */
    float db_unclip_ratio; /**< DBNet 的 unclip 扩张系数，越大框越外扩。 */
} ocr_det_postprocess_params;

/** @brief 文本识别结果。 */
typedef struct ocr_rec_result {
    char str[512]; /**< 识别出的字符串（UTF-8，最多 511 字节）。 */
    int str_size;  /**< 字符串字节数。 */
    float score;   /**< 每个字符置信度的平均值。 */
} ocr_rec_result;

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief 文本检测初始化：加载加密 DBNet 模型，一次性分配并绑定输入/输出张量内存。
 * @param[out] ctx        检测上下文。
 * @param[in]  model_path 加密模型文件路径。
 * @return 0 成功，-1 失败。
 */
int ocr_det_init(ocr_ctx *ctx, const char *model_path);

/**
 * @brief 释放文本检测占用的张量内存与 rknn 上下文，可重复调用。
 * @param[in] ctx 检测上下文。
 * @return 0 成功，-1 失败。
 */
int ocr_det_release(ocr_ctx *ctx);

/**
 * @brief 文本检测：letterbox 到模型输入 → 推理 → DBNet 后处理。
 * @param[in]  app_ctx    检测上下文。
 * @param[in]  input_image 输入图像（由 rga_image_* 申请，本函数只借用不释放）。
 * @param[in]  params     后处理参数。
 * @param[out] out_result 检测结果，坐标已还原到原图。
 * @return 0 成功，-1 失败。
 * @note 内部用 static 缓冲缓存反量化结果和裁剪图，不可重入；单线程调用。
 */
int ocr_det_run(
    ocr_ctx *app_ctx, const rga_image_t *input_image, ocr_det_postprocess_params *params, ocr_det_result *out_result);

/**
 * @brief DBNet 概率图后处理：二值化 → 轮廓 → 最小外接框 → unclip → 打分。
 * @param[in]  output           概率图（float，按 det_out_w × det_out_h 连续排布）。
 * @param[in]  det_out_w        概率图宽度。
 * @param[in]  det_out_h        概率图高度。
 * @param[in]  db_threshold     二值化阈值（0~1）。
 * @param[in]  db_box_threshold 文本框得分阈值（0~1）。
 * @param[in]  use_dilation     是否膨胀。
 * @param[in]  db_score_mode    忽略（保留参数以兼容旧接口）。
 * @param[in]  db_unclip_ratio  框扩张系数。
 * @param[in]  db_box_type      "rect" 或 "quad"。
 * @param[in]  scale_w          忽略（坐标还原由调用方 scale_coords 完成）。
 * @param[in]  scale_h          忽略（同上）。
 * @param[out] results          输出文本框（模型坐标系）。
 * @return 0 成功，-1 失败。
 */
int dbnet_postprocess(float *output, int det_out_w, int det_out_h, float db_threshold, float db_box_threshold,
    bool use_dilation, const std::string &db_score_mode, const float &db_unclip_ratio, const std::string &db_box_type,
    float scale_w, float scale_h, ocr_det_result *results);

/**
 * @brief 按四点框裁剪并做透视矫正；高瘦的竖排文本会再转成横图。
 * @param[in] srcimage   源图像（需 CPU 可访问，vir_addr 已映射）。
 * @param[in] box_result 四点框（左上、右上、右下、左下）。
 * @return 矫正后的图像；失败返回全零结构。
 * @note 返回的图像由函数内部 static 缓冲持有（按尺寸复用），**调用方不要 free**；
 *       下次调用会覆盖内容。RV1106 的 RGA2 没有透视接口，这里用 CPU 双线性采样实现。
 */
rga_image_t GetRotateCropImage(const rga_buffer_t &srcimage, box4i_t box_result);

/**
 * @brief 文本识别初始化：加载加密 CTC 模型，一次性分配并绑定输入/输出张量内存。
 * @param[in]  model_path 加密模型文件路径。
 * @param[out] app_ctx    识别上下文。
 * @return 0 成功，-1 失败。
 * @note 参数顺序是（模型路径, 上下文），与 ocr_det_init 相反，沿用历史接口。
 */
int ocr_rec_init(const char *model_path, ocr_ctx *app_ctx);

/**
 * @brief 释放文本识别占用的张量内存与 rknn 上下文，可重复调用。
 * @param[in] app_ctx 识别上下文。
 * @return 0 成功，-1 失败。
 */
int ocr_rec_release(ocr_ctx *app_ctx);

/**
 * @brief 文本识别：等比缩放到模型高度、右侧补黑边 → 推理 → CTC 解码。
 * @param[in]  app_ctx     识别上下文。
 * @param[in]  input_image 已矫正的文本行图像（由 rga_image_* 申请，本函数只借用不释放）。
 * @param[out] out_result  识别结果（字符串 + 平均置信度）。
 * @return 0 成功，-1 失败。
 */
int ocr_rec_run(ocr_ctx *app_ctx, const rga_image_t *input_image, ocr_rec_result *out_result);

/**
 * @brief CTC 贪心解码：每步取 argmax，跳过 blank(0)，合并相邻重复。
 * @param[in]  out_data   模型输出（float，按 out_seq_len × out_channel 连续排布）。
 * @param[in]  out_channel 字符类别数。
 * @param[in]  out_seq_len 时间步数。
 * @param[out] text        识别结果。
 * @return 0 成功，-1 失败。
 */
int rec_postprocess(float *out_data, int out_channel, int out_seq_len, ocr_rec_result *text);

#ifdef __cplusplus
}
#endif

#endif  //_OCR_H_
