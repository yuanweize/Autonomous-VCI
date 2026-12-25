# Autonomous-VCI 的定位与同类项目

[English](COMPARISON.md) · [项目主页](../README.zh-CN.md) · [本地模拟体验](DEVELOPMENT.md)

Autonomous-VCI 是开放的车载接口研发平台，而不是已经经过批量实车验证的替代诊断仪。当前 I4-E5 r19 设计整合了多总线接口、本地网络仪表盘、电气监督和可在离线主机执行的研发工作流。以下几种优秀项目及产品提供不同方向的参考。

## 功能与定位对比

| 项目 / 产品 | 主要用途 | 车端接口 | 主机 / 应用 | 开放程度与成熟度 |
| :--- | :--- | :--- | :--- | :--- |
| **Autonomous-VCI r19** | 适配器与诊断工具研发 | 设计：双路 CAN FD、K 线、100BASE-TX | USB-C CDC-NCM 与本地 Wi-Fi SoftAP 设计，双语网页模拟器 | 可编辑 KiCad、固件、C 核心；主机测试通过；工程样板，待实物验收 |
| [CANable 2.0][canable] | 紧凑型开放 CAN 适配器 | CAN / CAN FD | USB、串口或兼容 SocketCAN 固件、桌面 CAN 工具 | 开源适配器、有公开硬件产品资料 |
| [Macchina M2][macchina] | 可扩展汽车电子开发接口 | 双路 CAN、单线 CAN、LIN/K 线、J1850 等标准 OBD2 电气接口 | USB 主从、SD 卡、XBee 扩展 | 开放汽车硬件、有公开开发平台资料 |
| [Waveshare USB-CAN-FD-B][waveshare] | 工业 CAN/CAN FD 分析 | 两路独立 CAN/CAN FD | 高速 USB 2.0；Windows 及支持的 Linux 平台，驱动和示例 | 商业硬件及公开集成资源 |
| [OBDLink MX+][obdlink] | 日常 OBD-II 与增强诊断 | 法定 OBD-II 协议，额外 Ford MS-CAN、GM SW-CAN | Bluetooth；iOS、Android、Windows 应用 | 商业适配器，厂商公布车型和增强诊断覆盖 |

对比依据为 2026-12-25 查阅的各项目或厂商官方资料；不代表实测横向跑分、第三方背书、通用车型兼容或对方设计许可。未列出的接口不等于对方一定不支持。

## 设计侧的差异化

- **多总线架构：** 同一电路板设计包含双路 CAN FD、K 线和车载以太网；13 芯固定尾线将主板与不同车端连接方式分离。
- **本地优先：** 共享本地 API 和双语网页界面便于脱离云服务开展受控诊断实验，主机模拟器以合成数据运行，与实物总线独立。
- **电气监督：** 供电策略、USB 功能隔离、硬件 inhibit 与看门狗纳入电气设计；首件验收记录区分设计意图与实物证据。
- **研发可复现性：** 原理图、PCB、固件、CAM、BOM、工程记录和主机测试可以一同审查。

| 目标 | 更适合参考的方案 |
| --- | --- |
| 通过 USB 学习或分析 CAN/CAN FD | CANable 2.0；Waveshare 提供双通道工业适配器 |
| 涉及多种较早期汽车总线或需要硬件扩展 | Macchina M2 |
| 在已兼容车型上使用现成 OBD-II / 增强诊断 App | OBDLink MX+ |
| 在实物验证之前研究、审查并扩展综合车载接口架构 | Autonomous-VCI r19 及其离线主机模拟器 |

公开工程资料与主机测试不代表实车支持、原厂软件互操作性、J2534 认证或具备安全的 ECU 刷写能力。详见[验证记录](VALIDATION.md)。

[canable]: https://canable.io/
[macchina]: https://docs.macchina.cc/product-documentation/m2-docs
[waveshare]: https://www.waveshare.com/wiki/USB-CAN-FD
[obdlink]: https://www.obdlink.com/products/obdlink-mxp/
