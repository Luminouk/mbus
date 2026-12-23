import time
import sys
from pathlib import Path

# Allow running this demo file directly from the repo root or any cwd.
PYTHON_ROOT = Path(__file__).resolve().parents[1]

python_root_str = str(PYTHON_ROOT)
if python_root_str not in sys.path:
    sys.path.insert(0, python_root_str)

from mbus.wrapper import MbusNode, TopicWrapper
from mbus import topics
from mbus.idl.Common import AttitudeAngles, RobotMode, Velocity3D
from mbus.idl.RobotControl import BodyState, Control, Debug, GripperState


def topic_debug_callback(msg: Debug):
    print(f"\n[后台线程-Topic_Debug] 收到异步回调数据: 时间戳 {msg.time_stamp}")
    # 模拟耗时操作：验证不会卡死主线程和其他主题的收发
    time.sleep(0.1)

def write_test(topic:TopicWrapper):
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
        right_gripper=GripperState(
            is_valid=True,
            attitude=AttitudeAngles(roll=17.17, pitch=18.18, yaw=19.19),
            linear_velocity=Velocity3D(x=20.20, y=21.21, z=22.22),
            opening=23.23,
        ),
    )
    topic.write(ctrl)

def write_debug_test(topic:TopicWrapper):
    topic.write(Debug(time_stamp=time.time()))
        
def main():
    
    # Node Create    
    node = MbusNode(domain_id=0)

    # Topic Create — names come from the shared registry (mbus.topics), so this
    # Python publisher/subscriber stays aligned with the C and C++ peers.
    topic_control = node.create_topic(
        topics.ROBOT_CONTROL_COMMAND.topic, Control, topics.ROBOT_CONTROL_COMMAND.qos)
    topic_debug = node.create_topic(
        topics.ROBOT_CONTROL_DEBUG.topic, Debug, topics.ROBOT_CONTROL_DEBUG.qos)


    print("\n>>> 开始测试 [场景1]：Topic_Control 的单通道同收同发与主动轮询")
    
    # 先实例化 Reader（触发懒加载），确保能够接收数据
    topic_control.take(N=1)  # 第一次调用会创建 reader，但不会有数据返回
    
    # 底层仅实例化 Writer 并发送数据
    write_test(topic_control)
    
    time.sleep(0.5) # 给本地回环一点时间
    
    # 再次轮询读取数据
    recv_a = topic_control.take(N=1)
    if recv_a:
        print(f" - [主线程] 主动轮询读取 Topic_Control 成功: {recv_a.mode},{recv_a.body.attitude.roll},{recv_a.body.linear_velocity.x}")
    else:
        print(" - [主线程] 主动轮询读取 Topic_Control 失败: 未收到数据")
    
    print("\n>>> 开始测试 [场景2]：Topic_Debug 的独立线程回调与高频批量吞吐(Burst)")
    
    # 挂载回调，拉起属于 Topic_Debug 的独立死循环消费线程
    # max_samples=5 表示 DDS 网络满载时，一次唤醒最高抓 5 条数据进 Python 队列
    topic_debug.set_listener(topic_debug_callback, max_samples=5)
    print(" - Topic_Debug 的专属后台监听线程已就绪 (此时触发了Topic_Debug Reader的懒加载)")

    # 模拟高频大量写入积压（瞬间狂发 10 条）
    print(" - 准备向 Topic_Debug 瞬间狂发 10 条数据...")
    for i in range(1, 11):
        write_debug_test(topic_debug)
        time.sleep(0.01) # 极短间隔

    print(" - [主线程] 数据已全部发完。主线程不会被阻塞，您可以做任何别的事。")
    print(" - (请观察上方打印，后台线程正在条条不紊且不丢包地缓慢处理回调中)")
    
    # 我们让主线程等一等，给后台 callback 处理的耗时留出余地
    time.sleep(2.0)

    print("\n>>> 测试结束，准备销毁通道休眠线程...")
    # 发送毒药包，彻底安全退出挂起的后台接收线程
    topic_control.close()
    topic_debug.close()
    print("====== Demo 完美退出，无段错误或卡死！ ======")

if __name__ == "__main__":
    main()