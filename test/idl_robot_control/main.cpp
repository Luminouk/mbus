#include <iostream>
#include <thread>
#include <chrono>
#include <vector>
#include "../../cpp/wrapper/mbus_wrapper.hpp"
#include "../../cpp/idl/idl_robot_control.hpp"

constexpr uint32_t DDS_DOMAIN_ID = 0;
constexpr const char *CXX_TOPIC_NAME = "RobotControl_Control_cxx";
constexpr const char *C_TOPIC_NAME = "RobotControl_Control";
constexpr const char *PY_TOPIC_NAME = "RobotControl_Control_py";
constexpr const char *QOS_NAME = "mbus::RobotControl_Control";
constexpr const char *QOS_FILE_PATH = "/home/zhang/work/robot/mbus/install/etc/mbus/config/mbus_qos.xml";
constexpr const char *MBUS_CFG_FILE_PATH = "/home/zhang/work/robot/mbus/install/etc/mbus/config/mbus_config.xml";

static std::shared_ptr<mbus::MbusTopic<RobotControl::Control>> cxx_topic;
static std::shared_ptr<mbus::MbusTopic<RobotControl::Control>> c_topic;
static std::shared_ptr<mbus::MbusTopic<RobotControl::Control>>  py_topic;

static void _recv_print(const RobotControl::Control &data)
{
    std::cout << "mode=" << static_cast<int>(data.mode()) << std::endl;
    std::cout << "Body attitude: roll=" << data.body().attitude().roll()
              << ", pitch=" << data.body().attitude().pitch()
              << ", yaw=" << data.body().attitude().yaw() << std::endl;
    std::cout << "Body linear velocity: x=" << data.body().linear_velocity().x()
              << ", y=" << data.body().linear_velocity().y()
              << ", z=" << data.body().linear_velocity().z() << std::endl;
    std::cout << "Body angular velocity: x=" << data.body().angular_velocity().x()
              << ", y=" << data.body().angular_velocity().y()
              << ", z=" << data.body().angular_velocity().z() << std::endl;
    std::cout << "Body height: " << data.body().height() << std::endl;

    if (data.left_gripper().has_value() && data.left_gripper()->is_valid())
    {
        std::cout << "Left gripper attitude: roll=" << data.left_gripper()->attitude().roll()
                  << ", pitch=" << data.left_gripper()->attitude().pitch()
                  << ", yaw=" << data.left_gripper()->attitude().yaw() << std::endl;
        std::cout << "Left gripper linear velocity: x="
                  << data.left_gripper()->linear_velocity().x()
                  << ", y=" << data.left_gripper()->linear_velocity().y()
                  << ", z=" << data.left_gripper()->linear_velocity().z() << std::endl;
        std::cout << "Left gripper opening: " << data.left_gripper()->opening() << std::endl;
    }

    if (data.right_gripper().has_value() && data.right_gripper()->is_valid())
    {
        std::cout << "Right gripper attitude: roll=" << data.right_gripper()->attitude().roll()
                  << ", pitch=" << data.right_gripper()->attitude().pitch()
                  << ", yaw=" << data.right_gripper()->attitude().yaw() << std::endl;
        std::cout << "Right gripper linear velocity: x="
                  << data.right_gripper()->linear_velocity().x()
                  << ", y=" << data.right_gripper()->linear_velocity().y()
                  << ", z=" << data.right_gripper()->linear_velocity().z() << std::endl;
        std::cout << "Right gripper opening: " << data.right_gripper()->opening() << std::endl;
    }
}

static void _c_recv_callback(mbus::MbusTopic<RobotControl::Control> &topic)
{
    std::vector<mbus::DdsData<RobotControl::Control>> samples;

    if (topic.take(samples, 1U) != DDS_RETCODE_OK || samples.empty())
        return;

    std::cout << "Received data from C topic:" << std::endl;
    _recv_print(samples.front().data);
}

static void _py_recv_callback(mbus::MbusTopic<RobotControl::Control> &topic)
{
    std::vector<mbus::DdsData<RobotControl::Control>> samples;

    if (topic.take(samples, 1U) != DDS_RETCODE_OK || samples.empty())
        return;

    std::cout << "Received data from Python topic:" << std::endl;
    _recv_print(samples.front().data);
}

static void _send()
{
    RobotControl::Control control;
    control.mode(Common::RobotMode::HEXAPOD);

    RobotControl::BodyState body;
    body.attitude(Common::AttitudeAngles(1.1, 2.2, 3.3));
    body.linear_velocity(Common::Velocity3D(4.4, 5.5, 6.6));
    body.angular_velocity(Common::Velocity3D(7.7, 8.8, 9.9));
    body.height(9.9);
    control.body(body);

    RobotControl::GripperState left_gripper;
    left_gripper.is_valid(true);
    left_gripper.attitude(Common::AttitudeAngles(10.10, 11.11, 12.12));
    left_gripper.linear_velocity(Common::Velocity3D(13.13, 14.14, 15.15));
    left_gripper.opening(16.16);
    control.left_gripper(left_gripper);

    control.right_gripper(std::nullopt);

    cxx_topic->write(control);
}

int main()
{
    // Initialize MbusContext
    std::unique_ptr<mbus::MbusContext> mbus_context = std::make_unique<mbus::MbusContext>(DDS_DOMAIN_ID, MBUS_CFG_FILE_PATH, QOS_FILE_PATH);

    // Register a topic for C++
    cxx_topic =
        mbus_context->register_topic<RobotControl::Control>({.topic_name = CXX_TOPIC_NAME,
                                                       .qos_name = QOS_NAME,
                                                       .rule = mbus::TopicRule::Pub});
    // Register a topic for C
    c_topic =
        mbus_context->register_topic<RobotControl::Control>({.topic_name = C_TOPIC_NAME,
                                                       .qos_name = QOS_NAME,
                                                       .rule = mbus::TopicRule::Sub},
                                                      _c_recv_callback);

    // Register a topic for Python
    py_topic =
        mbus_context->register_topic<RobotControl::Control>({.topic_name = PY_TOPIC_NAME,
                                                       .qos_name = QOS_NAME,
                                                       .rule = mbus::TopicRule::Sub},
                                                      _py_recv_callback);
    while(1)
    {
        _send();
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
}   