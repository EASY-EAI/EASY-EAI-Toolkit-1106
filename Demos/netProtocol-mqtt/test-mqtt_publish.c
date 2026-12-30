#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <mosquitto.h>

#define BROKER_ADDRESS "127.0.0.1"  // 本机代理地址
#define PORT 1883                   // 代理端口
#define KEEP_ALIVE 60               // 心跳间隔

static bool published = false;

void on_connect(struct mosquitto *mosq, void *userdata, int rc) {
    const char *payload = "Hello, Mosquitto!";
    const char *topic01 = "test/Easy-Eai-01";
    int qos = 1;

    if (rc) {
        fprintf(stderr, "连接失败：%s\n", mosquitto_connack_string(rc));
        return;
    }
    printf("连接成功\n");

    // 连接成功后发布消息
    rc = mosquitto_publish(mosq, NULL, topic01, strlen(payload), payload, qos, false);
    if (rc != MOSQ_ERR_SUCCESS) {
        fprintf(stderr, "消息发布失败：%s\n", mosquitto_strerror(rc));
        mosquitto_disconnect(mosq);
    }
}

void on_publish(struct mosquitto *mosq, void *userdata, int mid) {
    printf("消息发送成功，mid=%d\n", mid);
    published = true;
}

int main(int argc, char *argv[]) {
    int rc = -1;
    struct mosquitto *mosq = NULL;

    mosquitto_lib_init();   // 初始化客户端库

    mosq = mosquitto_new("publish_client", true, NULL);   // 创建客户端
    if (!mosq) {
        fprintf(stderr, "创建客户端失败\n");
        goto cleanup;
    }

    // 设置回调函数
    mosquitto_connect_callback_set(mosq, on_connect);
    mosquitto_publish_callback_set(mosq, on_publish);

    // 连接本机代理
    rc = mosquitto_connect(mosq, BROKER_ADDRESS, PORT, KEEP_ALIVE);
    if (rc != MOSQ_ERR_SUCCESS) {
        fprintf(stderr, "连接失败：%s\n", mosquitto_strerror(rc));
        goto cleanup;
    }

    // 等待代理确认消息
    for (int i = 0; i < 10 && !published; ++i) {
        rc = mosquitto_loop(mosq, 1000, 1);
        if (rc != MOSQ_ERR_SUCCESS) {
            fprintf(stderr, "通信失败：%s\n", mosquitto_strerror(rc));
            goto cleanup;
        }
    }
    if (!published) {
        fprintf(stderr, "等待消息确认超时\n");
        rc = -1;
    }

cleanup:
    if (mosq) {
        mosquitto_disconnect(mosq);
        mosquitto_destroy(mosq);
    }
    mosquitto_lib_cleanup();
    return rc;
}
