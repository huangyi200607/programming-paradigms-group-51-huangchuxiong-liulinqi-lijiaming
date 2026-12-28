# 《尖塔契约》双人局域网联机模块

[全组逐文件分工表](../../CONTRIBUTIONS.md)　搜索“刘林栖”可查看本人职责与共同修改位置。

刘林栖· 学号 2554408· 第 51 组
2026 年《程序设计范式》期末项目 · C++17 · Cocos2d-x 4.0 · Win32

我负责双人局域网联机模块，包括网络层、会话层、合作战斗、冒险层同步，以及对应的战斗表现接入与协作机制。可以从 [大厅准备流程](./Classes/Coop/CoopSession.cpp)、[Host 权威战斗同步](./Classes/Coop/CoopCombat.cpp) 和 [冒险层同步的共享/独立分离](./Classes/AdventureRun.cpp) 开始检查。

## 代码导览

| 检查内容 | 源码位置 | 可观察的行为 |
| --- | --- | --- |
| 网络协议 | [NetProtocol.h](./Classes/Network/NetProtocol.h) · [NetProtocol.cpp](./Classes/Network/NetProtocol.cpp) | 自定义文本协议 `TYPE\|K=V\|...`，序列化 / 解析，换行分帧，无第三方 JSON 依赖 |
| 网络会话 | [NetSession.h](./Classes/Network/NetSession.h) · [NetSession.cpp](./Classes/Network/NetSession.cpp) | Winsock2 TCP 单例，Host 监听 / Guest 连接，后台接收线程，线程安全事件队列，本机局域网 IP 探测 |
| 联机会话 | [CoopSession.h](./Classes/Coop/CoopSession.h) · [CoopSession.cpp](./Classes/Coop/CoopSession.cpp) | 房间状态机，创建 / 加入 / 准备 / 难度选择，提议同意，营地与奖励选择，消息分流 |
| 合作战斗 | [CoopCombat.h](./Classes/Coop/CoopCombat.h) · [CoopCombat.cpp](./Classes/Coop/CoopCombat.cpp) | Host 权威双人战斗，双方独立手牌 / 能量 / 护盾 / 牌组 / 遗物，共享敌人，状态序列化与本地视角视图 |
| 战斗场景接入 | [BattleScene.h](./Classes/BattleScene.h) · [BattleScene.cpp](./Classes/BattleScene.cpp) | `coopMode_` 分支，`STATE_SYNC` 前后状态 diff 补播动画，`BATTLE_READY` 携带牌组和血量 |
| 主菜单接入 | [MainMenuScene.h](./Classes/MainMenuScene.h) · [MainMenuScene.cpp](./Classes/MainMenuScene.cpp) | 大厅页，地图 / 奖励 / 营地联机分支，`RUN_SYNC` 与 `RUN_ACTION`，双方同意与等待机制 |
| 战斗表现复用 | [BattleHud.cpp](./Classes/BattleHud.cpp) | 通过 `displayHero()` 让 Guest 渲染自己的英雄；`BattleHud` / `CardView` / `BattleMotion` 渲染代码零改动 |
| 冒险层同步 | [AdventureRun.h](./Classes/AdventureRun.h) · [AdventureRun.cpp](./Classes/AdventureRun.cpp) | 新增 `exportState / importState(sharedOnly)`，共享进度与独立状态分离 |
| 构建配置 | [CMakeLists.txt](./CMakeLists.txt) | 新增 4 个源码模块 + 链接 `ws2_32` |

**设计说明**。网络层和会话层采用单例封装（`NetSession`、`CoopSession`），把 Winsock2 和消息分发藏在内部；规则层 `CoopCombat` 是纯 C++ 值对象，不依赖 Cocos；状态迁移用枚举状态机（`CoopSession::State`、`CoopCombat::TurnOwner`）代替深层继承；`makeViewForPlayer` 返回已有的 `solo::Combat` 类型，让表现层零改动复用。`NetMessage` 作为值对象承载 `type + fields`，是网络线程与主线程之间唯一的数据交换形式。

