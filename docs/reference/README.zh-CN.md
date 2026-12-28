# 硬件工程参考手册

[M4-U p7 · HOLD](../../integration/candidates/I4-E5-M4/M4U/) · [TAIL13-r1](../../integration/candidates/I4-E5-M4/M4U/HARNESS.md) · [r19-b A-b](../../integration/candidates/I4-E5-M4/M4U/review/A-b.csv) · 板位及引脚冻结。仅断电试装。

**Autonomous-VCI · I4-E5 r19 / hostlink 0.4.0**  
[English](README.md) · [项目主页](../../README.zh-CN.md)

从电路工作原理出发，定位每一个元器件、焊盘、网络与标识，了解设计决策背后的工程理由。所有参考资料均对应实际公开的冻结 r19 源文件，并非虚构的教学电路。

| 阅读入口 | 能解决什么问题 |
| --- | --- |
| [01 · 硬件设计详解](DESIGN-GUIDE.zh-CN.md) | 为什么选择这样的电源架构和多总线设计？结合工程图理解电源、通信、隔离及控制逻辑。 |
| [02 · 完整元器件图谱](COMPONENT-ATLAS.zh-CN.md) | 某个器件的用途是什么？查询全部位号、标称值、封装、采购型号、装配状态、位置和网络。 |
| [03 · 引脚与网络参考](PIN-NET-REFERENCE.zh-CN.md) | 哪个引脚和网络连到了哪里？区分逻辑引脚和实际物理焊盘，查询连接器与真实测试点。 |
| [04 · 板面位置与标识地图](BOARD-MAP.zh-CN.md) | 元器件和标识在哪里？将板面方向和位置图与原始 KiCad 源文件对应。 |
| [05 · 离线模拟器与开发](../DEVELOPMENT.md) | 无需实物，就能查看主机侧界面与合成诊断数据。 |

<img src="../media/r19-hero-front.jpg" alt="r19 实际 CAD 布局的元器件面" width="100%">

## 参考数据覆盖范围

| 从源文件提取的统计 | 数量 |
| --- | ---: |
| PCB 位号 | 184 |
| 计划装配元件 | 154 |
| 线尾焊接位 / 实际安装线芯 | 16 / 13 |
| 设计特征（机械结构及测试点） | 13 |
| DNP 位号 | 1 |
| 唯一逻辑引脚键 | 595 |
| 带编号的实物焊盘 | 612 |
| 无编号钢网特征 / 非镀通孔 | 20 / 6 |
| 物理焊盘对象总数 | 638 |
| 明确 NC 网络名 / 其他有名网络 | 47 / 116 |

以上统计源自冻结工程文件及经过核对的导出，CAM 网络属性统计属于另一种计数口径。源文件一致性不是采购数量或实物验收证明。

## 可下载的数据资料

- [完整元器件图谱 CSV](component-atlas.csv)、[元件用途数据库 TSV](component-roles.tsv)，便于按子系统及位号筛选。
- [物理焊盘表](data/pad-map.csv)、[网络索引](data/net-index.csv)、[封装位置表](data/footprint-locations.csv)、[丝印文字表](data/silkscreen-text.csv)、[引脚审计记录](data/pinmap-audit.json)。
- [基于原始 CAD 几何的板面位置地图 SVG](images/board-location-map.svg)。
- 可复现工具：[元器件图谱生成器](../../tools/generate_component_atlas.py)、[引脚及网络地图导出器](../../tools/export_reference_pinmap.py)。

涉及任何实物操作，应先阅读[工程验收与发布门槛](../VALIDATION.md)。本工程仍为 HOLD；CAD、源文件及主机模拟结果不代表首件或实车测试完成。元器件与引脚参考也记录了设计与采购、历史注释与实际网络之间需要核对的差异。[项目许可说明](../../LICENSE.md)明确材料的使用范围、已授予权利及第三方许可。
