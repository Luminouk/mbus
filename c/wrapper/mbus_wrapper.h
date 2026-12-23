#ifndef MBUS_WRAPPER_H
#define MBUS_WRAPPER_H

#include "dds/dds.h"
#include <stdlib.h>

/**
 * @brief Topic 的收发规则。
 */
typedef enum { RULE_PUB = 0, RULE_SUB, RULE_PUB_SUB } topic_rule_t;

/**
 * @brief Mbus 上下文句柄。
 */
typedef struct mbus_handle_t mbus_handle_t;

/**
 * @brief Mbus Topic 句柄。
 */
typedef struct mbus_topic_handle_t mbus_topic_handle_t;

/**
 * @brief Topic 监听回调函数。
 *
 * @param topic_handle 触发回调的 Topic 句柄。
 */
typedef void (*listener_callback_t)(const mbus_topic_handle_t *topic_handle);

/**
 * @brief Topic 注册配置。
 */
typedef struct
{
    const char *topic_name;                   /** Topic 名称。 */
    const dds_topic_descriptor_t *descriptor; /** Topic 对应的 DDS 描述符。 */
    const char *qos_name;                     /** QoS 配置名称。 */
    topic_rule_t rules;                       /** Topic 的收发规则。 */
    listener_callback_t listener_callback; /** 数据到达时触发的回调函数，可为 NULL。 */
} mbus_topic_config_t;

/**
 * @brief 创建 Mbus 上下文。
 *
 * @param domain_id DDS Domain ID。
 * @param cfg_xml_path CycloneDDS 配置文件路径，可为 NULL。
 * @param qos_xml_path QoS XML 文件路径，可为 NULL。
 * @return 创建成功返回 Mbus 句柄，失败返回 NULL。
 */
mbus_handle_t *mbus_create(uint32_t domain_id, const char *cfg_xml_path, const char *qos_xml_path);

/**
 * @brief 销毁 Mbus 上下文并释放相关资源。
 *
 * @param handle Mbus 句柄。
 */
void mbus_destroy(mbus_handle_t *handle);

/**
 * @brief 注册一个 Topic。
 *
 * @param handle Mbus 句柄。
 * @param topic_node Topic 配置。
 * @return 注册成功返回 Topic 句柄，失败返回 NULL。
 */
mbus_topic_handle_t *mbus_register_topic(mbus_handle_t *handle, mbus_topic_config_t *topic_node);

/**
 * @brief 注销一个已注册的 Topic。
 *
 * @param handle Mbus 句柄。
 * @param topic 需要注销的 Topic 句柄地址。
 * @return 成功返回 0，失败返回 -1，成功后会将调用方的 Topic 指针置为 NULL。
 */
int mbus_unregister_topic(mbus_handle_t *handle, mbus_topic_handle_t **topic);

/**
 * @brief 向指定 Topic 写入一条数据。
 *
 * @param topic Topic 句柄。
 * @param data 待发送的数据指针。
 * @return 成功返回 0，失败返回负值或 DDS 错误码。
 */
int mbus_topic_write(const mbus_topic_handle_t *topic, const void *data);

/**
 * @brief 从指定 Topic 读取数据样本。
 *
 * @param topic Topic 句柄。
 * @param data 输出数据指针数组。
 * @param infos 输出样本信息数组。
 * @param size 期望读取的最大样本数。
 * @return 返回实际读取到的样本数，失败返回负值或 DDS 错误码。
 */
int mbus_topic_take(const mbus_topic_handle_t *topic, void **data, dds_sample_info_t *infos,
                    uint32_t size);

/**
 * @brief 归还通过 mbus_topic_take 获取的 loan 数据。
 *
 * @param topic Topic 句柄。
 * @param data 需要归还的数据指针数组。
 * @param size 归还的样本数量。
 * @return 成功返回 0，失败返回负值或 DDS 错误码。
 */
int mbus_topic_take_return(const mbus_topic_handle_t *topic, void **data, uint32_t size);

/**
 * @brief 以 CDR 形式读取一条 Topic 数据。
 *
 * @param topic Topic 句柄。
 * @param buf 用户提供的 CDR 数据缓存。
 * @param buf_len 缓存大小，单位为字节。
 * @param actual_len 实际读取到的 CDR 数据长度。
 * @return 成功返回读取结果，失败返回负值或 DDS 错误码。
 */
int mbus_topic_take_cdr(const mbus_topic_handle_t *topic, uint8_t *buf, uint32_t buf_len,
                        uint32_t *actual_len);

#endif // MBUS_WRAPPER_H