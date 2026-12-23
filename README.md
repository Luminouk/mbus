# mbus组件间通讯
mbus是一个基于 CycloneDDS 的中间件封装，主要用于简化和管理 DDS（数据分发服务）中的通信操作。

# 功能概述
1. **Mbus 上下文管理**：
   - 提供创建和销毁 Mbus 上下文的功能。
   - 上下文包括 DDS 的参与者（Participant）、发布者（Publisher）和订阅者（Subscriber）。
   - 支持通过配置文件（XML）加载 QoS（服务质量）和 CycloneDDS 的环境配置。

2. **Topic 管理**：
   - 支持注册多个 Topic，每个 Topic 包含名称、描述符、QoS 配置和收发规则。
   - 提供对 Topic 的动态管理，包括创建、销毁。
   - 每个 Topic 可以配置监听器回调函数，用于在数据到达时触发特定操作。

3. **数据收发**：
   - 提供向 Topic 写入数据的功能。
   - 提供从 Topic 读取数据的功能，包括普通数据读取和 CDR（通用数据表示）格式的数据读取。
   - 支持对读取的数据进行有效性检查和样本信息的管理。

4. **QoS 配置管理**：
   - 支持从外部 XML 文件加载 QoS 配置。
   - 提供对参与者、发布者、订阅者以及 Topic 的 QoS 配置的动态获取和应用。

5. **资源管理**：
   - 自动管理 DDS 实体（如参与者、发布者、订阅者、Topic、读写器等）的生命周期。
   - 提供资源清理功能，确保在销毁上下文时释放所有分配的资源。

6. **规则控制**：
   - 支持对 Topic 的收发规则进行配置，包括仅发布、仅订阅和同时发布订阅三种模式。
   - 根据规则动态创建读写器，并绑定到相应的发布者或订阅者。

7. **错误处理与日志**：
   - 提供详细的错误检查和日志输出功能，便于调试和问题定位。
   - 在操作失败时返回错误码，并输出错误信息。

## 环境依赖
- CycloneDDS >= 0.10.0
- IDL编译工具：idlc
- CycloneDDS-CXX >= 0.10.0
- Python版本：>=3.10.12

## 目录结构
- c/: C wrapper 与 demo
- cpp/: C++ wrapper、IDL 生成代码与 demo
- config/: CycloneDDS 配置与 QoS XML
- idl/: 原始 IDL、Topic/QoS 注册表（topics.json）以及生成脚本（build.sh / gen_topics.py）
- python/: Python 版本封装、wheel 打包目录与 demo


## Topic / QoS Profile 名称注册表（统一定义）

所有 Topic 名称与 QoS Profile 名称由 libmbus **统一定义**，发布/订阅各端不再各自硬编码字符串，从根本上避免两端名称对不齐。

- **唯一来源**：[idl/topics.json](idl/topics.json)。新增/修改 Topic 只改这一个文件。
- **构建时生成**（不要手改生成产物，已在 .gitignore 中）：
  - C：`c/mbus_topics.h` → `MBUS_TOPIC_<KEY>` / `MBUS_QOS_<KEY>`
  - C++：`cpp/mbus_topics.hpp` → `mbus::topics::<Key>`（`Channel{topic, qos}`，把 topic 与 qos 绑定在一起，调用方无法配错）
  - Python：`mbus.topics` → `<KEY> = Channel(topic, qos)`
- **校验**：生成时强制校验每个 QoS 名称都存在于 [config/mbus_qos.xml](config/mbus_qos.xml)，否则构建失败（避免类似 `mbus::webrtc` 拼错后静默回退默认 QoS）。
- **手动重新生成**：`python3 idl/gen_topics.py`（kkos 构建与 `idl/build.sh` 会自动调用）。
- **一致性测试**：`python3 test/test_topics.py`（校验 C/C++/Python 三份产物完全一致，CI 已接入）。

引用方式：

