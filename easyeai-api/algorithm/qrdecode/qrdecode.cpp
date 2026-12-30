/**
 *
 * Copyright 2021 by Guangzhou Easy EAI Technologny Co.,Ltd.
 * website: www.easy-eai.com
 *
 * Author: JX <liaojunxian@easy-eai.com>
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * License file for more details.
 *
 */

//===========================================system===========================================
// #include <opencv2/opencv.hpp>
#include <iostream>
#include <stdio.h>
#include <string.h>
#include <vector>

#include "../image_utils/image_utils.h"

//======================================= qrcode =======================================
#include "qrdecode.h"
#include "zbar.h"

int qr_decode(rga_image_t src, struct qrcode_info *p_info) {
    if (p_info == NULL) {
        return -1;
    }

    rga_image_t gray;
    memset(&gray, 0, sizeof(gray));
    gray.fd = -1;

    const int w = src.width, h = src.height;

    if (rga_image_create(w, h, RK_FORMAT_YCbCr_400, &gray) != 0) return -1;

    /* 统一交给 RGA 转灰度：NV12/NV21 就是丢掉 UV 平面，RGB/BGR 走颜色空间转换。
     * 这样 CPU 不直接读设备缓冲，既不需要 dma-buf 缓存同步，也不依赖 virt_addr。 */
    IM_STATUS st = imcvtcolor(src.rga_buf, gray.rga_buf, src.format, RK_FORMAT_YCbCr_400);
    if (st != IM_STATUS_SUCCESS) {
        rga_image_free(&gray);
        return -1;
    }

    std::vector<unsigned char> packed((size_t)w * h);
    if (rga_image_copy_out(&gray, packed.data(), w) != 0) {
        rga_image_free(&gray);
        return -1;
    }
    rga_image_free(&gray);

    zbar::Image imageZbar(w, h, "Y800", packed.data(), w * h);

    // create a reader
    zbar::ImageScanner scanner;
    // configure the reader
    scanner.set_config(zbar::ZBAR_NONE, zbar::ZBAR_CFG_ENABLE, 1);
    int n = scanner.scan(imageZbar);
    if (n > 0) {
        // extract results
        for (zbar::Image::SymbolIterator symbol = imageZbar.symbol_begin(); symbol != imageZbar.symbol_end();
            ++symbol) {
            // do something useful with results
            std::string decodedFmt = symbol->get_type_name();
            std::string symbolData = symbol->get_data();

            int min_x = symbol->get_location_x(0);
            int min_y = symbol->get_location_y(0);
            int max_x = symbol->get_location_x(0);
            int max_y = symbol->get_location_y(0);

            for (int i = 0; i < symbol->get_location_size(); i++) {
                min_x = min_x < symbol->get_location_x(i) ? min_x : symbol->get_location_x(i);
                max_x = max_x > symbol->get_location_x(i) ? max_x : symbol->get_location_x(i);

                min_y = min_y < symbol->get_location_y(i) ? min_y : symbol->get_location_y(i);
                max_y = max_y > symbol->get_location_y(i) ? max_y : symbol->get_location_y(i);
            }

            // 二维码坐标
            p_info->x1 = min_x;
            p_info->x2 = max_x;
            p_info->y1 = min_y;
            p_info->y2 = max_y;

            // 二维码类型
            memset(p_info->type, 0, sizeof(p_info->type));
            memcpy(p_info->type, decodedFmt.c_str(), strlen(decodedFmt.c_str()));

            // 二维码内容
            memset(p_info->result, 0, sizeof(p_info->result));
            memcpy(p_info->result, symbolData.c_str(), strlen(symbolData.c_str()));

            // printf("type result: %s\n", decodedFmt.c_str());
            // printf("result: %s\n", symbolData.c_str());
        }
        imageZbar.set_data(NULL, 0);

        return 0;
    } else {
        imageZbar.set_data(NULL, 0);

        return -1;
    }
}
