#include "mbus_wrapper.h"

#include "dds/ddsi/ddsi_serdata.h"
#include "dds/ddsrt/iovec.h"

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#define DDS_CFG_XML_PATH "/etc/mbus/config/mbus_config.xml"
#define DDS_QOS_XML_PATH "/etc/mbus/config/mbus_qos.xml"
#define MAX_TOPIC_NODES 10

typedef struct
{
    const dds_qos_t *dp_qos;
    const dds_qos_t *pub_qos;
    const dds_qos_t *sub_qos;
} common_qos_t;

typedef struct
{
    const dds_qos_t *topic_qos;
    const dds_qos_t *writer_qos;
    const dds_qos_t *reader_qos;
} topic_qos_t;

struct mbus_topic_handle_t
{
    const char *topic_name;
    const dds_topic_descriptor_t *descriptor;
    topic_rule_t rules;
    dds_entity_t topic;
    dds_entity_t writer;
    dds_entity_t reader;
    dds_listener_t *listener;
    listener_callback_t listener_callback;
};

struct mbus_handle_t
{
    dds_entity_t participant;
    dds_entity_t publisher;
    dds_entity_t subscriber;
    const char *qos_xml_path;
    mbus_topic_handle_t *topic_nodes[MAX_TOPIC_NODES];
    uint32_t topic_nodes_len;
};

static void _set_env(const char *cfg_xml_path)
{
    // Parameter Validation
    if (cfg_xml_path == NULL) {
        cfg_xml_path = DDS_CFG_XML_PATH;
        printf("cfg_xml_path is NULL, Use Default configuration\n");
    }

    // Set Environment Variable
    char env_value[1024] = {0};
    snprintf(env_value, sizeof(env_value), "file://%s", cfg_xml_path);
    if (setenv("CYCLONEDDS_URI", env_value, 1) < 0) perror("setenv failed");
}

static dds_return_t _get_common_qos(dds_qos_provider_t *provider, const char *qos_name,
                                    common_qos_t *qos)
{
    dds_return_t ret;

    // Parameter Validation
    if (provider == NULL || qos_name == NULL || qos == NULL) return DDS_RETCODE_BAD_PARAMETER;

    // Initialize QoS Structure
    memset(qos, 0, sizeof(*qos));

    // Get QoS from Provider
    ret = dds_qos_provider_get_qos(provider, DDS_PARTICIPANT_QOS, qos_name, &qos->dp_qos);
    if (ret != DDS_RETCODE_OK) {
        fprintf(stderr, "dds_qos_provider_get_qos for participant qos failed: %s\n",
                dds_strretcode(-ret));
        return ret;
    }
    ret = dds_qos_provider_get_qos(provider, DDS_PUBLISHER_QOS, qos_name, &qos->pub_qos);
    if (ret != DDS_RETCODE_OK) {
        fprintf(stderr, "dds_qos_provider_get_qos for publisher qos failed: %s\n",
                dds_strretcode(-ret));
        return ret;
    }
    ret = dds_qos_provider_get_qos(provider, DDS_SUBSCRIBER_QOS, qos_name, &qos->sub_qos);
    if (ret != DDS_RETCODE_OK) {
        fprintf(stderr, "dds_qos_provider_get_qos for subscriber qos failed: %s\n",
                dds_strretcode(-ret));
        return ret;
    }

    return DDS_RETCODE_OK;
}

