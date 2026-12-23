#include "control_dds_prot.hpp"

#include <idl_robot_control.hpp>
#include <mbus_topics.hpp>
#include <mbus_wrapper.hpp>

#include <cstdint>
#include <iomanip>
#include <iostream>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace
{
    constexpr uint32_t DDS_DOMAIN_ID = 0;
    // Topic + QoS names come from the shared registry (mbus_topics.hpp), never
    // from local string literals — this is what keeps publishers and subscribers
    // aligned across processes.
    constexpr mbus::topics::Channel CONTROL_CHANNEL = mbus::topics::RobotControlCommand;
    constexpr mbus::topics::Channel DEBUG_CHANNEL = mbus::topics::RobotControlDebug;

    std::unique_ptr<mbus::MbusContext> g_mbus_context;
    std::shared_ptr<mbus::MbusTopic<RobotControl::Control>> g_control_topic;
    std::shared_ptr<mbus::MbusTopic<RobotControl::Debug>> g_debug_topic;

    void ensure_initialized()
    {
        if (!g_mbus_context || !g_control_topic || !g_debug_topic) {
            throw std::logic_error("control DDS is not initialized");
        }
    }

    void check_retcode(dds_return_t code, const char *operation)
    {
        if (code != DDS_RETCODE_OK) {
            std::string message = std::string(operation) + " failed";
            if (code < 0) {
                message += ": ";
                message += dds_strretcode(-code);
            }
            throw std::runtime_error(message);
        }
    }

    void print_vector3d(const char *label, const Common::Velocity3D &value)
    {
        std::cout << label << ": x=" << value.x() << ", y=" << value.y() << ", z=" << value.z()
                  << '\n';
    }

    void control_dds_print_control(const RobotControl::Control &data)
    {
        std::cout << std::fixed << std::setprecision(2);
        std::cout << "mode=" << static_cast<int>(data.mode()) << '\n';
        std::cout << "Body attitude: roll=" << data.body().attitude().roll()
                  << ", pitch=" << data.body().attitude().pitch()
                  << ", yaw=" << data.body().attitude().yaw() << '\n';
        print_vector3d("Body linear velocity", data.body().linear_velocity());
        print_vector3d("Body angular velocity", data.body().angular_velocity());

        if (data.left_gripper().has_value() && data.left_gripper()->is_valid()) {
            std::cout << "Left gripper attitude: roll=" << data.left_gripper()->attitude().roll()
                      << ", pitch=" << data.left_gripper()->attitude().pitch()
                      << ", yaw=" << data.left_gripper()->attitude().yaw() << '\n';
            print_vector3d("Left gripper linear velocity", data.left_gripper()->linear_velocity());
            std::cout << "Left gripper opening: " << data.left_gripper()->opening() << '\n';
        }

        if (data.right_gripper().has_value() && data.right_gripper()->is_valid()) {
            std::cout << "Right gripper attitude: roll=" << data.right_gripper()->attitude().roll()
                      << ", pitch=" << data.right_gripper()->attitude().pitch()
                      << ", yaw=" << data.right_gripper()->attitude().yaw() << '\n';
            print_vector3d("Right gripper linear velocity",
                           data.right_gripper()->linear_velocity());
            std::cout << "Right gripper opening: " << data.right_gripper()->opening() << '\n';
        }

        std::cout << "Body height: " << data.body().height() << '\n';
    }

    void control_dds_print_cdr(const std::vector<uint8_t> &cdr_data)
    {
        std::cout << "Received CDR data, length=" << cdr_data.size() << ",data= \n";
        std::cout << std::hex << std::setfill('0');
        for (uint8_t byte : cdr_data) {
            std::cout << std::setw(2) << static_cast<unsigned int>(byte) << ' ';
        }
        std::cout << std::dec << "\n";
    }

    void control_dds_print_debug(const RobotControl::Debug &data)
    {
        std::cout << std::fixed << std::setprecision(2);
        std::cout << "[debug] time_stamp=" << data.time_stamp() << '\n';
    }

    void debug_callback(mbus::MbusTopic<RobotControl::Debug> &topic)
    {
        std::vector<mbus::DdsData<RobotControl::Debug>> samples;
        if (topic.take(samples, 1U) != DDS_RETCODE_OK) {
            return;
        }
        if (!samples.empty()) {
            control_dds_print_debug(samples.front().data);
        }
    }
} // namespace

void control_dds_init()
{
    if (g_mbus_context) {
        return;
    }

    g_mbus_context = std::make_unique<mbus::MbusContext>(DDS_DOMAIN_ID,"/home/zhang/work/robot/mbus/install/etc/mbus/config/mbus_config.xml", "/home/zhang/work/robot/mbus/install/etc/mbus/config/mbus_qos.xml");

    g_control_topic =
        g_mbus_context->register_topic<RobotControl::Control>({.topic_name = CONTROL_CHANNEL.topic,
                                                       .qos_name = CONTROL_CHANNEL.qos,
                                                       .rule = mbus::TopicRule::PubSub});

    g_debug_topic =
        g_mbus_context->register_topic<RobotControl::Debug>({.topic_name = DEBUG_CHANNEL.topic,
                                                     .qos_name = DEBUG_CHANNEL.qos,
                                                     .rule = mbus::TopicRule::PubSub},
                                                    debug_callback);
}

void control_dds_shutdown()
{
    if (g_mbus_context) {
        g_mbus_context->unregister_topic(CONTROL_CHANNEL.topic);
        g_mbus_context->unregister_topic(DEBUG_CHANNEL.topic);
        g_mbus_context.reset();
        g_control_topic.reset();
        g_debug_topic.reset();
    }
}

void control_dds_write_control_test()
{
    ensure_initialized();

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

    // RobotControl::GripperState right_gripper;
    // right_gripper.is_valid(true);
    // right_gripper.attitude(Common::AttitudeAngles(17.17, 18.18, 19.19));
    // right_gripper.linear_velocity(Common::Velocity3D(20.20, 21.21, 22.22));
    // right_gripper.opening(23.23);
    control.right_gripper(std::nullopt);

    g_control_topic->write(control);
}

void control_dds_write_debug_test()
{
    ensure_initialized();

    static double count = 0.0;
    RobotControl::Debug debug;
    debug.time_stamp(count++);
    check_retcode(g_debug_topic->write(debug), "write debug sample");
}

void control_dds_read_control()
{
    ensure_initialized();

    std::vector<mbus::DdsData<RobotControl::Control>> samples;
    check_retcode(g_control_topic->take(samples, 1U), "read control sample");
    if (!samples.empty()) {
        control_dds_print_control(samples.front().data);
    }
}

void control_dds_read_control_cdr()
{
    ensure_initialized();

    std::vector<mbus::CdrRawBuffer> samples;
    check_retcode(g_control_topic->take_cdr(samples, 1U), "read control CDR sample");
    if (!samples.empty()) {
        control_dds_print_cdr(samples.front().data);
    }
}