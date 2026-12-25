# 个人贡献与交付基线

本页的七个原有文件记录对应存档与统计阶段。卡牌升级接入后的累计差异及新增源码见 [卡牌升级交付记录](Expansion/CardUpgradeDelivery.md)。

随机事件接入的新增源码、原文件接入用途和 AI 使用记录见 [随机事件交付记录](Expansion/RandomEventDelivery.md)。

个人模块负责交接核对、课程规则验收、地图存档与恢复、战斗统计、冒险历史和游戏内面板。

## 文件归属

| 归属 | 本轮清单 |
| --- | --- |
| 原有组员交付 | ZIP 中的游戏和平台文件、原有测试、素材和交接文档。游戏规则和原始素材归原作者。 |
| 个人模块新增 | `Classes/Persistence/RecordFile.h/.cpp`、`Classes/Persistence/AdventureSave.h/.cpp`、`Classes/Persistence/AdventureRestore.cpp`、`Classes/Statistics/AdventureHistory.h/.cpp`、`Classes/Statistics/AdventureSession.h/.cpp`、`Classes/Statistics/HistoryOverview.h/.cpp`、`Classes/PersonalUi/PersonalProgress.h/.cpp`、`Classes/PersonalUi/ProgressPanels.h/.cpp` |
| 个人验收新增 | `Tests/Acceptance/CMakeLists.txt`、`Tests/Acceptance/AdventureAcceptance.cpp`、`Tests/Persistence/PersistenceTest.cpp`、`Tests/Persistence/AdventureRestoreTest.cpp`、`Tests/Persistence/CheckpointRestartTest.cpp`、`Tests/Persistence/RunCheckpointRestart.cmake`、`Tests/Statistics/StatisticsTest.cpp` |
| 个人文档新增 | `docs/MyModuleDesign.md`、`docs/MyModuleTestReport.md`、`docs/MyContribution.md`、`docs/ExistingIssues.md` |
| 共同接入文件 | 下表列出交付 ZIP 中实际有编辑的七个文件。 |
| 第三方 | `cocos2d/` 内的引擎和依赖，包含原交付许可。 |

交付 ZIP 的 SHA-256 为 `E965462C01DBA7EC0914A0B5760337D78492C736AA2895FD265357ABD65E4484`。接入前逐一比对 4,155 个交付文件，差异为零。接入后重验，差异为下表的七个文件。外部交接说明和 ZIP 内同名说明的 SHA-256 一致。

| 原有文件 | 修改原因 |
| --- | --- |
| `CMakeLists.txt` | 把存档、统计和面板的新增源码编入游戏。 |
| `Classes/AdventureRun.h` | 声明地图快照恢复入口。 |
| `Classes/BattleScene.h` | 保存当前正式单机战斗的统计收集器。 |
| `Classes/BattleScene.cpp` | 转发规则动作结果和结算摘要。 |
| `Classes/MainMenuScene.h` | 声明面板页面、提示、筛选及翻页状态。 |
| `Classes/MainMenuScene.cpp` | 新局初始化统计会话，接入地图保存、读取恢复、历史渲染及筛选、结算写入重试。 |
| `Classes/MainMenuLanding.cpp` | 增加主菜单读取存档和历史入口，进入历史时重置筛选。 |

按本轮指示暂缓 Git 操作。文件系统检查在工作目录和解压根目录均未发现 `.git`，远程仓库状态留待小组启用 Git 后确认。届时可从原始 ZIP 单独导入交付基线，明确记录团队来源，再从基线创建 `feature/persistence-statistics`。计划按规则验收、地图存档、战斗统计与历史、界面和最小接入拆分提交。团队确认基线版本和入库方式后执行。

个人模块源码、个人测试及其 CMake 文件、上表所列的最小接入改动由 Codex 生成并实际编译测试。四份报告也由 Codex 起草。基线源码、素材和原有测试来自交付 ZIP。
