# 第 51 组《尖塔契约》代码分工表

按交付包 DeckBuilder 目录列出 86 个文件，含 13 个多人修改的文件。按 Ctrl+F 搜索文件名或姓名即可定位。行号以本次 ZIP 的整合源码为准。

| 成员 | 负责内容 | 个人提交 |
| --- | --- | --- |
| 黄楚雄 2554411 | 单机冒险、卡牌结算、地狱难度搜索、菜单与战斗表现、美术接入和单机测试 | [3dfc562](https://github.com/huangyi200607/programming-paradigms-group-51-huangchuxiong-liulinqi-lijiaming/commit/3dfc5622008ec49edcdcbfb71807fe0fe01ec2d0) |
| 李佳明 2553829 | 存读档、统计与历史、随机事件、营地强化及对应界面与测试 | [6f675f4](https://github.com/huangyi200607/programming-paradigms-group-51-huangchuxiong-liulinqi-lijiaming/commit/6f675f4091a0e444dbc8eeb680291d2701065c1c) |
| 刘林栖 2554408 | TCP 通信、房间准备、双人战斗、地图与奖励同步、联机测试 | [af38c64](https://github.com/huangyi200607/programming-paradigms-group-51-huangchuxiong-liulinqi-lijiaming/commit/af38c649184d741f5165a4c44452387303766ed9)、[联机测试](https://github.com/huangyi200607/programming-paradigms-group-51-huangchuxiong-liulinqi-lijiaming/commit/78c074cf1eb3994994d13302358bc5581ce6ab76) |

共同文件按实际改动分别列出。黄楚雄提供单机交接版，李佳明的[接入补丁](https://github.com/huangyi200607/programming-paradigms-group-51-huangchuxiong-liulinqi-lijiaming/blob/main/members/2553829-lijiaming/integration.patch)可逐段核查，刘林栖的个人目录保留合作模式接入版本。个人目录和最终包的行号可能不同。

表中姓名表示负责的功能范围。AI 辅助开发情况见交付包 Docs/Sources.md。Source/cocos2d 下的引擎及依赖按原许可归属。黄楚雄负责 Source/Resources 中游戏美术的生成、整理与接入，模板素材另见来源说明。Play 是运行副本。

各成员姓名链接到个人版本或补丁。完整工程及 Verify 验收文件见[整合包](releases/DeckBuilder_Final_Submission.zip)。

## 共同修改的文件

| 整合工程相对路径 | 负责人 | 具体工作与定位 |
| --- | --- | --- |
| `Source/CMakeLists.txt` | [黄楚雄 2554411](members/2554411-huangchuxiong/CMakeLists.txt) | 基于引擎模板配置 Win32 主工程、单机文件和资源 |
| `Source/CMakeLists.txt` | [李佳明 2553829](members/2553829-lijiaming/integration.patch#L874) | 登记事件、升级、存档、统计及面板源文件（67–74、77–84 行） |
| `Source/CMakeLists.txt` | [刘林栖 2554408](members/2554408-liulinqi/CMakeLists.txt) | 登记 Network 与 Coop 源文件并链接 ws2_32（85–88、190 行） |
| `Source/Classes/AdventureRun.cpp` | [黄楚雄 2554411](members/2554411-huangchuxiong/Classes/AdventureRun.cpp) | canStart、resolveBattle、claimReward 控制路线、战果和选牌（14、47、64 行） |
| `Source/Classes/AdventureRun.cpp` | [李佳明 2553829](members/2553829-lijiaming/integration.patch#L1) | 第 11 行初始化事件，battleDeck 第 117 行起合并事件生成的牌组 |
| `Source/Classes/AdventureRun.cpp` | [刘林栖 2554408](members/2554408-liulinqi/Classes/AdventureRun.cpp) | exportState、importState 导出和导入进度，区分共享字段和个人状态（132、201 行） |
| `Source/Classes/AdventureRun.h` | [黄楚雄 2554411](members/2554411-huangchuxiong/Classes/AdventureRun.h) | 定义 Phase、战斗阶段及奖励接口（21、47–57 行） |
| `Source/Classes/AdventureRun.h` | [李佳明 2553829](members/2553829-lijiaming/integration.patch#L36) | restoreMap、upgradeAtCamp 和事件选择接口（26、58–72 行） |
| `Source/Classes/AdventureRun.h` | [刘林栖 2554408](members/2554408-liulinqi/Classes/AdventureRun.h) | 声明 exportState 和 importState，支持 sharedOnly 参数（29–31 行） |
| `Source/Classes/BattleHud.cpp` | [黄楚雄 2554411](members/2554411-huangchuxiong/Classes/BattleHud.cpp) | buildHud、renderIntent、renderHand 绘制战斗界面、敌方意图与手牌（110、518、724 行） |
| `Source/Classes/BattleHud.cpp` | [李佳明 2553829](members/2553829-lijiaming/integration.patch#L105) | 手牌与牌组显示强化标记，预览强化盾击（751、892 行等） |
| `Source/Classes/BattleHud.cpp` | [刘林栖 2554408](members/2554408-liulinqi/Classes/BattleHud.cpp) | 第 650–653 行按合作模式选择中毒预测，供敌人意图显示使用 |
| `Source/Classes/BattleScene.cpp` | [黄楚雄 2554411](members/2554411-huangchuxiong/Classes/BattleScene.cpp) | 主导单机战斗。playCard、resolveCard、endTurn 处理出牌、动画与回合结算（756、828、972 行） |
| `Source/Classes/BattleScene.cpp` | [李佳明 2553829](members/2553829-lijiaming/integration.patch#L169) | 记录出牌、毒伤、敌方行动及战斗结果（850、1018、1073、1680 行），飞牌携带强化标记 |
| `Source/Classes/BattleScene.cpp` | [刘林栖 2554408](members/2554408-liulinqi/Classes/BattleScene.cpp) | createCoopScene 创建合作场景，处理回合交接、状态广播和消息（1175、1230、1352、1413 行） |
| `Source/Classes/BattleScene.h` | [黄楚雄 2554411](members/2554411-huangchuxiong/Classes/BattleScene.h) | 声明手牌、角色显示、输入与动画状态（84、120–143 行） |
| `Source/Classes/BattleScene.h` | [李佳明 2553829](members/2553829-lijiaming/integration.patch#L249) | 第 168 行保存可选的战斗统计对象 statistics_ |
| `Source/Classes/BattleScene.h` | [刘林栖 2554408](members/2554408-liulinqi/Classes/BattleScene.h) | 合作场景入口、网络回调和房主状态（33、226–245 行） |
| `Source/Classes/CardView.h` | [黄楚雄 2554411](members/2554411-huangchuxiong/Classes/CardView.h) | cardFace 负责卡框、标题、品质、费用与描述布局（76 行起） |
| `Source/Classes/CardView.h` | [李佳明 2553829](members/2553829-lijiaming/integration.patch#L267) | 引入 upgraded 参数，切换强化牌名称、效果和费用（80、116、141、160 行） |
| `Source/Classes/MainMenuLanding.cpp` | [黄楚雄 2554411](members/2554411-huangchuxiong/Classes/MainMenuLanding.cpp) | 主菜单、火焰和星盘动效、选角、规则与难度向导（55、115、196、261、383、470 行） |
| `Source/Classes/MainMenuLanding.cpp` | [李佳明 2553829](members/2553829-lijiaming/integration.patch#L306) | 在主菜单增加读取存档、冒险历史入口并重置筛选（243–251 行） |
| `Source/Classes/MainMenuScene.cpp` | [黄楚雄 2554411](members/2554411-huangchuxiong/Classes/MainMenuScene.cpp) | 页面导航、单机地图与奖励选择的原始流程（314、463、1173 行） |
| `Source/Classes/MainMenuScene.cpp` | [李佳明 2553829](members/2553829-lijiaming/integration.patch#L328) | progressPage、upgradePage 处理存档、历史与营地强化，地图接入事件（237、284 行等） |
| `Source/Classes/MainMenuScene.cpp` | [刘林栖 2554408](members/2554408-liulinqi/Classes/MainMenuScene.cpp) | lobby、pollLobby、broadcastRunSync、processCampChoices 管理房间、地图与补给同步（702、862、990、1138 行） |
| `Source/Classes/MainMenuScene.h` | [黄楚雄 2554411](members/2554411-huangchuxiong/Classes/MainMenuScene.h) | 定义页面枚举、导航、地图与奖励界面接口 |
| `Source/Classes/MainMenuScene.h` | [李佳明 2553829](members/2553829-lijiaming/integration.patch#L606) | 声明进度页和升级页，保存历史筛选与强化选中项（67–68、88–91 行） |
| `Source/Classes/MainMenuScene.h` | [刘林栖 2554408](members/2554408-liulinqi/Classes/MainMenuScene.h) | 声明房间轮询、IP 输入与合作冒险接口（93–118 行） |
| `Source/Classes/SoloCombat.cpp` | [黄楚雄 2554411](members/2554411-huangchuxiong/Classes/SoloCombat.cpp) | playable、play、startEnemyPhase 和 verifyHell 负责合法性、战斗结算和胜路搜索（275、306、481、596 行） |
| `Source/Classes/SoloCombat.cpp` | [李佳明 2553829](members/2553829-lijiaming/integration.patch#L646) | upgradeValues、tryUpgrade 应用强化，抽牌与搜索签名保留副本差异（95、184、242、311、558 行） |
| `Source/Classes/SoloCombat.h` | [黄楚雄 2554411](members/2554411-huangchuxiong/Classes/SoloCombat.h) | 定义单场输入、手牌、结算结果和搜索接口 |
| `Source/Classes/SoloCombat.h` | [李佳明 2553829](members/2553829-lijiaming/integration.patch#L823) | 加入 upgraded、instance() 及 upgradedDeckIndex，区分同名卡副本（20–21、37 行） |
| `Source/Tests/Adventure/CMakeLists.txt` | [黄楚雄 2554411](members/2554411-huangchuxiong/Tests/Adventure/CMakeLists.txt) | 建立单机规则测试 AdventureRunDemo 并注册 CTest |
| `Source/Tests/Adventure/CMakeLists.txt` | [李佳明 2553829](members/2553829-lijiaming/integration.patch#L922) | 为原测试补入强化与事件实现，保证整合版可链接（13–16 行） |

## 黄楚雄 2554411 负责的单机文件

| 整合工程相对路径 | 负责人 | 具体工作与定位 |
| --- | --- | --- |
| `Source/Classes/AdventureArt.h` | [黄楚雄 2554411](members/2554411-huangchuxiong/Classes/AdventureArt.h) | 管理角色、表情、卡面、图标与背景的资源路径 |
| `Source/Classes/AppDelegate.cpp` | [黄楚雄 2554411](members/2554411-huangchuxiong/Classes/AppDelegate.cpp) | 引擎初始化、窗口配置与主菜单启动的实现 |
| `Source/Classes/AppDelegate.h` | [黄楚雄 2554411](members/2554411-huangchuxiong/Classes/AppDelegate.h) | 引擎初始化、窗口配置与主菜单启动的接口与数据定义 |
| `Source/Classes/BattleMotion.cpp` | [黄楚雄 2554411](members/2554411-huangchuxiong/Classes/BattleMotion.cpp) | 角色动作、表情、命中及场景特效的实现 |
| `Source/Classes/BattleMotion.h` | [黄楚雄 2554411](members/2554411-huangchuxiong/Classes/BattleMotion.h) | 角色动作、表情、命中及场景特效的接口与数据定义 |
| `Source/Classes/BoardUi.h` | [黄楚雄 2554411](members/2554411-huangchuxiong/Classes/BoardUi.h) | 共用布局、文字、图形及面板绘制工具 |
| `Source/Classes/ContentCatalog.cpp` | [黄楚雄 2554411](members/2554411-huangchuxiong/Classes/ContentCatalog.cpp) | 职业、牌组、难度、遗物、敌人意图与数值规则的实现 |
| `Source/Classes/ContentCatalog.h` | [黄楚雄 2554411](members/2554411-huangchuxiong/Classes/ContentCatalog.h) | 职业、牌组、难度、遗物、敌人意图与数值规则的接口与数据定义 |
| `Source/Classes/MenuControls.cpp` | [黄楚雄 2554411](members/2554411-huangchuxiong/Classes/MenuControls.cpp) | 菜单控件的绘制、焦点和交互的实现 |
| `Source/Classes/MenuControls.h` | [黄楚雄 2554411](members/2554411-huangchuxiong/Classes/MenuControls.h) | 菜单控件的绘制、焦点和交互的接口与数据定义 |
| `Source/Classes/RunState.h` | [黄楚雄 2554411](members/2554411-huangchuxiong/Classes/RunState.h) | 通过类型别名让场景沿用 AdventureRun 的状态对象 |
| `Source/Tests/Adventure/AdventureRunDemo.cpp` | [黄楚雄 2554411](members/2554411-huangchuxiong/Tests/Adventure/AdventureRunDemo.cpp) | 验证双职业冒险、奖励入组、战斗边界、遗物联动和胜路重放 |

## 李佳明 2553829 负责的扩展与验收文件

| 整合工程相对路径 | 负责人 | 具体工作与定位 |
| --- | --- | --- |
| `Source/Classes/Expansion/Events/AdventureEvent.h` | [李佳明 2553829](members/2553829-lijiaming/Classes/Expansion/Events/AdventureEvent.h) | 定义事件、选项、前置条件及结果类型 |
| `Source/Classes/Expansion/Events/AdventureEventAccess.cpp` | [李佳明 2553829](members/2553829-lijiaming/Classes/Expansion/Events/AdventureEventAccess.cpp) | 实现 AdventureRun 访问事件、提交选项与领取遗物的接口 |
| `Source/Classes/Expansion/Events/EventCatalog.cpp` | [李佳明 2553829](members/2553829-lijiaming/Classes/Expansion/Events/EventCatalog.cpp) | 配置随机事件、选项和对应效果 |
| `Source/Classes/Expansion/Events/EventManager.cpp` | [李佳明 2553829](members/2553829-lijiaming/Classes/Expansion/Events/EventManager.cpp) | 事件抽取、选项校验与效果结算的实现 |
| `Source/Classes/Expansion/Events/EventManager.h` | [李佳明 2553829](members/2553829-lijiaming/Classes/Expansion/Events/EventManager.h) | 事件抽取、选项校验与效果结算的接口与数据定义 |
| `Source/Classes/Expansion/Events/EventScene.cpp` | [李佳明 2553829](members/2553829-lijiaming/Classes/Expansion/Events/EventScene.cpp) | 事件选项展示与交互的实现 |
| `Source/Classes/Expansion/Events/EventScene.h` | [李佳明 2553829](members/2553829-lijiaming/Classes/Expansion/Events/EventScene.h) | 事件选项展示与交互的接口与数据定义 |
| `Source/Classes/Expansion/Events/RunEvents.h` | [李佳明 2553829](members/2553829-lijiaming/Classes/Expansion/Events/RunEvents.h) | 保存单局事件节点状态，声明事件与牌组交互接口 |
| `Source/Classes/Expansion/Persistence/EventStateCodec.cpp` | [李佳明 2553829](members/2553829-lijiaming/Classes/Expansion/Persistence/EventStateCodec.cpp) | 事件状态的编码与恢复的实现 |
| `Source/Classes/Expansion/Persistence/EventStateCodec.h` | [李佳明 2553829](members/2553829-lijiaming/Classes/Expansion/Persistence/EventStateCodec.h) | 事件状态的编码与恢复的接口与数据定义 |
| `Source/Classes/Expansion/Upgrade/AdventureUpgrade.cpp` | [李佳明 2553829](members/2553829-lijiaming/Classes/Expansion/Upgrade/AdventureUpgrade.cpp) | 校验营地强化条件并记录选中的卡牌位置 |
| `Source/Classes/Expansion/Upgrade/CardUpgrade.cpp` | [李佳明 2553829](members/2553829-lijiaming/Classes/Expansion/Upgrade/CardUpgrade.cpp) | 卡牌副本标识、强化数值与名称的实现 |
| `Source/Classes/Expansion/Upgrade/CardUpgrade.h` | [李佳明 2553829](members/2553829-lijiaming/Classes/Expansion/Upgrade/CardUpgrade.h) | 卡牌副本标识、强化数值与名称的接口与数据定义 |
| `Source/Classes/Expansion/Upgrade/UpgradePanel.cpp` | [李佳明 2553829](members/2553829-lijiaming/Classes/Expansion/Upgrade/UpgradePanel.cpp) | 营地单卡选择与强化预览的实现 |
| `Source/Classes/Expansion/Upgrade/UpgradePanel.h` | [李佳明 2553829](members/2553829-lijiaming/Classes/Expansion/Upgrade/UpgradePanel.h) | 营地单卡选择与强化预览的接口与数据定义 |
| `Source/Classes/Persistence/AdventureRestore.cpp` | [李佳明 2553829](members/2553829-lijiaming/Classes/Persistence/AdventureRestore.cpp) | 按地图快照重建冒险对象并校验进度 |
| `Source/Classes/Persistence/AdventureSave.cpp` | [李佳明 2553829](members/2553829-lijiaming/Classes/Persistence/AdventureSave.cpp) | 地图快照的保存与读取的实现 |
| `Source/Classes/Persistence/AdventureSave.h` | [李佳明 2553829](members/2553829-lijiaming/Classes/Persistence/AdventureSave.h) | 地图快照的保存与读取的接口与数据定义 |
| `Source/Classes/Persistence/RecordFile.cpp` | [李佳明 2553829](members/2553829-lijiaming/Classes/Persistence/RecordFile.cpp) | 本地记录文件读写与错误处理的实现 |
| `Source/Classes/Persistence/RecordFile.h` | [李佳明 2553829](members/2553829-lijiaming/Classes/Persistence/RecordFile.h) | 本地记录文件读写与错误处理的接口与数据定义 |
| `Source/Classes/PersonalUi/PersonalProgress.cpp` | [李佳明 2553829](members/2553829-lijiaming/Classes/PersonalUi/PersonalProgress.cpp) | 游戏中的进度读写和统计会话管理的实现 |
| `Source/Classes/PersonalUi/PersonalProgress.h` | [李佳明 2553829](members/2553829-lijiaming/Classes/PersonalUi/PersonalProgress.h) | 游戏中的进度读写和统计会话管理的接口与数据定义 |
| `Source/Classes/PersonalUi/ProgressPanels.cpp` | [李佳明 2553829](members/2553829-lijiaming/Classes/PersonalUi/ProgressPanels.cpp) | 进度与历史面板的绘制和交互的实现 |
| `Source/Classes/PersonalUi/ProgressPanels.h` | [李佳明 2553829](members/2553829-lijiaming/Classes/PersonalUi/ProgressPanels.h) | 进度与历史面板的绘制和交互的接口与数据定义 |
| `Source/Classes/Statistics/AdventureHistory.cpp` | [李佳明 2553829](members/2553829-lijiaming/Classes/Statistics/AdventureHistory.cpp) | 战斗统计、冒险历史记录与读取的实现 |
| `Source/Classes/Statistics/AdventureHistory.h` | [李佳明 2553829](members/2553829-lijiaming/Classes/Statistics/AdventureHistory.h) | 战斗统计、冒险历史记录与读取的接口与数据定义 |
| `Source/Classes/Statistics/AdventureSession.cpp` | [李佳明 2553829](members/2553829-lijiaming/Classes/Statistics/AdventureSession.cpp) | 单次冒险的统计汇总与检查点恢复的实现 |
| `Source/Classes/Statistics/AdventureSession.h` | [李佳明 2553829](members/2553829-lijiaming/Classes/Statistics/AdventureSession.h) | 单次冒险的统计汇总与检查点恢复的接口与数据定义 |
| `Source/Classes/Statistics/HistoryOverview.cpp` | [李佳明 2553829](members/2553829-lijiaming/Classes/Statistics/HistoryOverview.cpp) | 历史筛选和统计汇总的实现 |
| `Source/Classes/Statistics/HistoryOverview.h` | [李佳明 2553829](members/2553829-lijiaming/Classes/Statistics/HistoryOverview.h) | 历史筛选和统计汇总的接口与数据定义 |
| `Source/Tests/Acceptance/AdventureAcceptance.cpp` | [李佳明 2553829](members/2553829-lijiaming/Tests/Acceptance/AdventureAcceptance.cpp) | 检查非法出牌、牌堆重洗、毒伤与意图预测 |
| `Source/Tests/Acceptance/CMakeLists.txt` | [李佳明 2553829](members/2553829-lijiaming/Tests/Acceptance/CMakeLists.txt) | 组织规则、持久化和统计测试目标 |
| `Source/Tests/Expansion/CMakeLists.txt` | [李佳明 2553829](members/2553829-lijiaming/Tests/Expansion/CMakeLists.txt) | 组织强化、事件及集成测试目标 |
| `Source/Tests/Expansion/CardUpgradeIntegrationTest.cpp` | [李佳明 2553829](members/2553829-lijiaming/Tests/Expansion/CardUpgradeIntegrationTest.cpp) | 验证强化副本从营地进入战斗的行为 |
| `Source/Tests/Expansion/CardUpgradeTest.cpp` | [李佳明 2553829](members/2553829-lijiaming/Tests/Expansion/CardUpgradeTest.cpp) | 验证强化数值与限制 |
| `Source/Tests/Expansion/EventAdventureIntegrationTest.cpp` | [李佳明 2553829](members/2553829-lijiaming/Tests/Expansion/EventAdventureIntegrationTest.cpp) | 检查事件领奖、读档防重复和遗物带入战斗 |
| `Source/Tests/Expansion/EventSystemTest.cpp` | [李佳明 2553829](members/2553829-lijiaming/Tests/Expansion/EventSystemTest.cpp) | 检查事件选项、条件和效果 |
| `Source/Tests/Persistence/AdventureRestoreTest.cpp` | [李佳明 2553829](members/2553829-lijiaming/Tests/Persistence/AdventureRestoreTest.cpp) | 检查地图进度恢复与异常快照 |
| `Source/Tests/Persistence/CheckpointRestartTest.cpp` | [李佳明 2553829](members/2553829-lijiaming/Tests/Persistence/CheckpointRestartTest.cpp) | 分进程保存和恢复检查点 |
| `Source/Tests/Persistence/PersistenceTest.cpp` | [李佳明 2553829](members/2553829-lijiaming/Tests/Persistence/PersistenceTest.cpp) | 检查数据保存、读取和错误处理 |
| `Source/Tests/Persistence/RunCheckpointRestart.cmake` | [李佳明 2553829](members/2553829-lijiaming/Tests/Persistence/RunCheckpointRestart.cmake) | 先后启动写入与读取进程做重启测试 |
| `Source/Tests/Statistics/StatisticsTest.cpp` | [李佳明 2553829](members/2553829-lijiaming/Tests/Statistics/StatisticsTest.cpp) | 核验战斗统计与冒险历史 |

## 刘林栖 2554408 负责的联机文件

| 整合工程相对路径 | 负责人 | 具体工作与定位 |
| --- | --- | --- |
| `Source/Classes/Coop/CoopCombat.cpp` | [刘林栖 2554408](members/2554408-liulinqi/Classes/Coop/CoopCombat.cpp) | 房主校验、双方独立手牌和能量、共享敌人与状态同步的实现 |
| `Source/Classes/Coop/CoopCombat.h` | [刘林栖 2554408](members/2554408-liulinqi/Classes/Coop/CoopCombat.h) | 房主校验、双方独立手牌和能量、共享敌人与状态同步的接口与数据定义 |
| `Source/Classes/Coop/CoopSession.cpp` | [刘林栖 2554408](members/2554408-liulinqi/Classes/Coop/CoopSession.cpp) | 房间准备和冒险节点的双方协商的实现 |
| `Source/Classes/Coop/CoopSession.h` | [刘林栖 2554408](members/2554408-liulinqi/Classes/Coop/CoopSession.h) | 房间准备和冒险节点的双方协商的接口与数据定义 |
| `Source/Classes/Network/NetProtocol.cpp` | [刘林栖 2554408](members/2554408-liulinqi/Classes/Network/NetProtocol.cpp) | 消息格式、字段转义与消息解析的实现 |
| `Source/Classes/Network/NetProtocol.h` | [刘林栖 2554408](members/2554408-liulinqi/Classes/Network/NetProtocol.h) | 消息格式、字段转义与消息解析的接口与数据定义 |
| `Source/Classes/Network/NetSession.cpp` | [刘林栖 2554408](members/2554408-liulinqi/Classes/Network/NetSession.cpp) | Winsock2 建房、连接、TCP 收发及事件队列的实现 |
| `Source/Classes/Network/NetSession.h` | [刘林栖 2554408](members/2554408-liulinqi/Classes/Network/NetSession.h) | Winsock2 建房、连接、TCP 收发及事件队列的接口与数据定义 |
| `Source/Tests/Coop/CMakeLists.txt` | [刘林栖 2554408](members/2554408-liulinqi/Test/Coop/CMakeLists.txt) | 注册双人战斗和协议两个独立测试目标 |
| `Source/Tests/Coop/CoopCombatTest.cpp` | [刘林栖 2554408](members/2554408-liulinqi/Test/Coop/CoopCombatTest.cpp) | 验证初始状态、双方回合顺序及同步一致性 |
| `Source/Tests/Coop/NetProtocolTest.cpp` | [刘林栖 2554408](members/2554408-liulinqi/Test/Coop/NetProtocolTest.cpp) | 验证消息编解码、含空格字段和空消息拒绝 |

## 小组验收与平台模板

| 整合工程相对路径 | 负责人 | 具体工作与定位 |
| --- | --- | --- |
| `Source/proj.win32/build-cfg.json` | [Cocos2d-x 模板](members/2554411-huangchuxiong/proj.win32/build-cfg.json) | 平台配置。黄楚雄在单机工程中接入并沿用 |
| `Source/proj.win32/game.rc` | [Cocos2d-x 模板](members/2554411-huangchuxiong/proj.win32/game.rc) | 程序资源定义。黄楚雄在单机工程中接入并沿用 |
| `Source/proj.win32/main.cpp` | [Cocos2d-x 模板](members/2554411-huangchuxiong/proj.win32/main.cpp) | Windows 入口与应用启动。黄楚雄在单机工程中接入并沿用 |
| `Source/proj.win32/main.h` | [Cocos2d-x 模板](members/2554411-huangchuxiong/proj.win32/main.h) | 平台入口头文件。黄楚雄在单机工程中接入并沿用 |
| `Source/proj.win32/res/game.ico` | [Cocos2d-x 模板](members/2554411-huangchuxiong/proj.win32/res/game.ico) | 模板图标。黄楚雄在单机工程中接入并沿用 |
| `Source/proj.win32/resource.h` | [Cocos2d-x 模板](members/2554411-huangchuxiong/proj.win32/resource.h) | 资源编号。黄楚雄在单机工程中接入并沿用 |
| `Verify/CMakeLists.txt` | 小组集成 | 黄楚雄负责交付整合，Codex 辅助汇总三人的测试目标并注册合作回合检查 |
| `Verify/CoopRoundTrip.cpp` | 小组集成 | 黄楚雄负责交付整合，Codex 辅助增加合作状态往返检查。被测的联机规则由刘林栖负责 |