static dds_return_t _get_topic_qos(dds_qos_provider_t *provider, const char *qos_name,
                                   topic_qos_t *qos)
{
    dds_return_t ret;

    // Parameter Validation
    if (provider == NULL || qos_name == NULL || qos == NULL) return DDS_RETCODE_BAD_PARAMETER;

    // Initialize QoS Structure
    memset(qos, 0, sizeof(*qos));

    // Get QoS from Provider
    ret = dds_qos_provider_get_qos(provider, DDS_TOPIC_QOS, qos_name, &qos->topic_qos);
    if (ret != DDS_RETCODE_OK) {
        fprintf(stderr, "dds_qos_provider_get_qos for topic qos failed: %s\n",
                dds_strretcode(-ret));
        return ret;
    }
    ret = dds_qos_provider_get_qos(provider, DDS_WRITER_QOS, qos_name, &qos->writer_qos);
    if (ret != DDS_RETCODE_OK) {
        fprintf(stderr, "dds_qos_provider_get_qos for writer qos failed: %s\n",
                dds_strretcode(-ret));
        return ret;
    }
    ret = dds_qos_provider_get_qos(provider, DDS_READER_QOS, qos_name, &qos->reader_qos);
    if (ret != DDS_RETCODE_OK) {
        fprintf(stderr, "dds_qos_provider_get_qos for reader qos failed: %s\n",
                dds_strretcode(-ret));
        return ret;
    }

    return DDS_RETCODE_OK;
}

static bool _topic_owns_writer(const mbus_topic_handle_t *topic)
{
    return topic != NULL && (topic->rules == RULE_PUB || topic->rules == RULE_PUB_SUB);
}

static bool _topic_owns_reader(const mbus_topic_handle_t *topic)
{
    return topic != NULL && (topic->rules == RULE_SUB || topic->rules == RULE_PUB_SUB);
}

static mbus_topic_handle_t *_find_topic_node_by_name(mbus_handle_t *handle, const char *topic_name,
                                             uint32_t *topic_index)
{
    // Parameter Validation
    if (handle == NULL || topic_name == NULL) return NULL;

    // Search for the topic in the handle's topic nodes
    for (uint32_t i = 0; i < handle->topic_nodes_len; i++) {
        if (handle->topic_nodes[i] != NULL &&
            strcmp(handle->topic_nodes[i]->topic_name, topic_name) == 0) {
            if (topic_index != NULL) *topic_index = i;
            return handle->topic_nodes[i];
        }
    }

    return NULL;
}

static mbus_topic_handle_t *_find_topic_node_by_handle(mbus_handle_t *handle,
                                                       const mbus_topic_handle_t *topic,
                                                       uint32_t *topic_index)
{
    if (handle == NULL || topic == NULL) return NULL;

    for (uint32_t i = 0; i < handle->topic_nodes_len; i++) {
        if (handle->topic_nodes[i] == topic) {
            if (topic_index != NULL) *topic_index = i;
            return handle->topic_nodes[i];
        }
    }

    return NULL;
}

static void _destroy_topic_handle(mbus_topic_handle_t *topic)
{
    // Parameter Validation
    if (topic == NULL) return;

    if (topic->writer > 0) dds_delete(topic->writer);
    if (topic->reader > 0) dds_delete(topic->reader);
    if (topic->topic > 0) dds_delete(topic->topic);
    if (topic->listener != NULL) dds_delete_listener(topic->listener);
    free(topic);
}

static void _data_available_callback(dds_entity_t reader, void *arg)
{
    mbus_topic_handle_t *topic = (mbus_topic_handle_t *)arg;
    topic->listener_callback(topic);
}

