/*
 * Copyright © 2008-2014 Stéphane Raimbault <stephane.raimbault@gmail.com>
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include <stdio.h>
#ifndef _MSC_VER
#include <unistd.h>
#endif
#include <errno.h>

#include <modbus.h>

int main(void)
{
    int s = -1;
    int ret = -1;
    modbus_t *ctx;
    modbus_mapping_t *mb_mapping;

    ctx = modbus_new_tcp("127.0.0.1", 1502);
    if (ctx == NULL) {
        fprintf(stderr, "创建TCP实例失败：%s\n", modbus_strerror(errno));
        return -1;
    }
    /* modbus_set_debug(ctx, TRUE); */

    /* 创建线圈和寄存器映射 */
    mb_mapping = modbus_mapping_new(500, 500, 500, 500);
    if (mb_mapping == NULL) {
        fprintf(stderr, "创建映射失败：%s\n", modbus_strerror(errno));
        modbus_free(ctx);
        return -1;
    }

    /* 等待本机主机连接 */
    s = modbus_tcp_listen(ctx, 1);
    if (s == -1) {
        fprintf(stderr, "监听失败：%s\n", modbus_strerror(errno));
        goto cleanup;
    }
    printf("TCP从机正在监听 127.0.0.1:1502\n");
    if (modbus_tcp_accept(ctx, &s) == -1) {
        fprintf(stderr, "接受连接失败：%s\n", modbus_strerror(errno));
        goto cleanup;
    }

    /* 接收请求并回复 */
    for (;;) {
        uint8_t query[MODBUS_TCP_MAX_ADU_LENGTH];
        int rc;

        rc = modbus_receive(ctx, query);
        if (rc > 0) {
            if (modbus_reply(ctx, query, rc, mb_mapping) == -1) {
                fprintf(stderr, "回复失败：%s\n", modbus_strerror(errno));
                break;
            }
        } else if (rc == -1) {
            if (errno == ECONNRESET) {
                printf("主机已断开连接\n");
                ret = 0;
            } else {
                fprintf(stderr, "接收失败：%s\n", modbus_strerror(errno));
            }
            break;
        }
    }

cleanup:
    if (s != -1) {
        close(s);
    }
    modbus_mapping_free(mb_mapping);
    modbus_close(ctx);
    modbus_free(ctx);

    return ret;
}
