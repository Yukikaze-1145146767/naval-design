# 2026-10-30 代码审查与修复

本轮重点审查项目加载/保存、表单编辑状态、结果分区、武备输入边界和现有测试。以当前源码为准，保留已有 0.4 实现。DSH-HANDOFF.md 是历史交接快照，其“武备未测试”等内容已经过时。

## 已复现并修复

| 优先级 | 触发与原行为 | 修复 |
|---|---|---|
| P1 | 一行数量输入为无效文本后，添加同组记录或删除另一条记录，会清空整组错误；下一次计算可以使用此前的旧数值，用户输入被丢弃。 | 添加行不再清错；删除行只删除该行状态，后续行的错误和草稿按新索引迁移。 |
| P1 | 无效数值保留在 TextField 中，编辑另一字段会更新完整 JSON、重建 Repeater，从而把无效输入替换为旧值，但原错误仍阻止计算。 | 增加独立的字段草稿，重建表单时优先显示草稿；纠正该字段后才删除其草稿和错误。 |
| P2 | 已保存项目的 TextField 正在输入时，dirty/stale 直到 editingFinished 才更新，关闭窗口可能漏掉放弃修改提示。 | 在 textEdited 时立即标记未保存及结果过期。 |
| P2 | GZ 和纵向载荷已计算后，再点击同一项目的基础计算，会重置可选分区，并递增 revision。 | 相同文本命中已成功计算的快照，保留分区和 revision；不同文本仍重新计算并清除旧分区。 |
| P2 | 武备中心和分布长度各自有限，但 x ± length/2 溢出时，持久化校验仍接受。 | 炮座和弹药分别检查两个端点有限性，与普通重量分布保持一致。 |

涉及实现：`ui/Main.qml`、`src/controller.cpp`、`src/core.cpp`。新增 `tests/ui_tests.cpp` 并接入 CMake；扩充 `tests/project_tests.cpp`。本轮不改 schema 和数值模型版本。

## 验证证据

1. 原有 7 个 CTest 目标全部通过，说明原有测试未覆盖这些缺陷。
2. 新增回归测试在修复前失败：项目测试报告 `Invalid input was accepted`，4 个界面/控制器案例分别报告草稿丢失、错误被清除、未标记 dirty 和结果分区被清除。
3. 修复后 8 个 CTest 目标全部通过。包含原有 core、resistance、stability、strength、historical、project、desktop，以及新增 ui_regressions。两组真实 QML 测试无运行时 warning。
4. 已更新 dist；部署后的桌面 smoke 和武备方箱 CLI 在精简 PATH 下通过，build/dist 的桌面和 CLI 可执行文件 SHA-256 一致。两种打包脚本均补充复制审查文档，PowerShell 脚本已检查语法，本轮未执行 Git Bash 脚本。

当前 CTest 原始输出在 `build/Testing/Temporary/LastTest.log`，后续运行会覆盖。数值与集成覆盖范围见 VALIDATION.md。offscreen 测试不代表视觉或硬件渲染验收。

## 后续边界

- 计算仍在 UI 线程同步执行，JSON 更新仍会重建表单。此次解决已复现的数据状态问题，没有实现异步计算或强类型列表模型。
- revision 目前标识最后成功计算的项目文本；仅格式变化也会触发重算。迁移后台计算时仍需独立的编辑 revision 和过期结果校验，不能直接把当前 revision 当作编辑版本。
- 本轮未重推导船舶工程公式，未重新核验历史数据来源，也没有实现完整浮态耦合、液舱重分布、结构强度评估或 SPS 导入。既有测试通过不能视作这些能力已经完成。
