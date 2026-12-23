#include "control_dds_prot.h"
#include "../wrapper/mbus_wrapper.h"

#include <mbus_topics.h>

#include <stdint.h>
#include <stdio.h>
#include <sys/types.h>

/* Topic + QoS names come from the shared registry (mbus_topics.h). */
#define DDS_DOMAIN_ID            0
#define MAX_SAMPLES              1

static mbus_handle_t *mbus_handle = NULL;
static mbus_topic_handle_t *control_topic = NULL;
static mbus_topic_handle_t *debug_topic = NULL;

static void control_dds_print_control(const RobotControl_Control *data)
{
    if (data == NULL) return;

    printf("mode=%d\n", data->mode);
    printf("Body attitude: roll=%.2f, pitch=%.2f, yaw=%.2f\n", data->body.attitude.roll,
           data->body.attitude.pitch, data->body.attitude.yaw);
    printf("Body linear velocity: x=%.2f, y=%.2f, z=%.2f\n", data->body.linear_velocity.x,
           data->body.linear_velocity.y, data->body.linear_velocity.z);
    printf("Body angular velocity: x=%.2f, y=%.2f, z=%.2f\n", data->body.angular_velocity.x,
           data->body.angular_velocity.y, data->body.angular_velocity.z);
    if (data->left_gripper != NULL && data->left_gripper->is_valid) {
        printf("Left gripper attitude: roll=%.2f, pitch=%.2f, yaw=%.2f\n",
               data->left_gripper->attitude.roll, data->left_gripper->attitude.pitch,
               data->left_gripper->attitude.yaw);
        printf("Left gripper linear velocity: x=%.2f, y=%.2f, z=%.2f\n",
               data->left_gripper->linear_velocity.x, data->left_gripper->linear_velocity.y,
               data->left_gripper->linear_velocity.z);
        printf("Left gripper opening: %.2f\n", data->left_gripper->opening);
    }
    if (data->right_gripper != NULL && data->right_gripper->is_valid) {
        printf("Right gripper attitude: roll=%.2f, pitch=%.2f, yaw=%.2f\n",
               data->right_gripper->attitude.roll, data->right_gripper->attitude.pitch,
               data->right_gripper->attitude.yaw);
        printf("Right gripper linear velocity: x=%.2f, y=%.2f, z=%.2f\n",
               data->right_gripper->linear_velocity.x, data->right_gripper->linear_velocity.y,
               data->right_gripper->linear_velocity.z);
        printf("Right gripper opening: %.2f\n", data->right_gripper->opening);
    }
    printf("Body height: %.2f\n", data->body.height);
}

static void control_dds_print_cdr(const uint8_t *cdr_data, uint32_t cdr_data_len)
{
    printf("Received CDR data, length=%d,data= \n", cdr_data_len);
    for (uint32_t i = 0; i < cdr_data_len; i++) {
        printf("%02x ", cdr_data[i]);
    }
    printf("\r\n");
}

static void control_dds_print_debug(const RobotControl_Debug *data)
{
    if (data == NULL) return;

    printf("[debug] time_stamp=%.2f\n", data->time_stamp);
}

static void control_callback(const mbus_topic_handle_t *topic_handle)
{
    void *buf[MAX_SAMPLES] = {NULL};
    dds_sample_info_t si[MAX_SAMPLES];

    int ret = mbus_topic_take(topic_handle, (void **)buf, si, MAX_SAMPLES);
    if (ret > 0) {
        control_dds_print_control(buf[0]);
    }
    mbus_topic_take_return(topic_handle, buf, MAX_SAMPLES);
}

static void debug_callback(const mbus_topic_handle_t *topic_handle)
{
    void *buf[MAX_SAMPLES] = {NULL};
    dds_sample_info_t si[MAX_SAMPLES];

    int ret = mbus_topic_take(topic_handle, (void **)buf, si, MAX_SAMPLES);
    if (ret > 0) {
        // Process
        control_dds_print_debug(buf[0]);
    }
    mbus_topic_take_return(topic_handle, buf, MAX_SAMPLES);
}

