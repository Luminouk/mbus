import time
from mbus.wrapper import MbusNode, TopicWrapper
from mbus.idl.Common import AttitudeAngles, RobotMode, Velocity3D
from mbus.idl.RobotControl import BodyState, Control, Debug, GripperState

def send(topic:TopicWrapper):
    ctrl = Control(
        mode=RobotMode.HEXAPOD,
        body=BodyState(
            attitude=AttitudeAngles(roll=0.0, pitch=1.1, yaw=2.2),
            linear_velocity=Velocity3D(x=3.3, y=4.4, z=5.5),
            angular_velocity=Velocity3D(x=6.6, y=7.7, z=8.8),
            height=9.9,
        ),
        left_gripper=GripperState(
            is_valid=True,
            attitude=AttitudeAngles(roll=10.10, pitch=11.11, yaw=12.12),
            linear_velocity=Velocity3D(x=13.13, y=14.14, z=15.15),
            opening=16.16,
        ),
        right_gripper=None
    )
    topic.write(ctrl)

def _print(topic:Control):
    print(f"mode={topic.mode}")
    print(f"body.attitude (roll={topic.body.attitude.roll}, pitch={topic.body.attitude.pitch}, yaw={topic.body.attitude.yaw})")
    print(f"body.linear_velocity (x={topic.body.linear_velocity.x}, y={topic.body.linear_velocity.y}, z={topic.body.linear_velocity.z})")
    print(f"body.angular_velocity (x={topic.body.angular_velocity.x}, y={topic.body.angular_velocity.y}, z={topic.body.angular_velocity.z})")
    print(f"body.height={topic.body.height}")
    if topic.left_gripper:
        print(f"left_gripper.attitude (roll={topic.left_gripper.attitude.roll}, pitch={topic.left_gripper.attitude.pitch}, yaw={topic.left_gripper.attitude.yaw}), 左夹爪开合度 {topic.left_gripper.opening}")
        print(f"left_gripper.linear_velocity (x={topic.left_gripper.linear_velocity.x}, y={topic.left_gripper.linear_velocity.y}, z={topic.left_gripper.linear_velocity.z}),\
                left_gripper.opening={topic.left_gripper.opening}")
    if topic.right_gripper:
        print(f"right_gripper.attitude (roll={topic.right_gripper.attitude.roll}, pitch={topic.right_gripper.attitude.pitch}, yaw={topic.right_gripper.attitude.yaw}), 右夹爪开合度 {topic.right_gripper.opening}")
        print(f"right_gripper.linear_velocity (x={topic.right_gripper.linear_velocity.x}, y={topic.right_gripper.linear_velocity.y}, z={topic.right_gripper.linear_velocity.z}),\
                right_gripper.opening={topic.right_gripper.opening}")
    
def c_recv_callback(msg: Control):
    _print(msg)

def cxx_recv_callback(msg: Control):
    _print(msg)
    
def main():
    PY_TOPIC_NAME = "RobotControl_Control_py"
    C_TOPIC_NAME = "RobotControl_Control_c"
    CXX_TOPIC_NAME = "RobotControl_Control_cxx"
    QOS_NAME_DEBUG = "mbus::RobotControl_Control";
    
    # Node Create    
    node = MbusNode(domain_id=0,qos_file_path="/home/zhang/work/robot/mbus/install/etc/mbus/config/mbus_qos.xml")
    
    # python Topic Create
    py_topic = node.create_topic(PY_TOPIC_NAME, Control, QOS_NAME_DEBUG)
    
    # c Topic Create
    c_topic = node.create_topic(C_TOPIC_NAME, Control, QOS_NAME_DEBUG)
    c_topic.set_listener(c_recv_callback, max_samples=1)
    
    # cxx Topic Create
    cxx_topic = node.create_topic(CXX_TOPIC_NAME, Control, QOS_NAME_DEBUG)
    cxx_topic.set_listener(cxx_recv_callback, max_samples=1)
    
    while True:
        send(py_topic)
        time.sleep(0.01) # 10ms
    
    
if __name__ == "__main__":
    main()