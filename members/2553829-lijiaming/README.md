# 《尖塔契约》冒险扩展、存档与统计

**李佳明 · 学号 2553829 · 第 51 组**  
2026 年《程序设计范式》期末项目 · C++17 · Cocos2d-x 4.0 · Win32

我负责单机冒险中的随机事件、营地卡牌强化、地图存读档、战斗统计和历史记录。单机基础工程由黄楚雄提供，联机由另一位组员负责。

## 游戏里怎么验证

- 普通战和分支战领奖后，地图各有一个可选的问号节点。完成事件后保存、读档，再次查看节点，检查奖励是否只能领一次。
- 在简单、正常或困难难度下，进入首领前营地。选两张同名牌中的一张强化，进入战斗后查看哪张带加号。强化和休整、补牌共用一次机会。
- 在地图上保存，重启后读档，核对生命、强化和事件结果。冒险结束后从主菜单查看历史，按角色和难度筛选，比较不同路线的战斗数据。

## 新增的 16 个游戏实现文件

| 功能 | 文件 | 用途 |
| --- | --- | --- |
| 随机事件 | [AdventureEventAccess.cpp](Classes/Expansion/Events/AdventureEventAccess.cpp) | 从地图进入事件，把选择结果写回冒险 |
| 随机事件 | [EventCatalog.cpp](Classes/Expansion/Events/EventCatalog.cpp) | 定义八种事件、可选操作和效果 |
| 随机事件 | [EventManager.cpp](Classes/Expansion/Events/EventManager.cpp) | 抽取事件、判断选项是否合法、阻止重复领奖 |
| 随机事件 | [EventScene.cpp](Classes/Expansion/Events/EventScene.cpp) | 显示事件、处理选牌和返回地图 |
| 事件存档 | [EventStateCodec.cpp](Classes/Expansion/Persistence/EventStateCodec.cpp) | 保存和读取节点及结算状态 |
| 营地强化 | [AdventureUpgrade.cpp](Classes/Expansion/Upgrade/AdventureUpgrade.cpp) | 检查营地机会并记录所选的卡牌位置 |
| 营地强化 | [CardUpgrade.cpp](Classes/Expansion/Upgrade/CardUpgrade.cpp) | 计算强化后的数值，限制每个副本只能强化一次 |
| 营地强化 | [UpgradePanel.cpp](Classes/Expansion/Upgrade/UpgradePanel.cpp) | 显示选牌面板和强化前后对比 |
| 地图存档 | [AdventureRestore.cpp](Classes/Persistence/AdventureRestore.cpp) | 把读出的数据恢复为可以继续的冒险 |
| 地图存档 | [AdventureSave.cpp](Classes/Persistence/AdventureSave.cpp) | 生成、校验和读写地图快照 |
| 地图存档 | [RecordFile.cpp](Classes/Persistence/RecordFile.cpp) | 检查文件版本、长度和校验值，处理文件写入失败 |
| 个人界面 | [PersonalProgress.cpp](Classes/PersonalUi/PersonalProgress.cpp) | 衔接新局、读档、战斗统计和历史写入 |
| 个人界面 | [ProgressPanels.cpp](Classes/PersonalUi/ProgressPanels.cpp) | 绘制存读档提示、历史列表和筛选控件 |
| 统计与历史 | [AdventureHistory.cpp](Classes/Statistics/AdventureHistory.cpp) | 累计出牌、伤害等战斗数据，读写冒险历史 |
| 统计与历史 | [AdventureSession.cpp](Classes/Statistics/AdventureSession.cpp) | 把读档前后的多场战斗记在同一局中 |
| 统计与历史 | [HistoryOverview.cpp](Classes/Statistics/HistoryOverview.cpp) | 按角色、难度筛选，比较路线数据 |

## 组员原有的 6 个接入文件

下表链接指向黄楚雄交接时的源码。我的贡献只包括[接入补丁](integration.patch)中对应的改动。补丁还涉及 4 个头文件和 2 个 CMake 文件，完整路径见[逐文件对照表](comparison.csv)。

| 功能 | 文件 | 用途 |
| --- | --- | --- |
| 冒险流程 | [AdventureRun.cpp](../2554411-huangchuxiong/Classes/AdventureRun.cpp) | 把事件对牌组的改动带入后续战斗 |
| 战斗界面 | [BattleHud.cpp](../2554411-huangchuxiong/Classes/BattleHud.cpp) | 在手牌和牌组中显示强化标记 |
| 战斗场景 | [BattleScene.cpp](../2554411-huangchuxiong/Classes/BattleScene.cpp) | 传入强化状态、额外遗物，收集战斗结果 |
| 主菜单 | [MainMenuLanding.cpp](../2554411-huangchuxiong/Classes/MainMenuLanding.cpp) | 增加读档和历史入口 |
| 地图和菜单 | [MainMenuScene.cpp](../2554411-huangchuxiong/Classes/MainMenuScene.cpp) | 接入问号节点、营地面板、存档和历史 |
| 战斗规则 | [SoloCombat.cpp](../2554411-huangchuxiong/Classes/SoloCombat.cpp) | 抽牌和弃牌时保留强化标记，结算强化效果和额外遗物 |

