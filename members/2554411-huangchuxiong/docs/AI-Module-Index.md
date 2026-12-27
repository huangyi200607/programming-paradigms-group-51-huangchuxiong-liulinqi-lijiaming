# 黄楚雄（2554411）AI 辅助代码与模块对照

本页用于核查本人负责的单机部分。开发过程使用 Codex 辅助编写、修改和排错；最终提交版本经过试玩、规则调整与编译测试。旁边的 [开发对话摘录](AI-Dialogue.md)保留相关问答的选中轮次，按主题整理，并非完整聊天导出；不要把它说成逐轮原始记录。对话中的早期角色名、卡牌数值与方案可能与最终版本不同，以源码和整合工程文档为准。

| 对话主题 | 本人代码入口 | 核查重点 |
| --- | --- | --- |
| Win32 工程接入 | [CMakeLists.txt](../CMakeLists.txt)、[AppDelegate.cpp](../Classes/AppDelegate.cpp) | Cocos2d-x 4.0、C++17、Win32 工程配置和主菜单入口。 |
| 单机冒险与内容目录 | [ContentCatalog.cpp](../Classes/ContentCatalog.cpp)、[AdventureRun.cpp](../Classes/AdventureRun.cpp) | 两位角色、路线分支、奖励选牌、首领与胜负流转。 |
| 卡牌规则、难度与地狱校验 | [SoloCombat.cpp](../Classes/SoloCombat.cpp)、[ContentCatalog.h](../Classes/ContentCatalog.h) | 合法出牌、能量、伤害与状态结算、敌人意图、`verifyHell()` 搜索及回放。 |
| 菜单、卡面与战斗表现 | [MainMenuScene.cpp](../Classes/MainMenuScene.cpp)、[CardView.h](../Classes/CardView.h)、[BattleScene.cpp](../Classes/BattleScene.cpp)、[BattleHud.cpp](../Classes/BattleHud.cpp)、[BattleMotion.cpp](../Classes/BattleMotion.cpp) | 选角和难度入口、卡牌信息、战斗 HUD、动作与反馈。美术资源不在个人源码目录内，见整合交付包。 |
| 单机回归测试 | [AdventureRunDemo.cpp](../Tests/Adventure/AdventureRunDemo.cpp)、[测试工程](../Tests/Adventure/CMakeLists.txt) | 双角色、奖励入组、分支、遗物、非法操作和搜索回放。规则测试可脱离图形引擎独立运行。 |

**本次复核：**使用 Visual Studio 2026、Win32 Release，从个人目录重新配置并构建 `AdventureRunDemo`，运行 CTest，结果为 1/1 通过。此结果只覆盖个人规则测试，不等同于整合工程的图形验收或双机联机测试。复现命令见[个人 README](../README.md)。

**贡献边界：**个人目录保留单机交接版本；存档、随机事件、营地强化、统计和联机由其他组员在此基础上接入。共同修改的场景和构建文件以整合工程及 Git 提交差异核查，不按整份文件独占署名。第三方引擎和素材来源见整合交付包的 `Docs/Sources.md`。

