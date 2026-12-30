#include <stdio.h>
#include <errno.h>
#include <unistd.h>

#include <modbus.h>

#define DEVICE          "/dev/ttyS3"
#define SERVER_ID       17
#define ADDRESS_START    0
#define NB_REGISTERS     3

int main(void)
{
    modbus_t *ctx;
    int rc;
    int i;
    int ret = -1;
    uint16_t tab_rq_registers[NB_REGISTERS] = {100, 200, 300};
    uint16_t tab_rp_registers[NB_REGISTERS];

    /* UART3连接PC模拟从机 */
    ctx = modbus_new_rtu(DEVICE, 19200, 'N', 8, 1);
    if (ctx == NULL) {
        fprintf(stderr, "创建RTU实例失败：%s\n", modbus_strerror(errno));
        return -1;
    }
    /* modbus_set_debug(ctx, TRUE); */

    if (modbus_set_slave(ctx, SERVER_ID) == -1) {
        fprintf(stderr, "设置从机地址失败：%s\n", modbus_strerror(errno));
        modbus_free(ctx);
        return -1;
    }
    if (modbus_connect(ctx) == -1) {
        fprintf(stderr, "打开%s失败：%s\n", DEVICE, modbus_strerror(errno));
        modbus_free(ctx);
        return -1;
    }
    printf("RTU主机：%s，19200 8N1，从机地址：%d\n", DEVICE, SERVER_ID);

    /* 写入保持寄存器，功能码0x10 */
    rc = modbus_write_registers(ctx, ADDRESS_START, NB_REGISTERS, tab_rq_registers);
    if (rc != NB_REGISTERS) {
        fprintf(stderr, "写入失败：%s\n", modbus_strerror(errno));
        goto cleanup;
    }

    /* 预留RTU帧间隔 */
    usleep(5000);

    /* 读回并校验，功能码0x03 */
    rc = modbus_read_registers(ctx, ADDRESS_START, NB_REGISTERS, tab_rp_registers);
    if (rc != NB_REGISTERS) {
        fprintf(stderr, "读取失败：%s\n", modbus_strerror(errno));
        goto cleanup;
    }

    for (i = 0; i < NB_REGISTERS; i++) {
        printf("寄存器[%d] 写入：%u，读回：%u\n", ADDRESS_START + i,
               tab_rq_registers[i], tab_rp_registers[i]);
        if (tab_rq_registers[i] != tab_rp_registers[i]) {
            fprintf(stderr, "寄存器数据不一致\n");
            goto cleanup;
        }
    }
    ret = 0;

cleanup:
    printf("Test: %s\n", ret == 0 ? "SUCCESS" : "FAIL");
    modbus_close(ctx);
    modbus_free(ctx);
    return ret;
}
