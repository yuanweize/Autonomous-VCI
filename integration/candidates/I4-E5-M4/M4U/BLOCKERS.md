# Release gates / 未关闭项

**暂停后端对插件选购 / Rear pair on hold.** 12110250 与 12110252 按当前假设定位，推进 0.25 mm 时供应商 STEP 重叠 14.686 mm³。插合基准未确认，模型端面封闭。需厂家配对图、锁扣、端子及实物复核，不能由此判定实物不兼容。No order until the datums, contacts, retention and pull path are confirmed.

**Only unpowered trial printing and offline simulation are open.** No physical unit exists in this record. Each row below needs its own evidence. A tag, CAD clearance, resistor code or software acceptance flag cannot waive a gate.

| Severity | Gate and closure evidence / 解除条件 |
|---|---|
| Critical | No vehicle, programming, live bus or power. 首件、绝缘、反灌、失效静默、热、EMC、激活输出、误接、接地偏移均无实测。功能隔离不能承担安全隔离。按 [50 项](review/acceptance.csv) 留存仪器、校准、原始波形、设备号与双人复核。实车只读 P16 须另行批准，不能用台架通过替代。 |
| Critical | Connector retention, H1 vs D1 and housing orientation. 插芯依赖包覆，实物接点、锁止、挤压和线规未核。TrialBoot 只定位，不作拉力保持。收敛有完整保持机构的插接件、压接与拉脱后复核。F11 车型、软件授权、地址方式和互操作均未知。 |
| High | No PCB/PCBA order. ID-1 owner approval outstanding for wordmark, DESIGNED BY WEIZE YUAN · 2026, ENGINEERING SAMPLE, DLC chart, black solder mask, white legends and exposed ENIG ground mark. 改字须新 r 号并重做同版校验。J1 四个外侧 GND 焊盘靠定位柱端短 0.06 mm，先索取 GCT/EMS 书面认可。若无法取得，须单独风险决定和首件切片、推拉验证，当前无豁免。 |
| High | [EQ-01…13](review/EQ.md) 全开。叠层、阻抗、孔、隔离、工艺边、标识、损耗与烘烤均无回签。EMS 核实 U7、Y1、R80、F2 后缀、旋转、钢网及 Q30/Q31 不可混装。U1 落地焊盘、天线和高度按实物重核。 |
| High | [A-b only](review/A-b.csv) · 5 bare boards, 2 standard assemblies, 3 each of U1 / U13 / U14 / U10 / L1 including one spare. Ignore old five-assembly quantity 7. No current stock, price or delivery guarantee. [U1 listing](https://www.digikey.com/en/products/detail/espressif-systems/ESP32-S31-WROOM-3-N16R16V/29821761) and [TI U14](https://www.ti.com/product/UCC33420-Q1/part-details/UCC33420QRAQRQ1) identify parts only. UCC33420RAQR is a non-Q1 alternate, not approved for substitution. Verify source, lot, MSL, package, feeder quantity and temperature before buying. |
| High | 供电切换行为模型、超限电流、ADC 注入、U14 降额、T1 0–70°C 与商规电源器件、CAN 唤醒和休眠均待实测。P3/P4/P5/P7/P13/P17。USB HS、MDI 跨层、双路 CAN 需 P10、线缆和整机预兼容。 |
| Medium | 打印翘曲、光串扰、螺纹寿命、薄垫、实板厚度、粗包胶和粗护套待样件。P12 见 [装配卡](BUILD.md)。未验证整机 RF、热、握持、振动、耐液体或长期车内环境。 |

Do not place orders or send for sign-off from this package. No mould, certification, manufacturing or award claim.
