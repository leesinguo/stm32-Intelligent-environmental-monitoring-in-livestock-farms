#include "stm32f10x.h"
#include "esp8266.h"
#include "onenet.h"
#include "mqttkit.h"
#include "base64.h"
#include "hmac_sha1.h"
#include "usart.h"
#include "delay.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include "cJSON.h"

// =================【配置参数】=================
#define PROID           "5F3rY4Bt6o"
#define ACCESS_KEY      "eytjKe+1gd8Ji4eXz1VnG+8LdT+tP2nTt8/1ZVvVNfE="
#define DEVICE_NAME     "D1"

char g_reply_id[64] = {0};       
volatile uint8_t g_need_reply = 0; 

// =================【外部变量引用】=================
// 必须与 main.c 中定义的变量类型完全一致
extern u8 temp, humi;
extern u16 val_mq2;     
extern u16 light_val;   // 光照强度 (0-100%)

extern u8 limit_temp;
extern u16 limit_mq2; 
extern u16 limit_light; // 光照下限阈值

// 声明外部连接函数，用于重连
extern _Bool OneNet_DevLink(void);

// =================【底层加密与连接逻辑】=================
static unsigned char OTA_UrlEncode(char *sign) {
    char sign_t[40];
    unsigned char i = 0, j = 0;
    unsigned char sign_len = strlen(sign);
    if(sign == NULL || sign_len < 28) return 1;
    for(; i < sign_len; i++) { sign_t[i] = sign[i]; sign[i] = 0; }
    sign_t[i] = 0;
    for(i = 0, j = 0; i < sign_len; i++) {
        switch(sign_t[i]) {
            case '+': strcat(sign + j, "%2B"); j += 3; break;
            case ' ': strcat(sign + j, "%20"); j += 3; break;
            case '/': strcat(sign + j, "%2F"); j += 3; break;
            case '?': strcat(sign + j, "%3F"); j += 3; break;
            case '%': strcat(sign + j, "%25"); j += 3; break;
            case '#': strcat(sign + j, "%23"); j += 3; break;
            case '&': strcat(sign + j, "%26"); j += 3; break;
            case '=': strcat(sign + j, "%3D"); j += 3; break;
            default:  sign[j] = sign_t[i]; j++; break;
        }
    }
    sign[j] = 0;
    return 0;
}

#define METHOD "sha1"
static unsigned char OneNET_Authorization(char *ver, char *res, unsigned int et, char *access_key, char *dev_name, char *authorization_buf, unsigned short authorization_buf_len, _Bool flag) {
    size_t olen = 0;
    char sign_buf[64], hmac_sha1_buf[64], access_key_base64[64], string_for_signature[128];
    if(ver == NULL || res == NULL || et < 1564562581 || access_key == NULL || authorization_buf == NULL || authorization_buf_len < 120) return 1;
    memset(access_key_base64, 0, sizeof(access_key_base64));
    BASE64_Decode((unsigned char *)access_key_base64, sizeof(access_key_base64), &olen, (unsigned char *)access_key, strlen(access_key));
    memset(string_for_signature, 0, sizeof(string_for_signature));
    if(flag) snprintf(string_for_signature, sizeof(string_for_signature), "%d\n%s\nproducts/%s\n%s", et, METHOD, res, ver);
    else snprintf(string_for_signature, sizeof(string_for_signature), "%d\n%s\nproducts/%s/devices/%s\n%s", et, METHOD, res, dev_name, ver);
    memset(hmac_sha1_buf, 0, sizeof(hmac_sha1_buf));
    hmac_sha1((unsigned char *)access_key_base64, strlen(access_key_base64), (unsigned char *)string_for_signature, strlen(string_for_signature), (unsigned char *)hmac_sha1_buf);
    olen = 0;
    memset(sign_buf, 0, sizeof(sign_buf));
    BASE64_Encode((unsigned char *)sign_buf, sizeof(sign_buf), &olen, (unsigned char *)hmac_sha1_buf, strlen(hmac_sha1_buf));
    OTA_UrlEncode(sign_buf);
    if(flag) snprintf(authorization_buf, authorization_buf_len, "version=%s&res=products%%2F%s&et=%d&method=%s&sign=%s", ver, res, et, METHOD, sign_buf);
    else snprintf(authorization_buf, authorization_buf_len, "version=%s&res=products%%2F%s%%2Fdevices%%2F%s&et=%d&method=%s&sign=%s", ver, res, dev_name, et, METHOD, sign_buf);
    return 0;
}

_Bool OneNet_DevLink(void) {
    MQTT_PACKET_STRUCTURE mqttPacket = {NULL, 0, 0, 0};
    unsigned char *dataPtr;
    char authorization_buf[256];
    _Bool status = 1;
    OneNET_Authorization("2018-10-31", PROID, 1956499200, ACCESS_KEY, DEVICE_NAME, authorization_buf, sizeof(authorization_buf), 0);
    UsartPrintf(USART_DEBUG, "OneNET_DevLink\r\n");
    if(MQTT_PacketConnect(PROID, authorization_buf, DEVICE_NAME, 300, 1, MQTT_QOS_LEVEL0, NULL, NULL, 0, &mqttPacket) == 0) {
        ESP8266_SendData(mqttPacket._data, mqttPacket._len);
        dataPtr = ESP8266_GetIPD(250);
        if(dataPtr != NULL) {
            if(MQTT_UnPacketRecv(dataPtr) == MQTT_PKT_CONNACK) {
                switch(MQTT_UnPacketConnectAck(dataPtr)) {
                    case 0: UsartPrintf(USART_DEBUG, "Connect OK\r\n"); status = 0; break;
                    default: UsartPrintf(USART_DEBUG, "Connect Failed: %d\r\n", MQTT_UnPacketConnectAck(dataPtr)); break;
                }
            }
        }
        MQTT_DeleteBuffer(&mqttPacket);
    }
    return status;
}

