#include <stdio.h>
#include <cstring>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <linux/dma-buf.h>

#define STBI_ONLY_JPEG
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

#include "rga_wrapper.h"

// CPU读写DMA缓冲区前后同步缓存
static int dma_sync(int fd, unsigned int flags)
{
	struct dma_buf_sync sync;
	sync.flags = flags;
	return ioctl(fd, DMA_BUF_IOCTL_SYNC, &sync);
}

int main()
{
	int ret = 1;
	int src_w, src_h;
	void *src_buf = NULL;
	void *dst_buf = NULL;

	// 读取JPEG图片，输出RGB888数据
	unsigned char *pixels = stbi_load("test.jpeg", &src_w, &src_h, NULL, 3);
	if (pixels == NULL) {
		fprintf(stderr, "读取test.jpeg失败：%s\n", stbi_failure_reason());
		return 1;
	}
	printf("src width=%d height=%d\n", src_w, src_h);

	int dst_w = src_w / 2;
	int dst_h = src_h / 2;
	if (dst_w == 0 || dst_h == 0) {
		fprintf(stderr, "原图尺寸过小\n");
		stbi_image_free(pixels);
		return 1;
	}

	Image srcImage;
	memset(&srcImage, 0, sizeof(srcImage));
	Image dstImage;
	memset(&dstImage, 0, sizeof(dstImage));

	// RGB888行宽按4个像素对齐
	srcImage.fmt = RK_FORMAT_RGB_888;
	srcImage.width = src_w;
	srcImage.height = src_h;
	srcImage.hor_stride = (src_w + 3) & ~3;
	srcImage.ver_stride = src_h;
	srcImage.rotation = HAL_TRANSFORM_ROT_0;
	srcImage.fd = -1;

	dstImage.fmt = RK_FORMAT_RGB_888;
	dstImage.width = dst_w;
	dstImage.height = dst_h;
	dstImage.hor_stride = (dst_w + 3) & ~3;
	dstImage.ver_stride = dst_h;
	dstImage.rotation = HAL_TRANSFORM_ROT_0;
	dstImage.fd = -1;

	// 为RGA申请连续内存，通过fd传递图像
	size_t src_size = (size_t)srcImage.hor_stride * src_h * 3;
	size_t dst_size = (size_t)dstImage.hor_stride * dst_h * 3;
	if (alloc_dmabuf(src_size, &srcImage.fd, &src_buf) != 0 ||
	    alloc_dmabuf(dst_size, &dstImage.fd, &dst_buf) != 0) {
		perror("申请DMA缓冲区失败");
		goto cleanup;
	}

	if (dma_sync(srcImage.fd, DMA_BUF_SYNC_START | DMA_BUF_SYNC_WRITE) != 0) {
		perror("同步源图像失败");
		goto cleanup;
	}
	for (int i = 0; i < src_h; i++) {
		memcpy((unsigned char *)src_buf + (size_t)i * srcImage.hor_stride * 3,
		       pixels + (size_t)i * src_w * 3, src_w * 3);
	}
	if (dma_sync(srcImage.fd, DMA_BUF_SYNC_END | DMA_BUF_SYNC_WRITE) != 0) {
		perror("同步源图像失败");
		goto cleanup;
	}

	// 使用RGA将宽高各缩小一半
	if (srcImg_ConvertTo_dstImg(&dstImage, &srcImage) != 0) {
		fprintf(stderr, "RGA缩放失败\n");
		goto cleanup;
	}

	// 去掉行尾填充，复用原图内存保存结果
	if (dma_sync(dstImage.fd, DMA_BUF_SYNC_START | DMA_BUF_SYNC_READ) != 0) {
		perror("同步目标图像失败");
		goto cleanup;
	}
	for (int i = 0; i < dst_h; i++) {
		memcpy(pixels + (size_t)i * dst_w * 3,
		       (unsigned char *)dst_buf + (size_t)i * dstImage.hor_stride * 3, dst_w * 3);
	}
	if (dma_sync(dstImage.fd, DMA_BUF_SYNC_END | DMA_BUF_SYNC_READ) != 0) {
		perror("同步目标图像失败");
		goto cleanup;
	}

	if (!stbi_write_jpg("resize.jpeg", dst_w, dst_h, 3, pixels, 95)) {
		fprintf(stderr, "保存resize.jpeg失败\n");
		goto cleanup;
	}
	printf("resize.jpeg width=%d height=%d\n", dst_w, dst_h);
	ret = 0;

cleanup:
	if (srcImage.fd >= 0) {
		munmap(src_buf, src_size);
		close(srcImage.fd);
	}
	if (dstImage.fd >= 0) {
		munmap(dst_buf, dst_size);
		close(dstImage.fd);
	}
	stbi_image_free(pixels);
	return ret;
}
