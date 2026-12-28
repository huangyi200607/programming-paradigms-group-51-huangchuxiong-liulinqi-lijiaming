# 《尖塔契约》单机核心与基础架构

[全组逐文件分工表](../../CONTRIBUTIONS.md)　搜索“黄楚雄”可查看本人职责与共同修改位置。

**黄楚雄 · 学号 2554411 · 第 51 组**  
2026 年《程序设计范式》期末项目 · C++17 · Cocos2d-x 4.0 · Win32

我负责单机冒险流程、卡牌战斗、地狱难度胜路校验、菜单与战斗表现，以及相应的规则测试。可从 [冒险状态机](Classes/AdventureRun.cpp)、[战斗结算](Classes/SoloCombat.cpp) 和 [测试入口](Tests/Adventure/AdventureRunDemo.cpp#L726) 开始检查。规则测试可以脱离图形引擎运行。

## 代码导览

| 检查内容 | 源码位置 | 可观察的行为 |
| --- | --- | --- |
| 角色与内容配置 | [ContentCatalog.h](Classes/ContentCatalog.h) · [ContentCatalog.cpp](Classes/ContentCatalog.cpp) | 守护骑士与绝命毒师使用不同的起始牌组。配置包括 4 档难度、18 种卡牌、3 件遗物及敌人意图。 |
| 单机冒险与奖励 | [AdventureRun.cpp 第 61–76 行](Classes/AdventureRun.cpp#L61-L76) | 检查领奖阶段与候选池，选牌后回到地图，拒绝重复领取。 |
| 出牌合法性 | [SoloCombat.cpp 第 264–304 行](Classes/SoloCombat.cpp#L264-L304) | 目标无效或费用不足时返回空值，手牌和能量保持不变。 |
| 盾击与回合结算 | [盾击计算](Classes/ContentCatalog.cpp#L262-L269) · [回合末处理](Classes/SoloCombat.cpp#L468-L515) | 盾击读取当前护盾。结束回合先检查指环，再结算毒伤，存活的敌人随后行动。 |
| 地狱难度校验 | [搜索与回放](Classes/SoloCombat.cpp#L568-L663) | 搜索对状态去重，按评分保留部分候选。找到获胜序列后，用同一套规则从初始状态重放。有限搜索可能漏解。 |
| 异步与场景 | [后台计算](Classes/BattleScene.cpp#L416-L425) · [主线程读取](Classes/BattleScene.cpp#L573-L578) | 共享指针管理结果的生命周期，原子标志通知主线程何时可以读取。 |
| 菜单与战斗表现 | [主菜单](Classes/MainMenuScene.cpp) · [卡面](Classes/CardView.h) · [战斗界面](Classes/BattleHud.cpp) · [动作](Classes/BattleMotion.cpp) | 选角、地图、奖励页、卡牌交互、表情与命中特效。 |
| 回归测试 | [AdventureRunDemo.cpp](Tests/Adventure/AdventureRunDemo.cpp) | 验证双角色、分支奖励、营地、治疗限制、能量、遗物、胜路回放和战败重开。 |

## 独立运行规则测试

在仓库根目录打开配有 CMake 和 Visual Studio C++ 桌面开发工具的终端，运行以下命令。无需下载 Cocos2d-x 或美术资源。

```powershell
cmake -S members/2554411-huangchuxiong/Tests/Adventure -B build-hcx -A Win32
cmake --build build-hcx --config Release
ctest --test-dir build-hcx -C Release -V
```

本次从个人目录单独构建，在 Visual Studio 2026、Win32 Release 环境下通过 1/1 项 CTest。该测试项包含多组规则检查。章节推进测试通过接口传入战斗胜负，单场规则另行测试。这里未测试局域网或完整图形流程。

## 个人版本与团队终版的对应关系

个人版本来自团队最终包 `DeckBuilder_Final_Complete.zip` 中的 `01_原始交接/DeckBuilder_Source_Handoff.zip`，与原始交接包及个人工程目录逐文件核对。原始交接 ZIP 的 SHA-256 为 `e965462c01dba7ec0914a0b5760337d78492c736aa2895fd265357abd65e4484`。

- [逐文件对照表](comparison.csv) 列出 33 份源文件、测试和工程配套文件及其两版摘要。19 份与团队终版一致，14 份在整合时有改动，这里保留改动前的个人版本。
- 存档、统计、升级、随机事件、网络通信及双人合作由组员后续接入。单机版保留大厅和队友状态接口。个人目录不收录组员新增模块。
- 图形工程沿用 Cocos2d-x 模板、Win32 入口和图标，保留原许可声明。未收录未使用的 HelloWorld 示例、引擎、生成目录、游戏素材和可执行文件。若需重建单机图形版，从原始交接工程取出 `cocos2d/` 和 `Resources/`，放在此目录的 `Classes/` 旁，再以本目录为 CMake 源目录生成 Win32 工程。两个原始启动脚本面向已构建的 Debug 目录。
- 单机程序、调试、测试和美术制作使用了 Codex 等 AI 工具辅助。[单机开发对话摘录](docs/AI-Dialogue.md)与[AI 对话对应源码索引](docs/AI-Module-Index.md)可直接核查；摘录按主题整理，不是完整聊天导出。此提交是对交接源码的集中归档，提交时间只反映归档时间。
