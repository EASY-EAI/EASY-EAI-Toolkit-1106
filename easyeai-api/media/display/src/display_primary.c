#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <string.h>
#include <stdio.h>
#include <xf86drm.h>
#include <xf86drmMode.h>
#include <drm_fourcc.h>

#include "display.h"

static int drm_fd = -1;
static uint32_t connector_id, crtc_id, fb_id;
static drmModeModeInfo mode;
static uint32_t blend_plane, blend_property;
static uint64_t saved_blend;

// 查找已连接的屏幕
static int find_screen(drmModeRes *res)
{
    for (int i = 0; i < res->count_connectors; i++) {
        drmModeConnector *conn = drmModeGetConnector(drm_fd, res->connectors[i]);
        if (!conn) {
            continue;
        }
        if (conn->connection == DRM_MODE_CONNECTED && conn->count_modes > 0) {
            connector_id = conn->connector_id;
            mode = conn->modes[0];
            drmModeFreeConnector(conn);
            return 0;
        }
        drmModeFreeConnector(conn);
    }
    return -ENODEV;
}

int display_primary_init(void)
{
    if (drm_fd >= 0) {
        return -EBUSY;
    }

    drm_fd = open("/dev/dri/card0", O_RDWR | O_CLOEXEC);
    if (drm_fd < 0) {
        return -errno;
    }

    // RV1106只有一个显示控制器
    drmModeRes *res = drmModeGetResources(drm_fd);
    if (!res || res->count_crtcs == 0 || find_screen(res) != 0) {
        if (res) {
            drmModeFreeResources(res);
        }
        display_primary_uninit();
        return -ENODEV;
    }
    crtc_id = res->crtcs[0];
    drmModeFreeResources(res);
    return 0;
}

void display_primary_get_size(int *width, int *height)
{
    *width = mode.hdisplay;
    *height = mode.vdisplay;
}

int display_primary_get_refresh(void)
{
    return mode.vrefresh;
}

int display_primary_commit(int dmabuf_fd, int width, int height, DisplayFmt_t format, int pitch)
{
    uint32_t handles[4] = {0}, pitches[4] = {pitch}, offsets[4] = {0};
    uint32_t new_fb;

    if (drm_fd < 0) {
        return -ENODEV;
    }
    if (width != mode.hdisplay || height != mode.vdisplay ||
        (format != DISPLAY_FMT_XRGB8888 && format != DISPLAY_FMT_ARGB8888) || pitch < width * 4) {
        return -EINVAL;
    }

    // 将DMA缓冲区导入DRM
    if (drmPrimeFDToHandle(drm_fd, dmabuf_fd, &handles[0]) != 0) {
        return -errno;
    }

    uint32_t fourcc = format == DISPLAY_FMT_ARGB8888 ? DRM_FORMAT_ARGB8888 : DRM_FORMAT_XRGB8888;
    int ret = drmModeAddFB2(drm_fd, width, height, fourcc,
                            handles, pitches, offsets, &new_fb, 0);
    struct drm_gem_close gem = { .handle = handles[0] };
    drmIoctl(drm_fd, DRM_IOCTL_GEM_CLOSE, &gem);
    if (ret != 0) {
        return ret;
    }

    // 设置显示模式，将整帧送到主图层
    ret = drmModeSetCrtc(drm_fd, crtc_id, new_fb, 0, 0, &connector_id, 1, &mode);
    if (ret != 0) {
        drmModeRmFB(drm_fd, new_fb);
        return ret;
    }
    if (fb_id) {
        drmModeRmFB(drm_fd, fb_id);
    }
    fb_id = new_fb;
    return 0;
}

// 只修改主图层的像素混合模式
void set_alpha_blend_mode(int mode)
{
    if (drm_fd < 0 || (mode != 0 && mode != 1)) {
        return;
    }

    if (drmSetClientCap(drm_fd, DRM_CLIENT_CAP_UNIVERSAL_PLANES, 1) != 0) {
        return;
    }
    drmModePlaneRes *planes = drmModeGetPlaneResources(drm_fd);
    if (!planes) {
        return;
    }

    // 不同驱动的枚举值可能不同，按名称查找
    const char *name = mode == 0 ? "Pre-multiplied" : "Coverage";
    int ret = -ENOTSUP;
    for (uint32_t i = 0; i < planes->count_planes; i++) {
        uint32_t id = planes->planes[i];
        drmModeObjectProperties *props = drmModeObjectGetProperties(drm_fd, id, DRM_MODE_OBJECT_PLANE);
        if (!props) {
            continue;
        }

        int primary = 0;
        uint32_t prop_id = 0;
        uint64_t value = 0, previous = 0;
        for (uint32_t j = 0; j < props->count_props; j++) {
            drmModePropertyRes *prop = drmModeGetProperty(drm_fd, props->props[j]);
            if (!prop) {
                continue;
            }
            if (strcmp(prop->name, "type") == 0) {
                primary = props->prop_values[j] == DRM_PLANE_TYPE_PRIMARY;
            } else if (strcmp(prop->name, "pixel blend mode") == 0) {
                for (int k = 0; k < prop->count_enums; k++) {
                    if (strcmp(prop->enums[k].name, name) == 0) {
                        prop_id = prop->prop_id;
                        value = prop->enums[k].value;
                        previous = props->prop_values[j];
                        break;
                    }
                }
            }
            drmModeFreeProperty(prop);
        }
        drmModeFreeObjectProperties(props);
        if (primary && prop_id) {
            ret = drmModeObjectSetProperty(drm_fd, id, DRM_MODE_OBJECT_PLANE, prop_id, value);
            if (ret == 0 && !blend_property) {
                blend_plane = id;
                blend_property = prop_id;
                saved_blend = previous;
            }
            break;
        }
    }
    drmModeFreePlaneResources(planes);
    if (ret != 0) {
        fprintf(stderr, "设置主图层混合模式失败\n");
    }
}

void display_primary_uninit(void)
{
    if (drm_fd >= 0) {
        if (blend_property) {
            drmModeObjectSetProperty(drm_fd, blend_plane, DRM_MODE_OBJECT_PLANE,
                                     blend_property, saved_blend);
            blend_property = 0;
        }
        if (fb_id) {
            drmModeRmFB(drm_fd, fb_id);
            fb_id = 0;
        }
        close(drm_fd);
        drm_fd = -1;
    }
}
