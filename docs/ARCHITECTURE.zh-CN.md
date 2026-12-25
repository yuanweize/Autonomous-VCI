# 系统架构

工程样板将车辆总线、电源保护、USB 功能隔离、本地主机链路分区。ESP32-S31 负责主控与本地连接；TCAN1044A 双路 CAN FD、L9637 K 线、LAN8742A 以太网 PHY、ISOUSB211 USB 隔离、UCC33420 隔离电源、TPS2121 电源切换共同构成电气方案。其余功能包括硬件 inhibit、看门狗与会话监督。此为设计目标，硬件功能与真实车辆兼容性尚未实测。

主机 USB 与 Wi-Fi 使用统一 C 核心和网页界面，主机模拟使用合成诊断数据。固件依照供电策略约束连接，未开启 IP 转发与 NAT。详细器件与接口说明见 [English architecture](ARCHITECTURE.md)、[KiCad 源文件](../integration/candidates/I4-E5-M4/integration/board/) 和 [DFM](../integration/candidates/I4-E5-M4/DFM/FAB-NOTES.md)。
