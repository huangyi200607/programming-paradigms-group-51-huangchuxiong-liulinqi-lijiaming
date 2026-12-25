# 接管与测试报告

卡牌升级阶段的 Win32 回归、Expansion 集成测试及界面验收范围见 [卡牌升级交付记录](Expansion/CardUpgradeDelivery.md)。

随机事件接入后的最新回归结果见 [随机事件交付记录](Expansion/RandomEventDelivery.md)。

使用 Visual Studio Community 2022 17.14、MSVC 19.44，生成器为 `Visual Studio 17 2022`，目标为 Win32，配置为 Release。CMake 和 CTest 使用 Visual Studio 随附版本。

| 命令或目标 | 实测结果 |
| --- | --- |
| `cmake -S . -B win32-build -G "Visual Studio 17 2022" -A Win32` | 生成成功 |
| `cmake --build win32-build --config Release --target DeckBuilder --parallel 4` | 成功，生成 `win32-build/bin/DeckBuilder/Release/DeckBuilder.exe` |
| `cmake --build win32-build --config Release --parallel 4` | 成功，生成原有验收程序 |
| `ctest --test-dir win32-build -C Release --output-on-failure` | 原版 1/1 通过，`AdventureRunDemo` |
| 完成接入后重新全量构建及 CTest | Win32 Release 成功，原有验收 1/1 通过 |
| 独立验收构建和 CTest | 个人验收 5/5 通过，详见下表 |

## 复现新增测试

```powershell
cmake -S Tests/Acceptance -B win32-independent -G "Visual Studio 17 2022" -A Win32
cmake --build win32-independent --config Release --parallel 4
ctest --test-dir win32-independent -C Release --output-on-failure
```

| 测试 | 主要覆盖 |
| --- | --- |
| `AdventureAcceptance` | 非法索引、目标、能量和出牌阶段；无效出牌状态保持；固定种子洗牌复现、牌组守恒与能量恢复；毒伤预测跨越狂暴阈值并和实际敌方行动一致 |
| `PersistenceTest` | 地图限制，选牌、营地、撤退后快照，存档替换，错误输入保留旧档，缺失、CRC 错误、尾部多余字节、未来版本、语义非法 |
| `StatisticsTest` | 使用真实规则事件累计出牌、毒伤、承伤、抵挡和终局数据；一次结算；败局历史往返；拒绝败局续接和负数计数；历史总览的角色和难度筛选、两条路线归类、分支前战败和空结果 |
| `AdventureRestoreTest` | 两条路线、营地取牌与休整、撤退后地图、恢复前后牌组与生命等价、此前战斗统计保留、恢复后通关、拒绝重复结算和损坏检查点 |
| `CheckpointRestartTest` | 三个独立进程按顺序执行。进程一检查空槽，用固定种子按规则打赢普通战、领奖并覆盖原存档。进程二重新读取存档，核对生命、奖励、分支和统计，读入损坏副本后继续手中的冒险，实际结算感染战败局并拒绝重复结算。进程三重新读取历史，确认两场战斗和各自计数均保留。 |

## 课程基础功能审查

| 要求 | 交付状态和核对依据 |
| --- | --- |
| 两个专属机制角色 | 已实现。`ContentCatalog::hero` 定义守护骑士和绝命毒师，各有初始牌组。回合结算分别应用保盾与清盾规则，初始遗物也不同。 |
| 抽牌、弃牌、手牌、能量、洗牌 | 已实现。由 `solo::Combat::drawTo`、`play` 和 `nextRound` 处理。新增固定种子洗牌和牌组守恒验证。 |
| 出牌合法性 | 已实现。规则层校验玩家阶段、胜负、费用、目标、索引和限次治疗。增补非法请求测试。 |
| 直接伤害、护盾和中毒 | 已实现。原有测试覆盖直接伤害与护盾和毒伤结算，新增测试核对毒伤跨阈值及绕盾后的实际结算。 |
| 三种遗物 | 已实现。守护徽章在开战时提供护盾，淬毒吊坠在回合内首次造成指定异常时触发，守护指环在回合结束满足条件时触发。 |
| 普通敌人与首领 | 目录和规则包含普通战哥布林、感染路线敌人、精英路线的哨兵与施法敌人、Boss。正式课程评分若区分普通战和分支战，请按课程的敌人分类核对。 |
| 可见且动态的意图 | 已实现。HUD 的 `renderIntent` 读取 `enemyIntent(i, true)`。规则支持逐回合计划、伤势狂暴、毒伤预测及蓄力后的重击。已测试规则预测，界面显示为代码审查结果。 |
| 单机冒险、路线、奖励 | 已实现。普通战、精英或感染分支、首领。奖励可选或跳过，营地可补给。原有验收覆盖两条路线及营地。 |
| 胜负结算与返回菜单 | 已实现。规则进入胜利或失败，`BattleScene::openResult` 跳转至 `MainMenuScene::showResult`，结算页提供返回入口。场景行为来自代码审查。 |

## 游戏界面实测

用户在本机确认主流程全部通过。打完普通战并领取奖励后，在地图保存进度。退出并重启游戏，从主菜单读取存档，恢复地图进度。继续冒险至结算，再从主菜单进入「冒险历史」，确认能查看这次冒险及读档前后的战斗记录。

用户的确认覆盖正常界面流程。空槽、损坏和覆盖分支已有自动化文件层测试，相应的界面提示未单独确认。

新增历史总览的聚合和筛选逻辑由自动化测试覆盖，页面显示与筛选按钮暂未纳入本机界面实测。

交付包的 `04_验证日志/` 包含 `DeckBuilder-baseline-config.log`、`DeckBuilder-baseline-game.log`、`DeckBuilder-baseline-all.log`、`DeckBuilder-baseline-ctest.log`、接入构建日志 `DeckBuilder-integrated-build.log` 以及最新三组构建和 CTest 记录 `DeckBuilder-delivery-verify.log`。
