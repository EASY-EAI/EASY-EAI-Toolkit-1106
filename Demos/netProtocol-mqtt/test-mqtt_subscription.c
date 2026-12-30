#include <stdio.h>
#include <stdlib.h>
#include <mosquitto.h>

#define BROKER_ADDRESS "127.0.0.1"  // 本机代理地址
#define PORT 1883                   // 代理端口
#define KEEP_ALIVE 60               // 心跳间隔

void on_connect(struct mosquitto *mosq, void *userdata, int rc) {
    const char *topic01 = "test/Easy-Eai-01";
    const char *topic02 = "test/Easy-Eai-02";
    int qos = 1;

    if (rc) {
        fprintf(stderr, "连接失败：%s\n", mosquitto_connack_string(rc));
        return;
    }
    printf("连接成功\n");

    // 每次连接成功后订阅两个主题
    rc = mosquitto_subscribe(mosq, NULL, topic01, qos);
    if (rc == MOSQ_ERR_SUCCESS) {
        rc = mosquitto_subscribe(mosq, NULL, topic02, qos);
    }
    if (rc != MOSQ_ERR_SUCCESS) {
        fprintf(stderr, "订阅失败：%s\n", mosquitto_strerror(rc));
        mosquitto_disconnect(mosq);
    }
}

void on_disconnect(struct mosquitto *mosq, void *userdata, int rc) {
    printf("断开连接\n");
}

void on_subscribe(struct mosquitto *mosq, void *userdata, int mid, int qos_count, const int *granted_qos) {
    if (qos_count == 1 && granted_qos[0] <= 2) {
        printf("订阅成功，mid=%d\n", mid);
    } else {
        fprintf(stderr, "订阅失败，mid=%d\n", mid);
    }
}

void on_message(struct mosquitto *mosq, void *userdata, const struct mosquitto_message *message) {
    printf("收到消息：\n");
    printf("主题：%s\n", message->topic);
    printf("消息：%.*s\n", message->payloadlen, message->payload ? (char *)message->payload : "");
}

int main(int argc, char *argv[]) {
    int rc = -1;
    struct mosquitto *mosq = NULL;

    mosquitto_lib_init();   // 初始化客户端库

    mosq = mosquitto_new("subscription_client", true, NULL);   // 创建客户端
    if (!mosq) {
        fprintf(stderr, "创建客户端失败\n");
        goto cleanup;
    }

    // 设置回调函数
    mosquitto_connect_callback_set(mosq, on_connect);
    mosquitto_disconnect_callback_set(mosq, on_disconnect);
    mosquitto_subscribe_callback_set(mosq, on_subscribe);
    mosquitto_message_callback_set(mosq, on_message);

    // 连接本机代理
    rc = mosquitto_connect(mosq, BROKER_ADDRESS, PORT, KEEP_ALIVE);
    if (rc != MOSQ_ERR_SUCCESS) {
        fprintf(stderr, "连接失败：%s\n", mosquitto_strerror(rc));
        goto cleanup;
    }

    // 循环接收消息
    rc = mosquitto_loop_forever(mosq, -1, 1);

cleanup:
    if (mosq) {
        mosquitto_disconnect(mosq);
        mosquitto_destroy(mosq);
    }
    mosquitto_lib_cleanup();
    return rc;
}