## 新增的 9 个测试文件

| 功能 | 文件 | 用途 |
| --- | --- | --- |
| 冒险验收 | [AdventureAcceptance.cpp](Tests/Acceptance/AdventureAcceptance.cpp) | 检查单机规则及边界情况 |
| 卡牌强化 | [CardUpgradeIntegrationTest.cpp](Tests/Expansion/CardUpgradeIntegrationTest.cpp) | 验证强化牌进入冒险和战斗后的效果 |
| 卡牌强化 | [CardUpgradeTest.cpp](Tests/Expansion/CardUpgradeTest.cpp) | 验证数值、同名副本互相独立和重复强化限制 |
| 随机事件 | [EventAdventureIntegrationTest.cpp](Tests/Expansion/EventAdventureIntegrationTest.cpp) | 验证地图流程、后续战斗和读档结果 |
| 随机事件 | [EventSystemTest.cpp](Tests/Expansion/EventSystemTest.cpp) | 验证抽取、选项限制与结算 |
| 读档 | [AdventureRestoreTest.cpp](Tests/Persistence/AdventureRestoreTest.cpp) | 验证读档后能从正确的地图节点继续 |
| 重启续玩 | [CheckpointRestartTest.cpp](Tests/Persistence/CheckpointRestartTest.cpp) | 分两次启动程序检查记录能否恢复 |
| 文件读写 | [PersistenceTest.cpp](Tests/Persistence/PersistenceTest.cpp) | 检查版本和损坏记录处理 |
| 统计 | [StatisticsTest.cpp](Tests/Statistics/StatisticsTest.cpp) | 检查战斗数据累计和历史记录 |

## 三个 C++ 设计选择

[事件接口](Classes/Expansion/Events/AdventureEvent.h) 中，EventEffect 用虚函数把选项检查和执行分开，新增效果时复用统一结算流程。std::vector 保存有顺序的卡牌实例，能区分同名副本。std::optional 表达未指定目标或未获得奖励，避免用合法下标 0 表示空值。

## 独立运行规则测试

在仓库根目录使用 PowerShell，准备 Git、CMake 3.15 以上和 Visual Studio 2022 的 C++ 桌面工具及 Win32 SDK。无需引擎或素材。

```powershell
& .\members\2553829-lijiaming\Verify.ps1
```

[验收脚本](Verify.ps1) 将[黄楚雄的基线](../2554411-huangchuxiong/)复制到新建的临时目录，仅在副本应用[接入差异](integration.patch)，核对文件摘要，再构建三个测试工程。输出目录在运行时打印。基线更新导致校验失败时，请使用本归档提交对应的完整仓库快照。

2026-12-24 在组仓库基线 `3dfc562` 的临时副本实测 Win32 Release 共 10/10 通过。原有 Adventure 1 项，[Acceptance](Tests/Acceptance/) 含验收、存档、重启及统计 5 项，[Expansion](Tests/Expansion/) 含升级和事件 4 项。MSBuild 对临时路径提示 MSB8029。本次未运行图形界面或联机测试。

## 分工和 AI 使用

- **游戏功能**　我在 Codex 辅助下完成了随机事件、卡牌强化、存读档和战斗统计。我提出玩法需求和接入限制，例如只在地图存档、强化只作用于选中的卡牌副本、读档后不能重复领取事件奖励。Codex 根据这些要求生成了上表 16 个游戏实现文件、配套头文件，以及组员原有文件中的接入改动。
- **自动化测试**　Codex 编写了上表 9 个测试文件及配套构建配置，运行了编译和自动化测试。验收脚本和逐文件对照表也由 Codex 生成。
- **文档**　Codex 起草了个人模块的设计说明、测试报告和 README，并按功能整理了源码链接。课程要求的相关 AI 对话原文需随课程材料另交。

本分支集中归档了个人交接版。早期文档中的开发计划和 Git 状态对应当时的进度。各阶段实现见[存档与统计](docs/MyContribution.md)、[卡牌强化](docs/Expansion/CardUpgradeDelivery.md)和[随机事件](docs/Expansion/RandomEventDelivery.md)。完整游戏和联机运行方式以小组最终交付包为准。
