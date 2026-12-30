/**
 *
 * Copyright 2021 by Guangzhou Easy EAI Technologny Co.,Ltd.
 * website: www.easy-eai.com
 *
 * Author: Jiehao.Zhong <zhongjiehao@easy-eai.com>
 * 
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * License file for more details.
 * 
 */

#ifndef FONT_TEXT_H
#define FONT_TEXT_H
 
// 使用FreeType绘制文字
 
#include <ft2build.h>
#include FT_FREETYPE_H
 
#include <stdint.h>

// 紧凑排列的BGR三通道图像
struct FontImage {
    unsigned char *data;
    int rows, cols;
    FontImage(int height, int width, unsigned char *pixels)
        : data(pixels), rows(height), cols(width) {}
};

struct FontPoint {
    int x, y;
    FontPoint(int px, int py) : x(px), y(py) {}
};

struct FontScalar {
    double val[4];
    FontScalar(double a=0, double b=0, double c=0, double d=0)
        : val{a, b, c, d} {}
};
 
class FontText {
public:
    /**
    * 装载字库文件
    */
    FontText(const char* freeType);
    virtual ~FontText();
 
    /**
    * 获取字体.目前有些参数尚不支持.
    *
    * \param font        字体类型, 目前不支持
    * \param size        字体大小/保留/间隔比例/旋转角度
    * \param underline   下画线
    * \param diaphaneity 透明度
    *
    * \sa setFont, restoreFont
    */
    void getFont(int* type, FontScalar* size=nullptr, bool* underline=nullptr, float* diaphaneity=nullptr);
 
    /**
    * 设置字体.目前有些参数尚不支持.
    *
    * \param font        字体类型, 目前不支持
    * \param size        字体大小/保留/间隔比例/旋转角度
    * \param underline   下画线
    * \param diaphaneity 透明度
    *
    * \sa getFont, restoreFont
    */
    void setFont(int* type, FontScalar* size=nullptr, bool* underline=nullptr, float* diaphaneity=nullptr);
 
    /**
    * 恢复原始的字体设置.
    *
    * \sa getFont, setFont
    */
    void restoreFont();
 
    /**
    * 输出汉字(颜色默认为白色).遇到不能输出的字符将停止.
    *
    * \param img  输出的影象
    * \param text 文本内容
    * \param pos  文本行左上角位置
    *
    * \return 返回成功输出的字符长度，失败返回-1.
    */
    int putText(FontImage& img, char* text, FontPoint pos);
 
    /**
    * 输出汉字(颜色默认为白色).遇到不能输出的字符将停止.
    *
    * \param img  输出的影象
    * \param text 文本内容
    * \param pos  文本行左上角位置
    *
    * \return 返回成功输出的字符长度，失败返回-1.
    */
    int putText(FontImage& img, const wchar_t* text, FontPoint pos);
 
    /**
    * 输出汉字.遇到不能输出的字符将停止.
    *
    * \param img   输出的影象
    * \param text  文本内容
    * \param pos   文本行左上角位置
    * \param color 文本颜色
    *
    * \return 返回成功输出的字符长度，失败返回-1.
    */
    int putText(FontImage& img, const char* text, FontPoint pos, FontScalar color);
 
    /**
    * 输出汉字.遇到不能输出的字符将停止.
    *
    * \param img   输出的影象
    * \param text  文本内容
    * \param pos   文本行左上角位置
    * \param color 文本颜色
    *
    * \return 返回成功输出的字符长度，失败返回-1.
    */
    int putText(FontImage& img, const wchar_t* text, FontPoint pos, FontScalar color);
 
private:
    // 禁止copy
    FontText& operator=(const FontText&);
    // 绘制当前字符，推进文字位置
    void putWChar(FontImage& img, wchar_t wc, FontPoint& pos, FontScalar color);
 
    FT_Library   m_library;   // 字库
    FT_Face      m_face;      // 字体
    FT_Vector    m_pen;       // 文字步进，单位为1/64像素
 
    // 默认的字体输出参数
    int         m_fontType;
    FontScalar  m_fontSize;
    bool        m_fontUnderline;
    float       m_fontDiaphaneity;
};
 
#endif // FONT_TEXT_H