int control_dds_init(void)
{
    mbus_handle = mbus_create(DDS_DOMAIN_ID, NULL, NULL);
    if(mbus_handle == NULL)
        return -1;

    mbus_topic_config_t control_cfg = {
        .topic_name = MBUS_TOPIC_ROBOT_CONTROL_COMMAND,
        .descriptor = &RobotControl_Control_desc,
        .qos_name = MBUS_QOS_ROBOT_CONTROL_COMMAND,
        .rules = RULE_PUB_SUB,
        .listener_callback = NULL,
    };
    control_topic = mbus_register_topic(mbus_handle, &control_cfg);
    if(control_topic == NULL)
        return -2;

    mbus_topic_config_t debug_cfg = {
        .topic_name = MBUS_TOPIC_ROBOT_CONTROL_DEBUG,
        .descriptor = &RobotControl_Debug_desc,
        .qos_name = MBUS_QOS_ROBOT_CONTROL_DEBUG,
        .rules = RULE_PUB_SUB,
        .listener_callback = debug_callback,
    };
    debug_topic = mbus_register_topic(mbus_handle, &debug_cfg);
    if(debug_topic == NULL)
        return -3;
    // mbus_unregister_topic(mbus_handle, &control_topic);
    // mbus_unregister_topic(mbus_handle, &debug_topic);
    return 0;
}

void control_dds_write_control_test(void)
{
    RobotControl_Control control = {0};
    RobotControl_GripperState left_gripper = {0};
    RobotControl_GripperState right_gripper = {0};

    control.mode = Common_HEXAPOD;
    control.body.attitude.roll = 1.1;
    control.body.attitude.pitch = 2.2;
    control.body.attitude.yaw = 3.3;
    control.body.linear_velocity.x = 4.4;
    control.body.linear_velocity.y = 5.5;
    control.body.linear_velocity.z = 6.6;
    control.body.angular_velocity.x = 7.7;
    control.body.angular_velocity.y = 8.8;
    control.body.angular_velocity.z = 9.9;

    control.left_gripper = &left_gripper;
    control.left_gripper->is_valid = true;
    control.left_gripper->attitude.roll = 10.10;
    control.left_gripper->attitude.pitch = 11.11;
    control.left_gripper->attitude.yaw = 12.12;
    control.left_gripper->linear_velocity.x = 13.13;
    control.left_gripper->linear_velocity.y = 14.14;
    control.left_gripper->linear_velocity.z = 15.15;
    control.left_gripper->opening = 16.16;

    control.right_gripper = &right_gripper;
    control.right_gripper->is_valid = true;
    control.right_gripper->attitude.roll = 17.17;
    control.right_gripper->attitude.pitch = 18.18;
    control.right_gripper->attitude.yaw = 19.19;
    control.right_gripper->linear_velocity.x = 20.20;
    control.right_gripper->linear_velocity.y = 21.21;
    control.right_gripper->linear_velocity.z = 22.22;
    control.right_gripper->opening = 23.23;

    control.body.height = 9.9;

    mbus_topic_write(control_topic, &control);
}

void control_dds_write_debug_test(void)
{
    static double count = 0;
    RobotControl_Debug debug;
    debug.time_stamp = count++;
    mbus_topic_write(debug_topic, &debug);
}

void control_dds_read_control(void)
{
    // 方式1 : Cyclone DDS
    void *buf[MAX_SAMPLES] = {NULL};
    dds_sample_info_t si[MAX_SAMPLES];
    int ret = mbus_topic_take(control_topic, (void **)buf, si, MAX_SAMPLES);
    if (ret > 0) {
        control_dds_print_control(buf[0]);
        mbus_topic_take_return(control_topic, buf, ret);
    }
    

    // 方式2：
    // Mbus_Control c;
    // void *control[MAX_SAMPLES] = {&c};
    // dds_sample_info_t si[MAX_SAMPLES];
    // int ret = mbus_topic_take(control_topic, (void **)control, si, MAX_SAMPLES);
    // if (ret > 0) {
    //     control_dds_print_control(control[0]);
    // }
}

void control_dds_read_control_cdr(void)
{
    uint8_t buf[1024] = {0};
    uint32_t len = 0;
    int ret = mbus_topic_take_cdr(control_topic, buf, sizeof(buf), &len);
    if (ret > 0 && len > 0) {
        control_dds_print_cdr(buf, len);
    }
}
