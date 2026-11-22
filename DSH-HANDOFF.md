# DSH 接手说明

> 历史交接快照（2026-10-25），以下“未测试”“dist 落后”“已暂停”等描述只代表当时状态。2026-10-30 用户重新授权 review 和修改；当前源码已有武备和 schema v5 测试，本轮又修复编辑状态、结果缓存和武备分布端点校验。当前结果请看 [REVIEW.md](REVIEW.md) 和 [VALIDATION.md](VALIDATION.md)，不要重复执行本文已过时的第一步。

用户目标：开发面向 1890—1950 年海军舰船概念设计的现代 SpringSharp 类桌面工具。用户已要求 Codex 停止继续开发，由 DSH 接手。本文整理架构、方法、伪代码和当前交接边界，不表示项目已经完成。

## 1. 当前状态与第一步

项目：`C:\Users\86199\Documents\ChatGPT\zzz\naval-design`

参考反编译代码：`C:\Users\86199\Desktop\SpringSharp3b3_zh-CHS`

**源码比 dist 中的程序更新。** 上一批纵向载荷版本已经完成构建、六组 CTest 和独立部署启动检查。最后日志为 `build/Testing/Temporary/LastTest.log`，时间 2026-10-25 13:25。之后增加的武备功能尚未构建、测试或重新打包。不要把旧日志当成武备功能已通过的证据。

本次未完成改动集中在：

- `include/naval/core.hpp`：新增 Armament、Design.armament 和结果重量分项。
- `src/core.cpp`：武备校验、炮座和弹药自动重量、重心联动。
- `src/project.cpp`：项目 schema 从 v4 升为 v5；武备序列化与报告分项。
- `ui/Main.qml`：武备表单、字段中文标签、武备汇总。
- `ui/HullView.qml`：炮组重心标记。

**已知需要先修复的测试问题：** `tests/project_tests.cpp` 的非法版本测试仍替换 `"version": 4`，而当前序列化输出 v5。这会使替换失效、合法输入进入非法输入测试。应使用 QJsonObject 修改 version=99，避免以后再次依赖字符串替换。不要为通过测试而降低校验。

接手顺序：阅读当前文件 → 补完武备测试和文档 → 一次构建测试 → 修复具体失败 → 打包。暂停前没有新启动的构建或测试进程需要接管。

## 2. 技术选择与模块边界

使用 **C++20 + Qt 6 / QML**。数值核心不依赖 Qt；Qt Core 负责 JSON/文件，Qt Quick 负责桌面。选择 C++ 主要为后续 CAD/水动力 C++ 生态衔接，当前并未接入这些外部求解器。