mbus_handle_t *mbus_create(uint32_t domain_id, const char *cfg_xml_path, const char *qos_xml_path)
{
    dds_return_t ret;
    common_qos_t common_qos = {NULL};
    mbus_handle_t *handle = NULL;
    dds_qos_provider_t *provider = NULL;

    // Handle Allocation
    handle = calloc(1, sizeof(*handle));
    if (handle == NULL) {
        fprintf(stderr, "mbus_create calloc failed\n");
        return NULL;
    }

    // Initialize Handle
    handle->participant = -1;
    handle->publisher = -1;
    handle->subscriber = -1;
    if(qos_xml_path != NULL) handle->qos_xml_path = qos_xml_path;
    else handle->qos_xml_path = DDS_QOS_XML_PATH;

    // Set Environment Variable for Configuration XML
    _set_env(cfg_xml_path);

    // Load QoS from XML
    ret = dds_create_qos_provider(handle->qos_xml_path, &provider);
    if (ret != DDS_RETCODE_OK) {
        fprintf(stderr, "dds_create_qos_provider failed: %s\n", dds_strretcode(-ret));
        free(handle);
        return NULL;
    }
    printf("QoS Provider from %s\n", handle->qos_xml_path);
    ret = _get_common_qos(provider, "mbus::common", &common_qos);
    if (ret != DDS_RETCODE_OK) {
        dds_delete_qos_provider(provider);
        free(handle);
        return NULL;
    }

    // Create Participant, Publisher and Subscriber
    handle->participant = dds_create_participant(domain_id, common_qos.dp_qos, NULL);
    if (handle->participant < 0) {
        fprintf(stderr, "dds_create_participant failed: %s\n",
                dds_strretcode(-handle->participant));
        mbus_destroy(handle);
        dds_delete_qos_provider(provider);
        return NULL;
    }
    handle->publisher = dds_create_publisher(handle->participant, common_qos.pub_qos, NULL);
    if (handle->publisher < 0) {
        fprintf(stderr, "dds_create_publisher failed: %s\n", dds_strretcode(-handle->publisher));
        mbus_destroy(handle);
        dds_delete_qos_provider(provider);
        return NULL;
    }
    handle->subscriber = dds_create_subscriber(handle->participant, common_qos.sub_qos, NULL);
    if (handle->subscriber < 0) {
        fprintf(stderr, "dds_create_subscriber failed: %s\n", dds_strretcode(-handle->subscriber));
        mbus_destroy(handle);
        dds_delete_qos_provider(provider);
        return NULL;
    }

    // Clean up QoS Provider
    dds_delete_qos_provider(provider);

    return handle;
}

void mbus_destroy(mbus_handle_t *handle)
{
    // Parameter Validation
    if (handle == NULL) return;

    // Clean up topic nodes
    for (uint32_t i = 0; i < handle->topic_nodes_len; i++) {
        mbus_topic_handle_t *topic = handle->topic_nodes[i];

        if (topic == NULL) continue;

        _destroy_topic_handle(topic);
        handle->topic_nodes[i] = NULL;
    }
    handle->topic_nodes_len = 0;

    // Clean up Subscriber, Publisher and Participant
    if (handle->subscriber > 0) dds_delete(handle->subscriber);
    if (handle->publisher > 0) dds_delete(handle->publisher);
    if (handle->participant > 0) dds_delete(handle->participant);

    // Free Handle
    free(handle);
}

