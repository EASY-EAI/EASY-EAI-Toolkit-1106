#ifndef GENERATOR_H
#define GENERATOR_H

/**
 * @file  generator.h
 * @brief 人脸检测的先验框生成与输出解码。
 */

#include <vector>

/** @brief 人脸框（解码阶段为归一化坐标，还原后为像素坐标）。 */
struct box_f {
    float x;
    float y;
    float width;
    float height;
};

#ifndef FACE_LANDMARK_T_DEFINED
#define FACE_LANDMARK_T_DEFINED
/** @brief 人脸关键点坐标（归一化坐标，还原后为像素坐标）。 */
struct landmark_t {
    float x;
    float y;
};
#endif

/**
 * @brief 生成先验框（prior box）数据。
 * @param[in] width  模型输入宽度。
 * @param[in] height 模型输入高度。
 * @return 先验框数组，每项为 {cx, cy, w, h}。
 */
std::vector<std::vector<float>> generate_prior_data(int width, int height);

/**
 * @brief 根据先验框与模型预测值解码出单个人脸框。
 * @param[in]  loc               模型 loc 输出的 4 个值。
 * @param[in]  single_prior_data 对应的单个先验框。
 * @param[out] rect              解码结果（归一化坐标）。
 */
void decode_box(float *loc, const std::vector<float> &single_prior_data, box_f &rect);

/**
 * @brief 根据先验框与模型预测值解码出 5 个人脸关键点。
 * @param[in]  predict           模型 predict 输出的 10 个值。
 * @param[in]  single_prior_data 对应的单个先验框。
 * @param[out] landmark          关键点数组（归一化坐标）。
 */
void decode_landmark(
    float *predict, const std::vector<float> &single_prior_data, std::vector<landmark_t> &landmark);

#endif  // GENERATOR_H