void OneNET_Publish(const char *topic, const char *msg) {
    MQTT_PACKET_STRUCTURE mqtt_packet = {NULL, 0, 0, 0};
    if(MQTT_PacketPublish(MQTT_PUBLISH_ID, topic, msg, strlen(msg), MQTT_QOS_LEVEL0, 0, 1, &mqtt_packet) == 0) {
        ESP8266_SendData(mqtt_packet._data, mqtt_packet._len);
        MQTT_DeleteBuffer(&mqtt_packet);
    }
}

void OneNET_Subscribe(void) {
    MQTT_PACKET_STRUCTURE mqtt_packet = {NULL, 0, 0, 0};
    char topic_buf[128];
    const char *topic = topic_buf;
    snprintf(topic_buf, sizeof(topic_buf), "$sys/%s/%s/thing/property/set", PROID, DEVICE_NAME);
    if(MQTT_PacketSubscribe(MQTT_SUBSCRIBE_ID, MQTT_QOS_LEVEL0, &topic, 1, &mqtt_packet) == 0) {
        ESP8266_SendData(mqtt_packet._data, mqtt_packet._len);
        MQTT_DeleteBuffer(&mqtt_packet);
    }
}

// =================【核心业务逻辑】=================

// 1. 打包上传数据到云端 (精简版：温度、湿度、烟雾、光照 + 3个阈值)
unsigned char OneNet_FillBuf(char *buf) {
    char text[64];
    memset(text, 0, sizeof(text));
    strcpy(buf, "{\"id\":\"123\",\"params\":{");
    
    // --- 传感器数值 ---
    sprintf(text, "\"temp\":{\"value\":%d},", temp);         strcat(buf, text);
    sprintf(text, "\"humi\":{\"value\":%d},", humi);         strcat(buf, text);
    sprintf(text, "\"mq2\":{\"value\":%d},", val_mq2);       strcat(buf, text);
    sprintf(text, "\"light\":{\"value\":%d},", light_val);   strcat(buf, text);

    // --- 阈值回传 ---
    sprintf(text, "\"limit_temp\":{\"value\":%d},", limit_temp);   strcat(buf, text);
    sprintf(text, "\"limit_mq2\":{\"value\":%d},", limit_mq2);     strcat(buf, text);
    
    // 注意：最后一行数据末尾【千万不要加逗号】，否则 JSON 格式报错
    sprintf(text, "\"limit_light\":{\"value\":%d}", limit_light);  strcat(buf, text);
    
    strcat(buf, "}}");
    return strlen(buf);
}

void OneNet_SendData(void) {
    char buf[512];
    char topic[128];
    memset(buf, 0, sizeof(buf));
    if(OneNet_FillBuf(buf)) {
        snprintf(topic, sizeof(topic), "$sys/%s/%s/thing/property/post", PROID, DEVICE_NAME);
        OneNET_Publish(topic, buf);
    }
}

// 2. 解析云端下发的命令 (如下发修改阈值)
void OneNet_RevPro(unsigned char *cmd) {
    char *req_payload = NULL;
    char *cmdid_topic = NULL;
    unsigned short topic_len = 0, req_len = 0;
    unsigned char qos = 0, type = 0;
    static unsigned short pkt_id = 0;
    short result = 0;
    cJSON *raw_json, *params_json, *item, *id_json;

    type = MQTT_UnPacketRecv(cmd);
    switch(type) {
        case MQTT_PKT_PUBLISH: 
            result = MQTT_UnPacketPublish(cmd, &cmdid_topic, &topic_len, &req_payload, &req_len, &qos, &pkt_id);
            if(result == 0) {
                raw_json = cJSON_Parse(req_payload);
                if(raw_json != NULL) {
                    params_json = cJSON_GetObjectItem(raw_json, "params");
                    if(params_json != NULL) {
                        // 解析云端下发的阈值修改
                        item = cJSON_GetObjectItem(params_json, "limit_temp"); 
                        if(item != NULL) limit_temp = item->valueint;
                        
                        item = cJSON_GetObjectItem(params_json, "limit_mq2"); 
                        if(item != NULL) limit_mq2 = item->valueint;
                        
                        // 解析云端下发的光照下限阈值
                        item = cJSON_GetObjectItem(params_json, "limit_light"); 
                        if(item != NULL) limit_light = item->valueint;
                    }
                    
                    // 回复云端 (OneNet 物模型必须回复，否则会判定下发超时)
                    id_json = cJSON_GetObjectItem(raw_json, "id");
                    if(id_json != NULL) {
                        memset(g_reply_id, 0, sizeof(g_reply_id));
                        if(id_json->type == cJSON_String) snprintf(g_reply_id, sizeof(g_reply_id), "%s", id_json->valuestring);
                        else if(id_json->type == cJSON_Number) snprintf(g_reply_id, sizeof(g_reply_id), "%d", id_json->valueint);
                        g_need_reply = 1; 
                    }
                    cJSON_Delete(raw_json);
                }
            }
            break;
        case MQTT_PKT_PUBACK: break;
        default: result = -1; break;
    }
    ESP8266_Clear();
    if(result == -1) return;
    if(type == MQTT_PKT_CMD || type == MQTT_PKT_PUBLISH) {
        MQTT_FreeBuffer(cmdid_topic);
        MQTT_FreeBuffer(req_payload);
    }
}