#include <stdio.h>
#include <unistd.h>
#include "../../c/wrapper/mbus_wrapper.h"
#include "../../c/idl/idl_robot_control.h"

#define DDS_DOMAIN_ID       0
#define MAX_SAMPLES         1
#define C_TOPIC_NAME        "RobotControl_Control_c"
#define CXX_TOPIC_NAME      "RobotControl_Control_cxx"
#define PY_TOPIC_NAME       "RobotControl_Control_py"
#define QOS_NAME            "mbus::RobotControl_Control"
#define QOS_FILE_PATH       "/home/zhang/work/robot/mbus/install/etc/mbus/config/mbus_qos.xml"
#define MBUS_CFG_FILE_PATH  "/home/zhang/work/robot/mbus/install/etc/mbus/config/mbus_config.xml"

static mbus_handle_t *mbus_handle = NULL;
static mbus_topic_handle_t *c_topic = NULL;
static mbus_topic_handle_t *cxx_topic = NULL;
static mbus_topic_handle_t *py_topic = NULL;

static void _send(void)
{
    RobotControl_Control control = {0};
    RobotControl_GripperState left_gripper = {0};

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
    control.body.height = 9.9;

    control.left_gripper = &left_gripper;
    control.left_gripper->is_valid = true;
    control.left_gripper->attitude.roll = 10.10;
    control.left_gripper->attitude.pitch = 11.11;
    control.left_gripper->attitude.yaw = 12.12;
    control.left_gripper->linear_velocity.x = 13.13;
    control.left_gripper->linear_velocity.y = 14.14;
    control.left_gripper->linear_velocity.z = 15.15;
    control.left_gripper->opening = 16.16;

    control.right_gripper = NULL;

    mbus_topic_write(c_topic, &control);
}

static void _recv_print(const RobotControl_Control *data)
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

static void _cxx_recv_callback(const mbus_topic_handle_t *topic_handle)
{
    void *buf[MAX_SAMPLES] = {NULL};
    dds_sample_info_t si[MAX_SAMPLES];

    int ret = mbus_topic_take(topic_handle, (void **)buf, si, MAX_SAMPLES);
    if (ret > 0) {
        printf("Received data from C++ topic:\n");
        _recv_print(buf[0]);
    }
    mbus_topic_take_return(topic_handle, buf, MAX_SAMPLES);
}

static void _py_recv_callback(const mbus_topic_handle_t *topic_handle)
{
    void *buf[MAX_SAMPLES] = {NULL};
    dds_sample_info_t si[MAX_SAMPLES];

    int ret = mbus_topic_take(topic_handle, (void **)buf, si, MAX_SAMPLES);
    if (ret > 0) {
        printf("Received data from Python topic:\n");
        _recv_print(buf[0]);
    }
    mbus_topic_take_return(topic_handle, buf, MAX_SAMPLES);
}

int main()
{
    // create mbus handle
    mbus_handle = mbus_create(DDS_DOMAIN_ID, MBUS_CFG_FILE_PATH, QOS_FILE_PATH);
    if(mbus_handle == NULL) {
        printf("mbus_create err\n");
        return -1;
    }

    // C register topic
    mbus_topic_config_t c_cfg = {
        .topic_name = C_TOPIC_NAME,
        .descriptor = &RobotControl_Control_desc,
        .qos_name = QOS_NAME,
        .rules = RULE_PUB,
        .listener_callback = NULL,
    };
    c_topic = mbus_register_topic(mbus_handle, &c_cfg);
    if(c_topic == NULL) {
        printf("mbus_register_topic err\n");
        return -2;
    }

    // Cxx register topic
    mbus_topic_config_t cxx_cfg = {
        .topic_name = CXX_TOPIC_NAME,
        .descriptor = &RobotControl_Control_desc,
        .qos_name = QOS_NAME,
        .rules = RULE_SUB,
        .listener_callback = _cxx_recv_callback,
    };
    cxx_topic = mbus_register_topic(mbus_handle, &cxx_cfg);
    if(cxx_topic == NULL) {
        printf("mbus_register_topic err\n");
        return -2;
    }
    
    // Python register topic
    mbus_topic_config_t py_cfg = {
        .topic_name = PY_TOPIC_NAME,
        .descriptor = &RobotControl_Control_desc,
        .qos_name = QOS_NAME,
        .rules = RULE_SUB,
        .listener_callback = _py_recv_callback,
    };
    py_topic = mbus_register_topic(mbus_handle, &py_cfg);
    if(py_topic == NULL) {
        printf("mbus_register_topic err\n");
        return -2;
    }

    while(1)
    {
        _send();
        usleep(10000);    //10ms
    }
}