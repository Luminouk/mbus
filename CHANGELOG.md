# 更新日志

## 2.1.0 (2026-06-04)
新增统一的 Topic / QoS Profile 名称注册表：`idl/topics.json` 为唯一来源，
由 `idl/gen_topics.py` 在构建时生成 C（`mbus_topics.h`）、C++（`mbus_topics.hpp`）、
Python（`mbus.topics`）三份常量，发布/订阅两端不再各自硬编码 topic/QoS 名称。
生成时会校验每个 QoS 名称都存在于 `config/mbus_qos.xml`（避免类似 `mbus::webrtc`
拼错后静默回退默认 QoS 的问题）。C/C++/Python demo 改为引用注册表常量。

## 1.0.1 (2026-04-03)
修改dds_wrapper中dds_take的缓存使用方式及释放方式。

## 1.0.0 (2026-04-03)
实现mbus的C版本（单主题、多主题）驱动及Demo程序，单主题支持XML方式配置QoS及DDS配置。