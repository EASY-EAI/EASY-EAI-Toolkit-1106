#ifndef _FACE_ALIGNMENT_H_
#define _FACE_ALIGNMENT_H_

/**
 * @file  face_alignment.h
 * @brief 人脸对齐：按 5 个关键点把人脸做相似变换，输出模型输入尺寸的图像。
 */

#include "image_utils.h"

/** @brief 人脸关键点坐标（本模块内部使用）。 */
typedef struct {
    float x;
    float y;
} face_point_t;

/**
 * @brief 按 5 个关键点对人脸做相似变换对齐。
 * @param[in]  img    原始图像缓冲。
 * @param[in]  points 原图上的 5 个关键点，顺序为：左眼、右眼、鼻尖、左嘴角、右嘴角。
 * @param[out] dst    对齐后的图像缓冲（112x112 RGB888），成功后必须 rga_image_free。
 * @return 0 成功，-1 失败。
 */
int face_alignment(const rga_image_t *img, const face_point_t points[5], rga_image_t *dst);

#endif
