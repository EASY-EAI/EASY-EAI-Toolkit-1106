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
 
#include <sys/time.h>

#include <wchar.h>
#include <assert.h>
#include <locale.h>
#include <ctype.h>
#include <cmath>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdexcept>

#include "FontText.h"

#include "font_engine.h"
 
// 打开字库
FontText::FontText(const char* freeType)
{
    assert(freeType != NULL);
 
    // 打开字库文件, 创建一个字体
    if(FT_Init_FreeType(&m_library)) throw std::runtime_error("FreeType init failed");
    if(FT_New_Face(m_library, freeType, 0, &m_face)) {
        FT_Done_FreeType(m_library);
        throw std::runtime_error("Failed to open font");
    }
 
    // 设置字体输出参数
    restoreFont();
 
    // 设置C语言的字符集环境
    setlocale(LC_ALL, "");
}
 
// 释放FreeType资源
FontText::~FontText()
{
    FT_Done_Face(m_face);
    FT_Done_FreeType(m_library);
}
 
// 设置字体参数:
//
// font         - 字体类型, 目前不支持
// size         - 字体大小/空白比例/间隔比例/旋转角度
// underline   - 下画线
// diaphaneity   - 透明度
void FontText::getFont(int* type, FontScalar* size, bool* underline, float* diaphaneity)
{
    if (type) *type = m_fontType;
    if (size) *size = m_fontSize;
    if (underline) *underline = m_fontUnderline;
    if (diaphaneity) *diaphaneity = m_fontDiaphaneity;
}
 
void FontText::setFont(int* type, FontScalar* size, bool* underline, float* diaphaneity)
{
    // 参数合法性检查
    if (type) {
        if(*type >= 0) m_fontType = *type;
    }
    if (size) {
        m_fontSize.val[0] = std::fabs(size->val[0]);
        m_fontSize.val[1] = std::fabs(size->val[1]);
        m_fontSize.val[2] = std::fabs(size->val[2]);
        m_fontSize.val[3] = std::fabs(size->val[3]);
    }
    if (underline) {
        m_fontUnderline   = *underline;
    }
    if (diaphaneity) {
        m_fontDiaphaneity = *diaphaneity;
    }
 
    FT_Set_Pixel_Sizes(m_face, (int)m_fontSize.val[0], 0);
}
 
// 恢复原始的字体设置
void FontText::restoreFont()
{
    m_fontType = 0;            // 字体类型(不支持)
 
    m_fontSize.val[0] = 20;      // 字体大小
    m_fontSize.val[1] = 0.5;   // 空白字符大小比例
    m_fontSize.val[2] = 0.1;   // 间隔大小比例
    m_fontSize.val[3] = 0;      // 旋转角度(不支持)
 
    m_fontUnderline   = false;   // 下画线(不支持)
 
    m_fontDiaphaneity = 1.0;   // 色彩比例(可产生透明效果)
 
    // 设置字符大小
    FT_Set_Pixel_Sizes(m_face, (int)m_fontSize.val[0], 0);
}
 
// 输出函数(颜色默认为白色)
int FontText::putText(FontImage& img, char* text, FontPoint pos)
{
    return putText(img, text, pos, FontScalar(255, 255, 255));
}
 
int FontText::putText(FontImage& img, const wchar_t* text, FontPoint pos)
{
    return putText(img, text, pos, FontScalar(255, 255, 255));
}
 
int FontText::putText(FontImage& img, const char* text, FontPoint pos, FontScalar color)
{
    if (img.data == nullptr) return -1;
    if (text == nullptr) return -1;
 
    m_pen.x = 0;
    m_pen.y = 0;

    int i;
    for (i = 0; text[i] != '\0'; ++i) {
        wchar_t wc = text[i];
 
        // 解析双字节符号
        if(!isascii(wc)) mbtowc(&wc, &text[i++], 2);
 
        // 输出当前的字符
        putWChar(img, wc, pos, color);
    }
 
    return i;
}
 
int FontText::putText(FontImage& img, const wchar_t* text, FontPoint pos, FontScalar color)
{
    if (img.data == nullptr) return -1;
    if (text == nullptr) return -1;
 
    m_pen.x = 0;
    m_pen.y = 0;

    int i;
    for(i = 0; text[i] != '\0'; ++i) {
        // 输出当前的字符
        putWChar(img, text[i], pos, color);
    }
 
    return i;
}
 
// 绘制当前字符，推进文字位置
void FontText::putWChar(FontImage& img, wchar_t wc, FontPoint& pos, FontScalar color)
{
    // 根据Unicode生成灰度位图
    FT_Set_Transform(m_face, NULL, &m_pen);
    if (FT_Load_Char(m_face, wc, FT_LOAD_DEFAULT | FT_LOAD_NO_BITMAP)) return;
    if (FT_Render_Glyph(m_face->glyph, FT_RENDER_MODE_NORMAL)) return;

    FT_GlyphSlot slot = m_face->glyph;

    // 按字体基线和字符偏移定位
    int left = pos.x + slot->bitmap_left;
    int top = pos.y + (m_face->size->metrics.ascender >> 6) - slot->bitmap_top;
    int rows = slot->bitmap.rows;
    int cols = slot->bitmap.width;

    for (int i = 0; i < rows; ++i) {
        int off = slot->bitmap.pitch >= 0 ? i * slot->bitmap.pitch :
                  (rows-1-i) * (-slot->bitmap.pitch);
        for (int j = 0; j < cols; ++j)
        {
            int r = top + i;
            int c = left + j;

            if (r >= 0 && r < img.rows && c >= 0 && c < img.cols) {
                unsigned char * pixel = img.data + ((size_t)r * img.cols + c) * 3;

                // 用灰度和透明度混合颜色
                float p = m_fontDiaphaneity * slot->bitmap.buffer[off+j] / 255.0f;
                for (int k = 0; k < 3; ++k) {
                    pixel[k] = (unsigned char)(pixel[k] + (color.val[k]-pixel[k])*p);
                }
            }
        }
    }

    // 按字体步进推进，保留额外字间距
    m_pen.x += slot->advance.x + (FT_Pos)(m_fontSize.val[0]*m_fontSize.val[2]*64);
    m_pen.y += slot->advance.y;
}

