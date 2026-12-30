 /**
 *
 * Copyright 2021 by Guangzhou Easy EAI Technologny Co.,Ltd.
 * website: www.easy-eai.com
 *
 * Author: Jiehao.Zhong <zhongjiehao@easy-eai.com>
 *
 * Based on libqrencode C library distributed under LGPL 2.1
 * Copyright (C) 2006, 2007, 2008, 2009 Kentaro Fukuchi <fukuchi@megaui.net>
 * 
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * License file for more details.
 * 
 */
 
 
#include <stdlib.h>
#include <string.h>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

#include "qrencode.h"
#include "qrcode.h"

long StrToQRCode(const char *file, const char *pStr)
{
    // 使用qrencode进行字符串编码
    QRcode * code = QRcode_encodeString(pStr, 0, QR_ECLEVEL_H, QR_MODE_8, 1);
    if (code == NULL) {
        return -1;
    }

    // 放大10倍，四周留15像素白边
    const int scale = 10;
    const int border = 15;
    const int width = code->width * scale + border * 2;
    const size_t size = (size_t)width * width;
    unsigned char * result = (unsigned char *)malloc(size);
    if (result == NULL) {
        QRcode_free(code);
        return -1;
    }

    // 白底
    memset(result, 255, size);

    // 绘制二维码
    for (int i = 0; i < code->width; ++i) {
        for (int j = 0; j < code->width; ++j)
        {
            if ((code->data[i*code->width + j] & 0x01) == 0x01) {
                for (int k = 0; k < scale; ++k) {
                    unsigned char * row = result +
                        (size_t)(border + i * scale + k) * width + border + j * scale;
                    memset(row, 0, scale);
                }
            }
        }
    }

    // 保存PNG图片
    int ret = stbi_write_png(file, width, width, 1, result, width);

    // 释放内存
    free(result);
    QRcode_free(code);

    return ret ? 0 : -1;
}