| 层 | 文件 | 职责 |
|---|---|---|
| 模型 | include/naval/core.hpp、resistance.hpp | Design、站线、重量、装甲、动力、开口、武备和结果 |
| 几何 | src/hull.cpp | 参数化概念船体，匹配实际离散 Cb/Cm |
| 平浮 | src/core.cpp | 校验、有效重量、静水力、平衡吃水、初稳性 |
| 纵倾 | src/trim.cpp | 倾斜水线积分、自由纵倾、累计浮力积分 |
| 阻力动力 | src/resistance.cpp | Holtrop 1982、轴功率、油耗、航程 |
| 横倾稳性 | src/stability.cpp | 固定零纵倾 GZ、开口浸水检测 |
| 纵向载荷 | src/strength.cpp | 等效静水梁剪力与弯矩，非结构强度判定 |
| 持久化 | src/project.cpp | schema 迁移、原子保存、各类报告 |
| 应用 | src/controller.cpp、cli.cpp | 用例入口和错误呈现 |
| 界面 | ui/*.qml | 表单、图表、线框、文件对话框 |
| 验证 | tests/*.cpp、src/desktop.cpp | 数值、往返、真实 QML 集成测试 |

目前计算同步执行。Main.qml 以完整 JSON 文本同步各个表单，方便原型迭代，但不适合继续无限扩张。建议后续迁移为强类型 QAbstractListModel + 编辑命令；数值任务放后台线程，返回结果时比对项目 revision，防止旧计算覆盖新输入。

```text
编辑命令 -> 校验 -> 更新 Design / revision++ -> 结果标记过期
计算按钮 -> 捕获不可变 Design 快照和 revision -> 后台计算
任务完成 -> 若 revision 仍匹配则发布结果，否则丢弃该结果
保存 -> 校验当前 Design -> schema JSON -> 原子替换文件
```

## 3. 数据约定

- 内部 SI：m、kg、s、N；动力接口显式使用 kW，航速使用 kn。
- x 从艏向艉递增，y 横向，z 从龙骨向上；默认 rho=1025 kg/m³。
- 对称船体由 Station(x, offsets[z, half_breadth]) 表示，各站共用递增 z 网格。当前不支持多值横剖面、独立洞孔、悬伸和舷弧。
- Weight.length_m=0 是集中重量；正值是在重心两侧对称的纵向均布长度。
- 动力、燃料、装甲、武备和弹药通过 effective_weights 统一汇总。其他模块不能各自重复增加这些重量。
- schema v1：基础站线与重量；v2：动力、阻力、装甲；v3：开口；v4：重量分布长度；v5：武备。旧版本缺少的功能迁移为空或关闭，不虚构历史参数。
- 模型版本与文件 schema 是两种版本。当前显示 model_version=0.3.0；武备完成后统一更新版本和文档。

## 4. 已实现方法与准确性边界

### 平浮静水力

横剖面半宽沿 z 分段线性；截面积和垂向矩解析积分。沿 x 对相邻站插值，用 Simpson 积分体积、水线面积及矩。湿面积使用裁剪三角面片，与体积插值存在离散差异，需要网格收敛检查。

```text
W = effective_weights(design)
mass, CG = 汇总质量与一阶矩
二分吃水 T，使 rho * V(T) = mass
GM_T = KB + I_waterplane_transverse / V - KG - free_surface_correction
独立求解自由纵倾；不要把平浮数据冒充实际纵倾浮态数据
```

### 参数化船型

用正弦幂函数控制艏艉水线收缩，幂函数控制横剖面，连接平行中体，水线上方暂为直舷。先求剖面指数使离散 Cm 满足输入，再求纵向指数使离散 Cb 满足输入。不相容参数直接报告错误，不暗改主尺度。它是原创概念船型，不是历史战舰拟合。

### 自由纵倾

水线：`z=d+s(x-x_mid)`。联合方程：

```text
F1 = V - mass/rho
F2 = Mx - (LCG-x_mid)*V + s*(Mz-KG*V)
```

Mx 关于船中，Mz 关于龙骨。F2=0 使浮心与重心在世界坐标同一竖直线上。按水线跨越垂向网格的位置分段，四点 Gauss 积分；解析一阶导数 + 阻尼 Newton。要求首尾吃水在网格内部、纵倾不超过 10°。不收敛时返回不可用。尚未考虑横倾耦合与液体重分布。

### 阻力、动力和燃料

固定 Holtrop–Mennen **1982** 版本，含黏性、附体、兴波、球艏、艉板、相关阻力；不是 1984 高速公式。默认保守 Fn≤0.40，超范围须显式外推并带警告。

```text
PE = resistance * speed
shaft = PE * (1+sea_margin) / propulsive_efficiency
brake = shaft / transmission_efficiency
fuel_rate = brake * interpolate_sfc(shaft/installed_shaft) + auxiliary_consumption
range = usable_fuel / fuel_rate * cruise_speed
```

耗油率、推进效率和动力比重量是用户假设，未历史校准。航程固定当前排水量，未随燃料消耗迭代减载。当前阻力仍使用平浮参考几何。

论文算例的 RA 有未完全解释差异：按公式计算 220.572230 kN，印刷表值 221.98 kN。保留公式并记录差异，没有调系数凑表值。详见 VALIDATION.md。

### GZ 与进水开口

当前为固定零纵倾、密闭顶面的船体。剖面多边形被倾斜水面裁剪，求面积及形心矩；站间四点 Gauss，二分水面偏移满足质量平衡。

```text
for phi in 0..90 step 5 degrees:
    solve offset so submerged_volume(phi, offset) = mass/rho
    GZ = (TCB-TCG)*cos(phi) + (KB-KG)*sin(phi)
    opening_clearance = cos(phi)*z - sin(phi)*y - offset
找到首次检出的开口浸水采样区间，在区间内二分细化角度
进水之后的 GZ 仅保留为密闭船体诊断值，界面标灰
```

正横倾角表示正 y 侧向下。只检查了该方向；5° 采样可能漏掉区间内短暂浸水。未配置开口是“未评估”，不是“安全”。未建模液舱大角度重分布；不得把小角度自由液面修正直接当成精确大角度模型。

### 静水纵向载荷

使用自由纵倾浮态，沿船长累积等效浮力和重量。位置包括站位、101 个等间距点、均布重量端点、集中重量位置。集中位置保留加载前后两条记录。

```text
for section_x in sorted_locations:
    buoyancy_volume, buoyancy_moments = submerged_prefix(section_x)
    weight_mass, weight_moments = weight_prefix(section_x)
    shear = 前方净等效竖向力在横剖面内的投影
    moment = 前方等效载荷对该剖面龙骨基点的力矩
检查艉端力与力矩残差；峰值只称采样峰值
```

这是浮力等效竖向分布的梁模型，不是三维水压/应力解。轴向字段只是竖向等效载荷的投影，不含真实剖面水压力。尚无波浪载荷、截面模量、屈曲、许用应力或强度合格判定。

## 5. 武备功能：接手后首先完成

只实现舰船重量、空间和库存描述，不包含弹道、射程或火力评分。不要根据口径凭空估计真实炮座重量。

```text
gun_count = mount_count * barrels_per_mount
mount_mass = mount_count * mount_mass_kg
ammo_mass = gun_count * rounds_per_barrel * round_mass_kg
add_weight(mount_mass, mount_CG, mount_distribution_length)
if ammo_mass > 0:
    add_weight(ammo_mass, magazine_CG, magazine_distribution_length)
```

每座完整重量及每发完整弹药重量由用户提供；source_note 保存来源。炮座若已含装甲，不应再重复加同一 ArmourPanel。一个炮组行使用一个合成重心；不同位置的炮座应拆行。当前界面默认值是设计占位假设，不是任何历史型号。

补充验证：

1. 2 座、每座 3 管、每管 100 发、整座 20000 kg、每发完整弹药 60 kg：炮座 40000 kg，弹药 36000 kg，总增重 76000 kg、6 根炮管。
2. 炮座/弹药分别改变位置，应正确改变 LCG、KG、吃水、纵倾和载荷曲线。
3. 零备弹不添加零质量 Weight；负值、非整数数量、溢出必须拒绝。
4. v5 往返保存全部武备字段，v1—v4 迁移为空武备；修正上文的版本测试问题。
5. 桌面实际添加、编辑武备，触发计算，保存重开，再绘制船体标记。
6. 检查新增权重的分布端点溢出、表单文本字段 source_note 和动态重建时的输入状态。
7. 更新 README、VALIDATION、模型版本，再打包；目前 dist 不含武备功能。

## 6. 后续实施顺序与伪代码

### A. 先稳定应用层

统一计算结果快照、项目 revision、错误边界和后台任务。当前 calculateStability/calculateLoads 会先重新计算基础报告，彼此可能覆盖另一个可选结果；宜改成同一 revision 下可独立更新的结果分区。修复无效表单项删除后错误状态残留等编辑边界。避免持续向 Main.qml 堆业务逻辑。

### B. SPS 导入与历史数据

先读 SOURCE-NOTES.md 和参考 MainForm.cs。已有观察：第三版逐行 280 项，第二版 136 项；原逻辑大量位于 UI 类。尚无完整导入器。

```text
读取版本和原始行 -> 严格字段数量检查
逐字段映射 {序号, 原名称, 原单位, 语义, 新字段, 支持情况}
保留原始输入和未映射字段 -> 单位换算 -> 校验
返回 imported_design + 明确的缺失/近似列表
用真实样例对照 SPS 原报告；不能只取主尺度就声称完整导入
```

建立有来源的历史舰船/动力/炮座数据表。区分标准/正常/满载排水量、长吨/公吨、轴功率/指示功率/制动功率、试航/服役航速。保留来源、单位、工况和不确定性。按舰种与年代划分校准集和验证集，不能用同一艘船同时拟合又宣称独立验证。

### C. 联合浮态与液舱

```text
unknowns = sinkage, trim, heel
构造船体坐标下的世界竖直方向 n
按水面裁剪几何，积分 V 和 B
residual = [rho*V-mass, 两个独立水平力臂]
阻尼 Newton / 信赖域求解，限制域并检测回复刚度
在每个试探浮态，按液舱几何和装载体积重算液体 CG
```

先用方箱有限角度解和小角度 GM 极限验证，再接入任意船体。实际倾斜浮态的湿面积、阻力适用参数必须单独处理，不应直接替换平浮结果而不验证回归模型条件。

### D. 结构能力与更高精度求解

先加入有来源的截面板材和纵骨数据，计算中性轴、惯性矩与截面模量，再给出与明确材料/许用条件关联的应力。波浪载荷与规则系数需固定来源和适用范围，不能把静水载荷图称为完整强度校核。

候选生态：OCCT 用于 CAD 几何；Capytaine 用于独立静水力/线性水动力对照；BEMRosetta 用于水动力结果交换；OpenFOAM 用于离线 CFD。均未接入或完成交叉验证。不要让重型 CFD 成为每次表单编辑的必需步骤。

## 7. 构建与交付

在项目目录执行：

```powershell
.\build.ps1 -Package
.\run.ps1
.\dist\naval_cli.exe evaluate .\dist\examples\box.json
.\dist\naval_cli.exe stability .\dist\examples\box.json
.\dist\naval_cli.exe loads .\dist\examples\box.json
```

工具链位于工作区 `.tools/naval-python` 与 `.tools/naval-qt`，Qt 6.8.3、MinGW 13.1、CMake、Ninja。脚本管理 PATH，不必重装。桌面 smoke 使用 `--smoke-test -platform offscreen` 和 `QT_QUICK_BACKEND=software`；这验证真实 QML 行为，不等同于人工视觉或硬件渲染验收。

既有数值检查覆盖 26 个 core、11 个 resistance、9 个 stability、6 个 strength 案例，另有项目与桌面集成组。应按变更范围运行，完成一批后再完整打包；避免为了状态汇报反复完整构建。

不要改动父目录的 Lean/CTC 等无关项目，不要回滚用户变更，不要把 dist 的旧可执行文件当成当前源码的构建结果。详细既有证据见 VALIDATION.md；实现边界和资料入口见 README.md、SOURCE-NOTES.md。

## 8. 可直接给 DSH 的任务

请接手本目录，先阅读 DSH-HANDOFF.md 和当前源码。首先完成尚未验证的武备功能，修复 schema v5 的版本测试，补充质量/重心/持久化/桌面联动测试并构建打包。随后按本文优先级推进：应用层稳定、SPS 字段映射与导入、历史数据校准、联合浮态与液舱、结构能力。普通可逆开发自行执行；不要伪造历史系数、测试证据或完成状态。以实际可运行产物和明确模型边界交付。