mbus_topic_handle_t *mbus_register_topic(mbus_handle_t *handle, mbus_topic_config_t *topic_node)
{
    mbus_topic_handle_t *topic;
    topic_qos_t qos;
    dds_return_t ret;
    dds_qos_provider_t *provider = NULL;

    // Parameter Validation
    if (handle == NULL || topic_node == NULL || topic_node->topic_name == NULL ||
        topic_node->descriptor == NULL) {
        fprintf(stderr, "handle, topic_name or descriptor is NULL\n");
        return NULL;
    }

    // Check if topic already exists
    topic = _find_topic_node_by_name(handle, topic_node->topic_name, NULL);
    if (topic != NULL) {
        fprintf(stderr, "topic already registered: %s\n", topic_node->topic_name);
        return NULL;
    }

    // Check topic node limit
    if (handle->topic_nodes_len >= MAX_TOPIC_NODES) {
        fprintf(stderr, "topic node limit reached: %u\n", MAX_TOPIC_NODES);
        return NULL;
    }

    // Create Topic Handle
    topic = calloc(1, sizeof(*topic));
    if (topic == NULL) {
        fprintf(stderr, "calloc mbus_topic_handle_t failed\n");
        return NULL;
    }

    // Initialize Topic Handle
    topic->topic_name = topic_node->topic_name;
    topic->descriptor = topic_node->descriptor;
    topic->rules = topic_node->rules;
    topic->listener_callback = topic_node->listener_callback;
    topic->topic = -1;
    topic->writer = -1;
    topic->reader = -1;

    // Load QoS from XML if provided
    ret = dds_create_qos_provider(handle->qos_xml_path, &provider);
    if (ret != DDS_RETCODE_OK) {
        fprintf(stderr, "dds_create_qos_provider failed: %s\n", dds_strretcode(-ret));
        _destroy_topic_handle(topic);
        return NULL;
    }
    ret = _get_topic_qos(provider, topic_node->qos_name, &qos);
    if (ret != DDS_RETCODE_OK) {
        dds_delete_qos_provider(provider);
        _destroy_topic_handle(topic);
        return NULL;
    }

    // Create Topic, Writer and Reader based on rules
    topic->topic = dds_create_topic(handle->participant, topic->descriptor, topic->topic_name,
                                    qos.topic_qos, NULL);
    if (topic->topic < 0) {
        fprintf(stderr, "dds_create_topic failed: %s\n", dds_strretcode(-topic->topic));
        dds_delete_qos_provider(provider);
        _destroy_topic_handle(topic);
        return NULL;
    }
    if (_topic_owns_writer(topic)) {
        topic->writer = dds_create_writer(handle->publisher, topic->topic, qos.writer_qos, NULL);
        if (topic->writer < 0) {
            fprintf(stderr, "dds_create_writer failed: %s\n", dds_strretcode(-topic->writer));
            dds_delete_qos_provider(provider);
            _destroy_topic_handle(topic);
            return NULL;
        }
    }
    if (_topic_owns_reader(topic)) {
        topic->listener = NULL;
        if (topic->listener_callback != NULL) {
            topic->listener = dds_create_listener(topic);
            if (topic->listener == NULL) {
                fprintf(stderr, "dds_create_listener failed\n");
                dds_delete_qos_provider(provider);
                _destroy_topic_handle(topic);
                return NULL;
            }
            dds_lset_data_available(topic->listener, _data_available_callback);
        }

        topic->reader =
            dds_create_reader(handle->subscriber, topic->topic, qos.reader_qos, topic->listener);
        if (topic->reader < 0) {
            fprintf(stderr, "dds_create_reader failed: %s\n", dds_strretcode(-topic->reader));
            dds_delete_qos_provider(provider);
            _destroy_topic_handle(topic);
            return NULL;
        }
    }

    // Add topic to handle's topic nodes
    handle->topic_nodes[handle->topic_nodes_len++] = topic;

    // Clean up QoS Provider
    dds_delete_qos_provider(provider);

    return topic;
}

int mbus_unregister_topic(mbus_handle_t *handle, mbus_topic_handle_t **topic)
{
    uint32_t index;
    mbus_topic_handle_t *registered_topic;

    // Parameter Validation
    if (handle == NULL || topic == NULL || *topic == NULL) {
        fprintf(stderr, "handle or topic is NULL\n");
        return -1;
    }

    registered_topic = _find_topic_node_by_handle(handle, *topic, &index);
    if (registered_topic == NULL) {
        fprintf(stderr, "topic is not registered: %p\n", (void *)*topic);
        return -1;
    }

    _destroy_topic_handle(registered_topic);

    for (uint32_t i = index; i + 1 < handle->topic_nodes_len; i++) {
        handle->topic_nodes[i] = handle->topic_nodes[i + 1];
    }
    handle->topic_nodes[handle->topic_nodes_len - 1] = NULL;
    handle->topic_nodes_len--;
    *topic = NULL;

    return 0;
}

int mbus_topic_write(const mbus_topic_handle_t *topic, const void *data)
{
    dds_return_t ret;

    // Parameter Validation
    if (topic == NULL || data == NULL) {
        fprintf(stderr, "topic or data is NULL\n");
        return -1;
    }

    // Check if topic has a writer
    if (!_topic_owns_writer(topic) || topic->writer < 0) {
        fprintf(stderr, "topic does not have a writer: %s\n", topic->topic_name);
        return -1;
    }

    // Write data to topic
    ret = dds_write(topic->writer, data);
    if (ret != DDS_RETCODE_OK) {
        fprintf(stderr, "dds_write failed: %s\n", dds_strretcode(-ret));
        return ret;
    }

    return 0;
}

