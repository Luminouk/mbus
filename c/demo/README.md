# C Demo 说明

## 1. 目的
该Demo演示如何基于mbus C封装使用CycloneDDS,完成Control Agent模块与Planner模块之间的通信，该Demo更偏向接口使用示例，不是完整业务程序。Demo完成如下功能：
- 初始化 DDS Domain、配置文件和QoS
- 注册控制类 Topic 和调试类 Topic
- 发送一组固定测试数据
- 以轮询方式读取结构化控制数据
- 以监听回调方式接收调试数据
- 按 CDR 原始字节流方式读取控制数据

## 2. 应用层逻辑
- 调用 `control_dds_init()` 完成 DDS 初始化,其中两个 Topic 都使用 `RULE_PUB_SUB`，表示既可发布也可订阅。
    - 调用 `mbus_create()` 创建 mbus 上下文
    - 注册 `robot_control` Topic（名称来自统一注册表 `MBUS_TOPIC_ROBOT_CONTROL_COMMAND`），采用主动轮询读取
    - 注册 `robot_control_debug` Topic（`MBUS_TOPIC_ROBOT_CONTROL_DEBUG`），设置了 `debug_callback`，收到数据时自动打印
- 创建发布线程`thread_pub`、订阅线程`thread_sub`
    - `thread_pub`
        - 每隔 1 秒发送一帧 `Mbus_Control`
        - 再每隔 1 秒发送一帧 `Mbus_Debug`
    - `thread_sub`
        - 持续调用 `control_dds_read_control()` 轮询读取控制消息

## 3. 应用层接口说明
- control_dds_write_control_test()：该函数构造一帧固定的 `Mbus_Control` 测试数据并发送，主要字段包括：
- control_dds_write_debug_test()：该函数发送一帧 `Mbus_Debug` 数据，每发送一次，输出值递增 `1.0`
- control_dds_read_control()：该函数演示以结构化数据方式读取 `robot_control`
    - 调用 `mbus_topic_read()` 读取 loan 数据
    - 如果读到样本，则调用 `control_dds_print_control()` 打印
    - 调用 `mbus_topic_read_return()` 归还 loan
- debug_callback()：`robot_control_debug` 注册了监听回调。收到调试消息后会：
- control_dds_read_control_cdr()：该函数演示如何直接读取 `robot_control` 的 CDR 原始字节流

## 4. 编译方法
在当前目录执行：

```bash
./make.sh
```

## 5. 运行方法

执行：

```bash
./main
```

程序会同时启动发布和订阅逻辑，因此在单进程内即可看到：

- 控制消息被发送后又被本进程读回并打印
- 调试消息通过回调打印

一个典型输出如下：

```text
mode=0
Body attitude: roll=1.10, pitch=2.20, yaw=3.30
Body linear velocity: x=4.40, y=5.50, z=6.60
Body angular velocity: x=7.70, y=8.80, z=9.90
Left gripper attitude: roll=10.10, pitch=11.11, yaw=12.12
Left gripper linear velocity: x=13.13, y=14.14, z=15.15
Left gripper opening: 16.16
Right gripper attitude: roll=17.17, pitch=18.18, yaw=19.19
Right gripper linear velocity: x=20.20, y=21.21, z=22.22
Right gripper opening: 23.23
Body height: 9.90
[debug] time_stamp=0.00
```