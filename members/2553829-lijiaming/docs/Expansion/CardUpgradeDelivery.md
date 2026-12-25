# 卡牌升级交付记录

## 玩法与实现

完成普通战和分支战后，简单、正常、困难难度的首领前营地提供「强化卡牌」。强化与休整、补牌共享一次机会。面板列出当前牌组的每个位置，可选择个别副本，并用中品的卡面和能量费用对比强化前后。确认后返回地图，升级牌带加号。地狱难度沿用原营地选项。

冒险保存被强化的牌组位置。战斗构造时该位置生成升级实例，抽牌堆、手牌和弃牌堆传递实例标记。品质仍在抽牌时判定。伤害、盾、毒、治疗和抽牌张数由集中参数补充；催化药剂与毒爆先结算原品质费用再减 0.5，盾击在当前品质倍率上加 20 个百分点，并继续使用原先的伤害上限。正式单机战斗的统计仍来自实际规则结果。

地图存档与带统计的冒险检查点写入 v2，升级牌位置与原进度在同一条校验记录里。v1 存档读取后默认为无强化，历史记录的文件版本延续 v1。游戏回到地图后可手动保存，例如强化完成但尚未进入首领战时。

## 源码与贡献范围

新增源码集中在 `Classes/Expansion/Upgrade`，包括 `CardUpgrade.h/.cpp`、`AdventureUpgrade.cpp` 和 `UpgradePanel.h/.cpp`。新增验收在 `Tests/Expansion`，包括独立 CMake、`CardUpgradeTest.cpp` 和 `CardUpgradeIntegrationTest.cpp`。新增文档位于 `docs/Expansion`。没有新增素材或引擎文件。

| 原交付文件 | 升级接入用途 |
| --- | --- |
| `CMakeLists.txt` | 添加升级模型、冒险规则接入与面板源码。 |
| `Classes/AdventureRun.h` | 声明强化资格、强化操作和已选牌位置。实现位于新增文件。 |
| `Classes/SoloCombat.h/.cpp` | 输入增加可选强化位置，抽牌、手牌和弃牌保留状态；数值从同一份升级参数取得；求解状态区分升级牌。 |
| `Classes/CardView.h` | 接收可选强化状态，渲染加号、强化数值及费用。 |
| `Classes/BattleScene.cpp` | 传递冒险升级位置和飞牌的显示状态。 |
| `Classes/BattleHud.cpp` | 手牌、选牌提示和本局牌组展示强化，牌组按状态区分同名副本。 |
| `Classes/MainMenuScene.h/.cpp` | 地图营地入口、强化页面、选择和确认，与原键鼠导航共用。 |
| `Tests/Adventure/CMakeLists.txt` | 给原验收链接规则依赖的升级定义文件。原有验收源码未编辑。 |

此前个人模块文件也有最小调整。持久化的 `AdventureSave.h/.cpp`、`AdventureRestore.cpp`、`RecordFile.h/.cpp` 和统计会话的 `AdventureSession.cpp` 负责 v1/v2 兼容。个人验收的 `Tests/Acceptance/CMakeLists.txt` 添加链接依赖，`Tests/Persistence/PersistenceTest.cpp` 把未来版本测试数据改为 v3。当前工程的累计改动范围还包含此前存档与历史界面的接入文件，详见主贡献记录。

Codex 生成了新增源码、自动化测试、报告及表列接入改动，并执行了构建和测试。原有战斗规则、卡牌数据、素材及其他组员工作仍归原作者。最终逐文件对照 ZIP 中的 4,155 个文件，累计差异为 12 个。差异是本表列出的十个文件，加上此前用于存档、历史接入的 `Classes/BattleScene.h`、`Classes/MainMenuLanding.cpp`。本地目录无 Git 仓库，团队仓库与个人分支有待接入真实历史。

## 验证结果

| 目标 | Win32 Release |
| --- | --- |
| 游戏目标和全量构建 | 通过。原有 `LNK4098` 提示仍出现。 |
| 原有冒险验收 | 1/1 通过。 |
| 已有个人验收 | 5/5 通过。 |
| Expansion 验收 | 2/2 通过。 |

集成验收确认原伤害和固定种子品质、实际升级伤害、护盾、中毒、半点扣费、盾击倍率和额外抽牌；确认同名卡状态隔离、重复强化被拒、营地选项互斥、抽弃重洗后保留标记、首领重试保留状态、v1 读档、新档恢复和非法档拒绝。图形界面的按钮、卡面及鼠标键盘交互尚未单独实机点验。

```powershell
cmake --build win32-build --config Release
ctest --test-dir win32-build -C Release --output-on-failure
cmake --build win32-independent --config Release
ctest --test-dir win32-independent -C Release --output-on-failure
cmake -S Tests/Expansion -B win32-expansion -G "Visual Studio 17 2022" -A Win32
cmake --build win32-expansion --config Release
ctest --test-dir win32-expansion -C Release --output-on-failure
```
