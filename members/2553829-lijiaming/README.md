# 《尖塔契约》冒险扩展、存档与统计

[全组逐文件分工表](../../CONTRIBUTIONS.md)　搜索“李佳明”可查看本人职责与共同修改位置。

**李佳明 · 学号 2553829 · 第 51 组**  
2026 年《程序设计范式》期末项目 · C++17 · Cocos2d-x 4.0 · Win32

我负责随机事件、营地卡牌强化、地图存读档、战斗统计和冒险历史，以及对应的规则测试。可以从 [事件结算](Classes/Expansion/Events/EventManager.cpp#L102-L115)、[单张卡牌强化](Classes/Expansion/Upgrade/CardUpgrade.cpp#L4-L13) 和 [读档后防止重复领奖的测试](Tests/Expansion/EventAdventureIntegrationTest.cpp#L46-L62) 开始检查。

## 代码导览

| 检查内容 | 源码位置 | 可观察的行为 |
| --- | --- | --- |
| 随机事件 | [八种事件](Classes/Expansion/Events/EventCatalog.cpp) · [选项检查与结算](Classes/Expansion/Events/EventManager.cpp#L88-L115) · [事件场景](Classes/Expansion/Events/EventScene.cpp) | 普通战和分支战领奖后，地图各开放一个可跳过的问号节点。事件先在副本上计算效果，通过校验后才写回本局状态。 |
| 营地卡牌强化 | [强化规则](Classes/Expansion/Upgrade/CardUpgrade.cpp) · [营地操作](Classes/Expansion/Upgrade/AdventureUpgrade.cpp) · [选牌界面](Classes/Expansion/Upgrade/UpgradePanel.cpp) | 简单、正常、困难难度下，在首领前营地选一张牌强化。两张同名牌中只有选中的那张带加号。强化和休整、补牌共用一次机会。 |
| 地图存读档 | [地图快照](Classes/Persistence/AdventureSave.cpp) · [恢复冒险](Classes/Persistence/AdventureRestore.cpp#L7) · [事件记录](Classes/Expansion/Persistence/EventStateCodec.cpp) | 结算事件后回到地图保存，重启读档。生命、牌组和事件结果保留，同一节点只能结算一次。 |
| 战斗统计与历史 | [单局统计](Classes/Statistics/AdventureSession.cpp) · [历史筛选](Classes/Statistics/HistoryOverview.cpp) · [界面](Classes/PersonalUi/ProgressPanels.cpp) | 读档前后的战斗计入同一局。结算后可从主菜单按角色、难度筛选历史，比较路线数据。 |
| 回归测试 | [事件与冒险](Tests/Expansion/EventAdventureIntegrationTest.cpp#L46-L79) · [卡牌强化](Tests/Expansion/CardUpgradeIntegrationTest.cpp) · [重启续玩](Tests/Persistence/CheckpointRestartTest.cpp) | 祭坛测试检查读档后再次选择会返回 `Resolved`，生命保持 24，并在下一场战斗中验证遗物被动。 |

[事件接口](Classes/Expansion/Events/AdventureEvent.h) 中，EventEffect 用虚函数把选项检查和执行分开，新增效果时复用统一结算流程。std::vector 保存有顺序的卡牌实例，能区分同名副本。std::optional 表达未指定目标或未获得奖励，避免用合法下标 0 表示空值。

## 独立运行规则测试

在仓库根目录使用 PowerShell，准备 Git、CMake 3.15 以上和 Visual Studio 2022 的 C++ 桌面工具及 Win32 SDK。无需引擎或素材。

```powershell
& .\members\2553829-lijiaming\Verify.ps1
```

[验收脚本](Verify.ps1) 将[黄楚雄的基线](../2554411-huangchuxiong/)复制到新建的临时目录，仅在副本应用[接入差异](integration.patch)，核对文件摘要，再构建三个测试工程。输出目录在运行时打印。基线更新导致校验失败时，请使用本归档提交对应的完整仓库快照。

2026-12-24 在组仓库基线 `3dfc562` 的临时副本实测 Win32 Release 共 10/10 通过。原有 Adventure 1 项，[Acceptance](Tests/Acceptance/) 含验收、存档、重启及统计 5 项，[Expansion](Tests/Expansion/) 含升级和事件 4 项。MSBuild 对临时路径提示 MSB8029。本次未运行图形界面或联机测试。

## 个人版本与团队终版的对应关系

本目录保留黄楚雄交付单机核心后、团队整合联机前的冒险扩展。完整游戏的构建、启动和联机准备见团队最终交付包。

- [逐文件对照表](comparison.csv) 列出 50 份新增文件和 13 份共同接入文件。组员原有文件的接入改动保存在[补丁](integration.patch)中。
- 我提出了地图存档、单张强化和事件领奖等玩法要求。Codex 据此编写文末所列扩展代码、接入改动及测试，并协助编译验证和整理文档。相关 AI 对话记录需另随课程材料提交。
- 本分支集中归档个人交接版，提交时间反映归档时间。各阶段的设计和验证见[存档与统计](docs/MyContribution.md)、[卡牌强化](docs/Expansion/CardUpgradeDelivery.md)和[随机事件](docs/Expansion/RandomEventDelivery.md)。

## 逐文件说明

<details>
<summary>查看 16 个新增游戏实现、6 个原有文件的接入改动和 9 个新增测试</summary>

### 新增的 16 个游戏实现文件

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

### 组员原有的 6 个接入文件

下表链接指向黄楚雄交接时的源码。我的贡献只包括[接入补丁](integration.patch)中对应的改动。补丁还涉及 4 个头文件和 2 个 CMake 文件，完整路径见[逐文件对照表](comparison.csv)。

| 功能 | 文件 | 用途 |
| --- | --- | --- |
| 冒险流程 | [AdventureRun.cpp](../2554411-huangchuxiong/Classes/AdventureRun.cpp) | 把事件对牌组的改动带入后续战斗 |
| 战斗界面 | [BattleHud.cpp](../2554411-huangchuxiong/Classes/BattleHud.cpp) | 在手牌和牌组中显示强化标记 |
| 战斗场景 | [BattleScene.cpp](../2554411-huangchuxiong/Classes/BattleScene.cpp) | 传入强化状态、额外遗物，收集战斗结果 |
| 主菜单 | [MainMenuLanding.cpp](../2554411-huangchuxiong/Classes/MainMenuLanding.cpp) | 增加读档和历史入口 |
| 地图和菜单 | [MainMenuScene.cpp](../2554411-huangchuxiong/Classes/MainMenuScene.cpp) | 接入问号节点、营地面板、存档和历史 |
| 战斗规则 | [SoloCombat.cpp](../2554411-huangchuxiong/Classes/SoloCombat.cpp) | 抽牌和弃牌时保留强化标记，结算强化效果和额外遗物 |

### 新增的 9 个测试文件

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

</details>
