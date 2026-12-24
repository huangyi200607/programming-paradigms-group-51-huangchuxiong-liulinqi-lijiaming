# 《尖塔契约》冒险扩展、存档与统计

**李佳明 · 学号 2553829 · 第 51 组**  
2026 年《程序设计范式》期末项目 · C++17 · Cocos2d-x 4.0 · Win32

本目录归档我在黄楚雄单机交接版上负责的扩展。优先检查 [事件结算](Classes/Expansion/Events/EventManager.cpp)、[单卡强化](Classes/Expansion/Upgrade/CardUpgrade.cpp) 和 [存档恢复](Classes/Persistence/AdventureRestore.cpp)。联机及原始单机核心由其他成员负责。

## 代码导览

| 模块 | 实现入口 | 游戏内核查方法 |
| --- | --- | --- |
| 随机事件 | [效果与选项](Classes/Expansion/Events/EventCatalog.cpp) · [场景](Classes/Expansion/Events/EventScene.cpp) · [冒险接口](Classes/Expansion/Events/AdventureEventAccess.cpp) | 普通战领奖后、分支战领奖后各有一个可选问号节点。八种事件可改变生命、牌组或遗物。确认后回到地图，读档不能重复领奖。 |
| 营地强化 | [卡牌实例](Classes/Expansion/Upgrade/CardUpgrade.h) · [强化界面](Classes/Expansion/Upgrade/UpgradePanel.cpp) | 简单、正常或困难难度下，在首领前营地选一张牌强化。仅该副本带加号，保留原有品质机制。 |
| 地图存档 | [文件校验](Classes/Persistence/RecordFile.cpp) · [快照](Classes/Persistence/AdventureSave.cpp) · [事件编解码](Classes/Expansion/Persistence/EventStateCodec.cpp) | 在地图保存，重启读取，核对生命、强化和事件结果。战斗中不提供即时保存。 |
| 统计与历史 | [会话](Classes/Statistics/AdventureSession.cpp) · [历史](Classes/Statistics/AdventureHistory.cpp) · [总览](Classes/Statistics/HistoryOverview.cpp) · [面板](Classes/PersonalUi/ProgressPanels.cpp) | 结算后从主菜单查看逐战数据，按角色和难度筛选并比较路线。 |

[事件接口](Classes/Expansion/Events/AdventureEvent.h) 中，EventEffect 用虚函数把选项检查和执行分开，新增效果时复用统一结算流程。std::vector 保存有顺序的卡牌实例，能区分同名副本。std::optional 表达未指定目标或未获得奖励，避免用合法下标 0 表示空值。

## 独立运行规则测试

在仓库根目录使用 PowerShell，准备 Git、CMake 3.15 以上和 Visual Studio 2022 的 C++ 桌面工具及 Win32 SDK。无需引擎或素材。

```powershell
& .\members\2553829-lijiaming\Verify.ps1
```

[验收脚本](Verify.ps1) 将[黄楚雄的基线](../2554411-huangchuxiong/)复制到新建的临时目录，仅在副本应用[接入差异](integration.patch)，核对文件摘要，再构建三个测试工程。输出目录在运行时打印。基线更新导致校验失败时，请使用本归档提交对应的完整仓库快照。

2026-12-24 在组仓库基线 `3dfc562` 的临时副本实测 Win32 Release 共 10/10 通过。原有 Adventure 1 项，[Acceptance](Tests/Acceptance/) 含验收、存档、重启及统计 5 项，[Expansion](Tests/Expansion/) 含升级和事件 4 项。MSBuild 对临时路径提示 MSB8029。本次未运行图形界面或联机测试。

## 归属与交付边界

- [逐文件对照表](comparison.csv) 中 new 是个人模块 30 份源码、12 份测试及配置、8 份阶段文档。integration 是 13 份共同文件的接入差异，仅提交补丁。SHA-256 按 LF 换行计算，基线来自原交接 ZIP，接入版是个人交付时的版本。
- 黄楚雄的源文件、原测试、素材、引擎和团队最终联机整合版均不重复收录。完整游戏的构建、启动和联机准备请使用团队交付包。不要将补丁直接应用到团队终版。
- [个人贡献](docs/MyContribution.md)、[升级交付](docs/Expansion/CardUpgradeDelivery.md)、[事件交付](docs/Expansion/RandomEventDelivery.md) 按阶段记录接口变化和 AI 使用。文档中的 Git 状态与测试结论对应各自交接时间。
- Codex 生成个人模块代码、接入差异、测试及文档，并辅助本次归档与验证。提交时间反映集中归档时间。课程要求的 AI 对话原文需另随课程材料提交，本目录未公开私人对话。