static void uniCode_to_Wchar(wchar_t *pWCharStr, char *pUniCodeStr, int32_t wCharSize)
{
	uint8_t *pWChar = (uint8_t *)pWCharStr;
	uint8_t *pUniCode = (uint8_t *)pUniCodeStr;
	
	memset(pWChar, 0, wCharSize*sizeof(wchar_t));
	for(int i = 0; i < wCharSize; i++){
		*pWChar = *pUniCode;
		pUniCode++; pWChar++;
		
		*pWChar = *pUniCode;
		pUniCode++; pWChar += 3;
	}	
}
static int ToWchar(const char* &src, wchar_t* &dest, const char *code)
{
    if (src == NULL) {
        dest = NULL;
        return 0;
    }
	
	int w_size = 0; //字符数量
	if(0 == strcmp(code, CODE_UTF8)){
		w_size = utf8_strlen(src) + 1;
	}else if(0 == strcmp(code, CODE_GBK)){
		w_size = strlen(src) + 1; // 按字节数预留空间
	}
	
	// 每个UniCode占两个字节
	char *pUniCodeStr = (char *)malloc(2*w_size);
	
	if(pUniCodeStr){
		memset(pUniCodeStr, 0, 2*w_size);
		if(0 == strcmp(code, CODE_UTF8)){
			utf8_to_unicode(src, pUniCodeStr, 2*w_size/*uniCodeSize*/);
		}else if(0 == strcmp(code, CODE_GBK)){
			gbk_to_unicode(src, pUniCodeStr, 2*w_size/*uniCodeSize*/);
		}
		
		dest = new wchar_t[w_size];
		if(dest){
			uniCode_to_Wchar(dest, pUniCodeStr, w_size);
		}
		free(pUniCodeStr);
	}
	
	
	return 0;
}

Font_t *pg_Font = NULL;
static FontText *pg_FontText = NULL;
int32_t global_font_create(const char *fontLibPath, const char *codec)
{
    // 创建时打开字体，绘制时重复使用
    if (pg_Font) global_font_destory();
    try {
        pg_FontText = new FontText(fontLibPath);
    } catch (const std::exception& e) {
        printf("[error]: %s\n", e.what());
        return -1;
    }
	int charLen = 0;
	
	pg_Font = (Font_t *)malloc(sizeof(Font_t));
	if(pg_Font){
		memset(pg_Font, 0, sizeof(Font_t));
		
		charLen = strlen(fontLibPath) >= (sizeof(pg_Font->fontLib)-1) ? (sizeof(pg_Font->fontLib)-1) : strlen(fontLibPath);
		memcpy(pg_Font->fontLib, fontLibPath, charLen);
		
		charLen = strlen(codec) >= (sizeof(pg_Font->textCodec)-1) ? (sizeof(pg_Font->textCodec)-1) : strlen(codec);
		memcpy(pg_Font->textCodec, codec, charLen);
		
		pg_Font->fontSize = 20;
		return 0;
	}
	
    delete pg_FontText;
    pg_FontText = NULL;
	return -1;
}

int32_t global_font_set_textCodec(const char *codec)
{
	int charLen = 0;
	
	if(pg_Font){
		memset(pg_Font->textCodec, 0, sizeof(pg_Font->textCodec));
		
		charLen = strlen(codec) >= (sizeof(pg_Font->textCodec)-1) ? (sizeof(pg_Font->textCodec)-1) : strlen(codec);
		memcpy(pg_Font->textCodec, codec, charLen);	
		return 0;
	}
	return -1;
}

int32_t global_font_set_fontSize(uint32_t fontSize)
{
	if(pg_Font){
		
		pg_Font->fontSize = fontSize;		
		return 0;
	}
	return -1;
}

int32_t global_font_destory()
{
    // 释放字体资源
    delete pg_FontText;
    pg_FontText = NULL;
	if(pg_Font){
		free(pg_Font);
		pg_Font = NULL;
		return 0;
	}
	return -1;
}

int32_t putText(uint8_t *imgData, uint32_t imgWidth, uint32_t imgHeight, const char *text, uint32_t posX, uint32_t posY, FontColor color)
{	

	if((NULL == imgData) || (NULL == text)){
		printf("[error]: input data error, imgData or text is empty \n");
		return -1;
	}
	
	if(!pg_Font){
		printf("[error]: global font is not create \n");
		return -1;
	}
	
	if((0 == strlen(pg_Font->fontLib)) || (0 == strlen(pg_Font->textCodec))){
		printf("[error]: font engine is not init \n");
		return -1;
	}
	
	FontImage image(imgHeight, imgWidth, imgData);
	
	FontText& fontText = *pg_FontText;
	
    FontScalar size1{ (double)pg_Font->fontSize, 0.5, 0.1, 0 }; // 字号、保留、字间距、保留
	float alpha = (float)color.Alpha/255;
    fontText.setFont(nullptr, &size1, nullptr, &alpha);

    wchar_t *w_str = NULL;
    ToWchar(text, w_str, pg_Font->textCodec);
	if(w_str){
		fontText.putText(image, w_str, FontPoint(posX, posY), FontScalar(color.Bule, color.Green, color.Red));
		delete [] w_str; 
	}
	
	return 0;
}