```cpp
// C++
#include <mbus_topics.hpp>
ctx.register_topic<RobotControl::Control>(
    {.topic_name = mbus::topics::RobotControlCommand.topic,
     .qos_name   = mbus::topics::RobotControlCommand.qos,
     .rule       = mbus::TopicRule::Pub});
```

```c
/* C */
#include <mbus_topics.h>
cfg.topic_name = MBUS_TOPIC_ROBOT_CONTROL_COMMAND;
cfg.qos_name   = MBUS_QOS_ROBOT_CONTROL_COMMAND;
```

```python
# Python
from mbus import topics
node.create_topic(topics.ROBOT_CONTROL_COMMAND.topic, Control, topics.ROBOT_CONTROL_COMMAND.qos)
```

新增一个 Topic 的步骤：1) 在 `config/mbus_qos.xml` 中确认/新增对应的 `<qos_profile>`；2) 在 `idl/topics.json` 中追加一条 channel（`status: "live"` 的 topic 名称一经部署即视为冻结，改名会同时影响所有收发端）；3) 重新构建，引用新生成的常量。


## 使用方法
1. 组织IDL文件:参考mbus/idl/control.idl结构,编写自己模块的xxx.idl文件,并通过build.sh中idlc命令进行编译。
2. 制定DDS配置文件:参考mbus/config/dds_config.xml中已有内容,在此文件中追加本次Domain域内规则.
3. 制定QoS配置文件:参考mbus/config/dds_qos.xml文件,新建并组织本次通信规则文件.
4. 组织应用层代码:参考mbus/c/demo/(或mbus/python/demo)程序,组织本次应用层代码.
5. 使用 C++ wrapper: 参考 cpp/wrapper/mbus_wrapper.hpp 与 cpp/main.cpp，使用 MbusContext 管理 Participant/Publisher/Subscriber，使用 register_topic<T>() 注册强类型 Topic。
6. 构建 C++ demo:
   - 进入 cpp 目录
   - 执行 cmake -S . -B build
   - 执行 cmake --build build
   - 运行 build/mbus_cpp_demo

## Python Wheel 打包
- Python wheel 工程根目录是 python/。
- 执行构建前，请先确保当前 Python 环境已安装 cyclonedds 与 build。
- 在 python/ 目录中执行 /home/zhang/work/workenv/bin/python -m build。
- 生成的 wheel 名称为 mbus-<version>-*.whl。
- python/ 根目录直接作为 mbus 包源码根，其中 wrapper/ 与 idl/ 会分别映射为 mbus.wrapper 与 mbus.idl。
- wheel 只包含 mbus 包本身，即 mbus.wrapper 与 mbus.idl；demo 不会被打进 wheel。

## Python 导入方式
- Wrapper 导入方式: from mbus.wrapper import MbusNode
- IDL 导入方式: from mbus.idl.Common import AttitudeAngles
- 当前示例主题包括 Common 与 RobotControl。

## Python IDL 主题扩展规则
- wheel 内部的 mbus.idl 会自动扫描并注册所有主题子包，因此后续新增主题时不需要手工维护主题列表。
- 每个主题需要以目录形式放在 python/idl/ 下，并至少包含 __init__.py。
- 这样可以同时支持 from mbus.idl.<Topic> import Xxx，以及兼容 idlc 生成代码里的顶层 import <Topic>。

## C++ Wrapper 说明
- 公开接口位于 cpp/wrapper/mbus_wrapper.hpp。
- MbusContext 负责上下文初始化、XML QoS 加载与 Topic 注册。
- MbusTopic<T> 提供 typed write、typed take、data_available listener 与原始 CDR 读取。
- Topic 数量不再固定为 10，内部改为动态容器管理。
- 构造阶段失败抛异常；运行期 write、take、take_cdr 显式返回 DDS 状态码。
- take_cdr 返回按样本分隔的序列化结果，不再把多个样本拼接到同一个缓冲区中。

## TODO
- C版本线程安全暂时未考虑(listener异步)  [不影响外部接口]
- C版本目前Topic上限为固定值，后续改进为链表 [不影响外部接口]