int mbus_topic_take(const mbus_topic_handle_t *topic, void **data, dds_sample_info_t *infos,
                    uint32_t size)
{
    // Parameter Validation
    if (topic == NULL || infos == NULL || size == 0) {
        fprintf(stderr, "topic, infos is NULL or size is 0\n");
        return -1;
    }

    // Check if topic has a reader
    if (!_topic_owns_reader(topic) || topic->reader < 0) {
        fprintf(stderr, "topic does not have a reader: %s\n", topic->topic_name);
        return -1;
    }

    // Read data from topic
    dds_return_t ret = dds_take(topic->reader, data, infos, size, size);
    if (ret < 0) {
        fprintf(stderr, "dds_take failed: %s\n", dds_strretcode(-ret));
        return ret;
    }

    // Count valid data samples
    int valid_count = 0;
    for (int i = 0; i < ret; i++) {
        if (infos[i].valid_data) {
            valid_count++;
        }
    }

    return valid_count;
}

int mbus_topic_take_return(const mbus_topic_handle_t *topic, void **data, uint32_t size)
{
    // Parameter Validation
    if (topic == NULL || size == 0) {
        fprintf(stderr, "topic or size is 0\n");
        return -1;
    }

    // Check if topic has a reader
    if (!_topic_owns_reader(topic) || topic->reader < 0) {
        fprintf(stderr, "topic does not have a reader: %s\n", topic->topic_name);
        return -1;
    }

    return dds_return_loan(topic->reader, data, size);
}

int mbus_topic_take_cdr(const mbus_topic_handle_t *topic, uint8_t *buf, uint32_t buf_len,
                        uint32_t *actual_len)
{
    struct ddsi_serdata *cdr_sample = NULL;
    struct ddsi_serdata *ref_sample;
    dds_sample_info_t info;
    ddsrt_iovec_t iov;
    dds_return_t ret;

    // Parameter Validation
    if (topic == NULL || buf == NULL || buf_len == 0 || actual_len == NULL) {
        fprintf(stderr, "topic, buf, buf_len or actual_len is NULL\n");
        return -1;
    }

    // Check if topic has a reader
    if (!_topic_owns_reader(topic) || topic->reader < 0) {
        fprintf(stderr, "topic does not have a reader: %s\n", topic->topic_name);
        return -1;
    }

    // Read CDR data from topic
    ret = dds_takecdr(topic->reader, &cdr_sample, 1, &info, DDS_ANY_SAMPLE_STATE);
    if (ret < 0) {
        fprintf(stderr, "dds_takecdr failed: %s\n", dds_strretcode(-ret));
        return ret;
    }
    if (ret == 0 || !info.valid_data || cdr_sample == NULL) {
        *actual_len = 0;
        ddsi_serdata_unref(cdr_sample);
        return 0;
    }

    // Convert CDR data to serialized reference
    ref_sample = ddsi_serdata_to_ser_ref(cdr_sample, 0, ddsi_serdata_size(cdr_sample), &iov);
    if(ref_sample == NULL) {
        fprintf(stderr, "ddsi_serdata_to_ser_ref failed\n");
        ddsi_serdata_unref(cdr_sample);
        return -1;
    }
    if (iov.iov_len > buf_len) {
        fprintf(stderr, "buf is too small, need %zu bytes\n", iov.iov_len);
        *actual_len = (uint32_t)iov.iov_len;
        ddsi_serdata_to_ser_unref(ref_sample, &iov);
        ddsi_serdata_unref(cdr_sample);
        return -1;
    }

    // Copy CDR data to user buffer
    memcpy(buf, iov.iov_base, iov.iov_len);
    *actual_len = (uint32_t)iov.iov_len;

    // Clean up serialized reference and CDR sample
    ddsi_serdata_to_ser_unref(ref_sample, &iov);
    ddsi_serdata_unref(cdr_sample);
    return 1;
}