## 独立运行联机测试

在仓库根目录使用 PowerShell，准备 CMake 3.15 以上、Visual Studio 2022 的 C++ 桌面工具及 Win32 SDK，再加上 Cocos2d-x 4.0 引擎目录和 `Resources/` 资源。

```powershell
& "C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe" -S . -B win32-build -G "Visual Studio 18 2026" -A Win32
& "C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe" --build win32-build --config Release
```

生成的 `DeckBuilder.exe` 位于 `win32-build/bin/DeckBuilder/Release/`。若同目录缺少 DLL 或 `Resources`，可从已有发布目录复制。联机测试方式为本机双开 `127.0.0.1` 与局域网双机两种。

2026-12-26 在本地完整源码目录实测 Win32 Release 编译通过；单机原有 ctest 全部通过（Adventure 1 项、Acceptance 5 项、Expansion 4 项，共 10/10）。联机规则自动化测试（`Tests/Coop`，纯 C++、不依赖 Cocos）实测 2/2 通过：`CoopCombatTest` 覆盖初始状态、出牌与回合顺序、状态序列化幂等、本地视角、绝世牌保底；`NetProtocolTest` 覆盖协议序列化 / 解析与字段转义。联机功能通过本机双开与局域网双机手动验证完整流程：建房 / 加入 / 准备 / 难度切换、地图双方同意、P1/P2 回合交替、双方各自选牌与营地补给、牌组 / 强化 / 血量继承、战败进入结束页并返回主菜单不残留、返回主菜单后单机不误判联机。Winsock2 真实连接稳定性、`BattleScene` 渲染与双端交互流程仍以手动测试为主；未另行校验图形界面以外的平台。

## 个人版本与团队终版的对应关系

本目录记录我负责的联机模块，直接基于小组仓库基线整合，未单独构建独立版本。联机模块依赖单机核心（`AppDelegate`、`MainMenuScene` 原版、`BattleScene` 原版、`SoloCombat`、`ContentCatalog`、`AdventureRun`、`BattleMotion`、`BattleHud`、`BoardUi`、`CardView`、`AdventureArt`、`RunState`）与存档 / 事件 / 升级模块（`Expansion/`、`Persistence/`、`Statistics/`、`PersonalUi/`），单独拆出无法编译运行。完整游戏的构建、启动和联机准备见团队最终交付包。

逐文件对照表：新增 8 个联机实现文件、8 个原有文件的接入改动、2 个新增文档、3 个联机测试文件。组员原有文件的接入改动保存在 `NetworkCoopDelivery.md` 记录中。

Codex 据此编写了联机网络层、会话层、规则层代码及接入改动，并协助编译验证和整理文档。相关 AI 对话记录见 [AIUsageRecord.md](./docs/AIUsageRecord.md)。本模块的完整设计与验证见 [NetworkCoopDelivery.md](./docs/NetworkCoopDelivery.md)。

## 逐文件说明

查看 8 个新增联机实现、8 个原有文件的接入改动、2 个新增文档和 3 个联机测试文件

### 新增的 8 个联机实现文件

