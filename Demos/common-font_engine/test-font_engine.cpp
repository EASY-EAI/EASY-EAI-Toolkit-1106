#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

#include <sys/time.h>

#include <stdio.h>
#include <unistd.h>
#include <string.h>

#include "font_engine.h"

int main(void)
{
	// 初始化字体透明度和颜色
	FontColor color = {200, 135, 189, 67};    // {A, R, G, B};
	
	// 创建全局字体
	global_font_create("./simhei.ttf", CODE_UTF8);
	
	// 读取底图
	int width, height, channels;
    unsigned char * img = stbi_load("./testPic.png", &width, &height, &channels, 3);
    if (img == NULL) {
        fprintf(stderr, "Failed to load testPic.png\n");
        global_font_destory();
        return -1;
    }

    // RGB转BGR，保持字体接口的颜色顺序
    for (size_t i = 0; i < (size_t)width * height; ++i) {
        unsigned char temp = img[i*3];
        img[i*3] = img[i*3+2];
        img[i*3+2] = temp;
    }
	
	// 写入文字
	global_font_set_fontSize(80);
	putText(img, width, height, "欢迎使用", 210, 940, color);
	global_font_set_fontSize(40);
	putText(img, width, height, "欢迎使用", 290, 1020, color);
	
	// 保存写入文字后的底图
	// BGR转RGB后保存
    for (size_t i = 0; i < (size_t)width * height; ++i) {
        unsigned char temp = img[i*3];
        img[i*3] = img[i*3+2];
        img[i*3+2] = temp;
    }
    int ret = stbi_write_jpg("./result.jpg", width, height, 3, img, 95);
    stbi_image_free(img);
	
	// 销毁全局字体
	global_font_destory();
	
	return ret ? 0 : -1;
}
