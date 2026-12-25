<h1 align="center">Autonomous-VCI</h1>
<p align="center"><b>面向源码可见的诊断研发的模块化车辆通信接口。</b></p>
<p align="center"><a href="README.md">English</a> · <a href="docs/ARCHITECTURE.zh-CN.md">架构</a> · <a href="docs/VALIDATION.md">验证</a> · <a href="docs/DEVELOPMENT.md">开发</a></p>

将电子硬件、嵌入式传输层与响应式本地诊断界面整合到一个可理解、可验证的工程项目中。开发者可从离线模拟、协议核心、接口几何和制造数据开始学习、做实验并审查设计。

**工程样板设计**：I4-E5 r19（电气基线 r18）、hostlink 0.4.0、打包修订 p4。设计与主机模拟证据已记录，实物验证与放行条件详见[验证文档](docs/VALIDATION.md)。

![来自真实 r19 PCB 铜层的六层示意，层间距离为表现而放大](docs/media/stackup-purple-red.png)

## 设计特性

| 项目 | 设计 |
|---|---|
| 主控 | ESP32-S31，候选 BOM 16 MB Flash + 16 MB PSRAM |
| 车辆通信 | 双路 CAN FD、K 线、100BASE-TX |
| 主机 | USB-C CDC-NCM 或 2.4 GHz Wi-Fi 本地热点，不接管默认网关与 NAT |
| 电源 | 车端优先、USB 备份、USB 功能隔离 |
| PCB | 72.2 × 60 mm、六层、ENIG、13 芯固定尾线包络 |
| 软件 | 共享 C 核心、本地网页界面、模拟诊断数据、验收门禁和会话监督 |

这些是设计能力，不代表已通过车辆实测、认证、生产放行或特定车型兼容。项目不提供安全鉴权绕过、提取密钥、ECU 改写或服务解锁。

## 真实模拟界面

![主机模拟 USB 面板](docs/media/simulator/usb-1-online.png)
![主机模拟手机视口](docs/media/simulator/both-wifi-phone-viewport.png)

[KiCad 可编辑工程](integration/candidates/I4-E5-M4/integration/board/i4.kicad_pro) · [CAM](integration/candidates/I4-E5-M4/DFM/CAM/) · [BOM](integration/candidates/I4-E5-M4/DFM/assembly/JLC-BOM-r19-b.csv) · [工程记录](docs/ENGINEERING-RECORD.md) · [Agent 技能](skills/)

## 本地开发

```bash
bash integration/candidates/I4-E5-M4/hostlink/host/build.sh
python3 tools/verify_snapshot.py --board-only
```

通过离线模拟验证，不烧录、不联网、不连接车辆。完整开发与测试边界见[开发指南](docs/DEVELOPMENT.md)及[验证文档](docs/VALIDATION.md)。个人与非商业开发可依据分层许可使用；商业授权请参阅 [License](LICENSE.md)。
