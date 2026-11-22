# 源码研究与实现边界

本项目为独立 C++ 实现，当前没有复制或编译 SpringSharp 的 C# 源代码。反编译参考目录为 `C:/Users/86199/Desktop/SpringSharp3b3_zh-CHS`。

已检查：

- `HullControl.cs:1063`：按主尺度与方形系数计算排水量；`wettedSurface` 使用经验公式。
- `EngineControl.cs:268`：摩擦与兴波阻力经验计算，结果直接更新界面。
- `EngineControl.cs` 的 `speedBtn_Click`：通过反复修改文本框逐级搜索速度。
- `PerformanceControl.cs:198`：稳性评分；随后推算 metacentre 和 rollPeriod。
- `PerformanceControl.cs:388`：纵向强度评分，尚不代表船体梁应力。
- `ArmourControl.cs:477`：装甲面积、厚度及单位系数计算。
- `MainForm.cs:245`：第三版逐行文本读取 280 项，第二版读取 136 项。
- `.csproj`：目标 Framework 3.5；引用的 ldr 源文件未包含在提供目录中。

当前新代码完成独立静水力积分和重量重心计算，旧程序数值兼容尚未实现。`.sship` 导入必须先建立完整字段映射、单位转换和坏文件测试，不能只取主尺度后将其称为完整导入。

外部候选：

- OCCT：船体曲面、交互选择和 CAD 文件接口。当前尚未接入。
- BEMRosetta：C/C++ 接口与水动力数据交换。当前尚未接入。
- Capytaine：静水力和线性波浪响应的独立对照。当前尚未运行交叉验证。
- OpenFOAM：后续离线 CFD。当前尚未安装。

优先保持独立计算核心与明确的模型版本，再扩展几何和求解器。Qt 用于桌面、JSON 和文件原子保存；核心数值库只使用 C++ 标准库。