| 功能 | 文件 | 用途 |
| --- | --- | --- |
| 网络协议 | [NetProtocol.h](./Classes/Network/NetProtocol.h) | 定义 `NetMessage`（`type` + `fields`）及 `serialize` / `parseLine` |
| 网络协议 | [NetProtocol.cpp](./Classes/Network/NetProtocol.cpp) | 文本行分帧、`KEY=VALUE` 字段转义、消息解析 |
| 网络会话 | [NetSession.h](./Classes/Network/NetSession.h) | Winsock2 TCP 单例接口，连接状态与事件结构 |
| 网络会话 | [NetSession.cpp](./Classes/Network/NetSession.cpp) | 监听 / 连接、后台接收线程、线程安全事件队列、本机 IPv4 探测 |
| 联机会话 | [CoopSession.h](./Classes/Coop/CoopSession.h) | 房间状态机接口、提议与选择状态 |
| 联机会话 | [CoopSession.cpp](./Classes/Coop/CoopSession.cpp) | 创建 / 加入 / 准备 / 难度 / 提议 / 营地与奖励选择，消息分流到冒险队列 |
| 合作战斗 | [CoopCombat.h](./Classes/Coop/CoopCombat.h) | `CoopPlayerState`、`CoopInput`、`CoopCombat` 接口 |
| 合作战斗 | [CoopCombat.cpp](./Classes/Coop/CoopCombat.cpp) | Host 权威规则、状态序列化、`makeViewForPlayer`、绝世牌保底、敌人血量 ×2 |

### 原有文件的 8 个接入修改

| 功能 | 文件 | 用途 |
| --- | --- | --- |
| 构建配置 | [CMakeLists.txt](./CMakeLists.txt) | 新增 4 个源码模块 + 链接 `ws2_32` |
| 冒险流程 | [AdventureRun.h](./Classes/AdventureRun.h) · [AdventureRun.cpp](./Classes/AdventureRun.cpp) | 新增 `exportState / importState(sharedOnly)`，共享进度与独立状态分离 |
| 主菜单 | [MainMenuScene.h](./Classes/MainMenuScene.h) · [MainMenuScene.cpp](./Classes/MainMenuScene.cpp) | 大厅页、地图 / 奖励 / 营地联机分支、`pollLobby` 消费冒险消息、结束页自动 `leaveRoom` |
| 战斗场景 | [BattleScene.h](./Classes/BattleScene.h) · [BattleScene.cpp](./Classes/BattleScene.cpp) | `coopMode_` 分支、`createCoopScene`、`setupCoopCombat`、`pollCoopNetwork`、`handleCoopMessage`、`displayHero`、状态 diff 补播动画 |
| 战斗界面 | [BattleHud.cpp](./Classes/BattleHud.cpp) | `buildHud` / `renderHand` / `renderDeck` / `toggleRelicDescription` / `showRules` 改用 `displayHero` 与 `combat_.difficulty`；`forecastPoison` 在合作模式走 `coop_->forecastPoison` |

### 新增的 2 个文档

| 功能 | 文件 | 用途 |
| --- | --- | --- |
| 交付说明 | [NetworkCoopDelivery.md](./docs/NetworkCoopDelivery.md) | 功能、协议、流程、测试、已知限制 |
| AI 使用记录 | [AIUsageRecord.md](./docs/AIUsageRecord.md) | AI 使用方式、采纳与未采纳说明、人工验证 |

### 新增的 3 个联机测试文件

| 功能 | 文件 | 用途 |
| --- | --- | --- |
| 测试构建 | [CMakeLists.txt](./Tests/Coop/CMakeLists.txt) | 独立测试工程，编译 CoopCombat / NetProtocol 与其依赖，注册 ctest |
| 规则测试 | [CoopCombatTest.cpp](./Tests/Coop/CoopCombatTest.cpp) | 初始状态、出牌与回合顺序、状态序列化幂等、本地视角、绝世牌保底 |
| 协议测试 | [NetProtocolTest.cpp](./Tests/Coop/NetProtocolTest.cpp) | 文本协议序列化 / 解析、特殊字符转义、空消息处理 |

## 说明与限制

- 本模块不改变原有单机流程；联机分支全部在 `session.inRoom()` 或 `coopMode_` 内判断。
- 断线重连不支持；任何一方断线后双方都需回到主菜单重新建房 / 加入。
- 随机事件节点在联机模式下对双方禁用，单机模式正常可用。
- 客机端不能存档 / 读档，仅房主可操作。
- 客机战斗动画通过 `STATE_SYNC` 状态 diff 补播，非逐帧完整。
