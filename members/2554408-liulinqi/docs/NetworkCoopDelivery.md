# 双人局域网联机模块交付说明

《程序设计范式》期末项目 · 联机开发部分

基于小组三人合作的 C++17、Cocos2d-x 4.0、CMake、Win32 工程。
本模块在原有单机冒险、战斗、存档、统计、升级、事件之上，加入局域网双人合作能力，
不改变原有单机流程与既有测试。

---

## 一、我的工作概览

- **网络协议与传输层**：自实现轻量文本协议 `TYPE|K=V|...` 与 Winsock2 TCP 会话层，
  支持 Host/Guest、后台接收线程、线程安全事件队列、换行分帧。
- **大厅与房间**：主菜单「双人大厅」页，支持创建房间（监听 7777）、输入对方 IP 加入、
  显示本机局域网 IP、双方准备、难度选择（复用单机 4 档难度）。
- **合作战斗**：Host 权威的 `CoopCombat`，双方各自独立手牌/能量/护盾/牌组/遗物，
  共享敌人状态；P1 → P2 → 敌方 → 下一回合；敌人血量按单机数值 ×2；
  Guest 通过 `PLAY_CARD` / `END_TURN` 发意图，Host 校验并 `STATE_SYNC` 广播。
- **联机接入单机战斗场景**：复用原有 `BattleScene`、`BattleHud`、`BattleMotion`、
  `CardView` 表现层；新增 `coopMode_` 分支；Guest 端通过 `makeViewForPlayer` 渲染本地视角，
  并对 `STATE_SYNC` 做前后状态 diff 播放受击/伤害/护盾/中毒动画。
- **冒险层同步**：Host 权威维护 `AdventureRun`，通过 `RUN_SYNC` 下发共享字段；
  Guest 通过 `RUN_ACTION` 发起操作；`importState(sharedOnly)` 保证 Guest 保留自己的
  英雄/HP/牌组/奖励/营地选择。
- **关卡同意与补给等待**：地图节点进入需要 `PROPOSE_BATTLE` / `ACCEPT_BATTLE` /
  `REJECT_BATTLE` 双方同意；奖励牌通过 `REWARD_CHOICE` 双方独立选完后才进入地图；
  营地补给通过 `CAMP_CHOICE` 双方各自选择完才进入下一关。
- **完整战斗继承**：双方各自的牌组、奖励牌、营地补给牌、强化牌（`upgraded` 标记）与
  当前真实 HP 通过 `BATTLE_READY` 消息由客机发给房主，房主用真实数据构造 `CoopCombat`；
  上一战掉的血与营地回的血会正确带入下一战。
- **大招保底**：`CoopCombat` 与单机一致的绝世牌保底机制，每场最多触发一次，
  `ultimateSeen` 在状态中同步。
- **战败与结束流程**：胜利进入奖励页、战败进入「冒险结束」页；房主广播
  `PAGE=Reward/Defeat`，双方都能正确切场景，点「返回主菜单」自动离开房间避免残留联机状态。
- **断线与异常**：`BYE` 通知、断开检测、Guest 无法在联机中存档/读档/进入事件节点等保护。
- **工程改动**：`CMakeLists.txt` 增补源码与 `ws2_32`；`MainMenuScene`、`BattleScene`、
  `BattleHud`、`AdventureRun` 最小接入；单机流程与 `ctest` 保持通过。

---

## 二、新增源码

### 网络层

- **`Classes/Network/NetProtocol.h/.cpp`**：定义 `NetMessage`（`type` + `fields`）、
  `serialize` / `parseLine`，换行分帧、`KEY=VALUE` 字段转义。
- **`Classes/Network/NetSession.h/.cpp`**：Winsock2 TCP 单例，提供 `startHost` /
  `connectToHost` / `disconnectPeer` / `send` / `pollEvent`、后台接收线程、
  `recvBuffer_` 分帧、线程安全事件队列、`localIPv4Addresses()` 获取本机局域网 IP。
  `stopThreads` 优雅关闭：先关闭监听 socket 让 `accept()` 返回，再关闭 peer socket
  让 `recv()` 返回，避免正常退房时产生残留错误事件。

### 联机会话与规则

- **`Classes/Coop/CoopSession.h/.cpp`**：房间状态机，提供 `createRoom` / `joinRoom` /
  `toggleReady` / `requestStartBattle`；难度选择 `setDifficulty`；提议与同意
  `proposeBattle` / `acceptRemoteProposal` / `rejectRemoteProposal`；营地选择
  `submitCampChoice`；奖励选择 `markLocalRewardChoice`；冒险消息队列
  `popAdventureMessage`。`leaveRoom()` 会清空 `adventureMessages_`、提议、营地选择与
  奖励选择状态，避免残留到下一局。
- **`Classes/Coop/CoopCombat.h/.cpp`**：双人权威战斗，包含 `CoopPlayerState`、
  `CoopInput`、`CoopCombat`；`CoopInput` 支持传入两位玩家各自的
  `std::vector<expansion::CardInstance>` 牌组（含是否升级）、`std::vector<Relic>` 遗物、
  当前真实 HP；提供 `play` / `endPlayerTurn` / `startEnemyPhase` / `tickEnemyPoison` /
  `actEnemyStep` / `nextRound` / `advanceToPlayer`；`rollUltimate` 实现与单机一致的
  绝世牌保底；`makeStateMessage` / `applyState` 状态序列化；`makeViewForPlayer`
  生成本地视角供 `BattleScene` 渲染；敌人血量初始化按单机
  `ContentCatalog::enemyMaxHp` 结果 ×2。

---

## 三、修改的原有文件

- **`CMakeLists.txt`**：新增 `Network/NetProtocol`、`Network/NetSession`、
  `Coop/CoopSession`、`Coop/CoopCombat` 源文件；Windows 下链接 `ws2_32`。
- **`Classes/AdventureRun.h/.cpp`**：新增 `exportState()` /
  `importState(state, sharedOnly)`，用于冒险层同步；`sharedOnly=true` 时只导入共享字段
  （phase / active / completed / completedCount），保留 Guest 自己的
  hero/HP/牌组/奖励/营地状态，也不污染 Guest 的 `eventState_`。
- **`Classes/MainMenuScene.h/.cpp`**：新增 `lobby()` 完整实现
  （创建/加入/准备/难度/IP 输入/成员状态）；新增 `pollLobby()`、
  `refreshLobbyLabels()`、`lobbySignature()`、`startCoopAdventure()`、
  `startCoopBattleInternal()`、`broadcastRunSync()`、`handleRunSync()`、
  `handleRunAction()`、`handleCoopBattleStart()`、`processCampChoices()`、
  `refreshMapUi()`、`submitAdventureAction()`；改造 `map()`、`reward()`、
  `upgradePage()`、`startBattle()` 接入联机流程；Guest 端禁用存档、读档与事件节点；
  联机时不调用单机 `personal::begin()` 避免统计会话残留；胜利/战败页的「返回主菜单」
  自动 `leaveRoom()`。
- **`Classes/BattleScene.h/.cpp`**：新增 `createCoopScene`、`setupCoopCombat`、
  `pollCoopNetwork`、`handleCoopMessage`、`broadcastCoopState`、`sendCoopBattleReady`、
  `canCoopActLocally`、`canPlayerPay`、`coopHostSwitchToP2`、`coopHostEndP2Turn`、
  `refreshCoopTeammate`、`displayHero`；`prepareBattle`、`playCard`、`resolveCard`、
  `endTurn`、`enemyIntent`、`openResult`、`update`、`setup`、`buildArena`、`flyCard`
  等加入 `coopMode_` 分支；Guest 端收到 `STATE_SYNC` 后做状态 diff 播放受击/伤害/
  护盾/中毒动画并重新计算 `locked_`；`BATTLE_READY` 由 Guest 携带
  `HERO/HP/MAXHP/WINS/DECK/RELICS` 发给 Host，Host 用真实数据构造战斗；
  Guest 端 `BATTLE_READY` 采用定时重发直到首次收到 `STATE_SYNC`；
  `openResult` 幂等且 Guest 端在 `RUN_SYNC` 到达时兜底 `setBattleHealth`。
- **`Classes/BattleHud.cpp`**：`buildHud`、`renderHand`、`renderDeck`、
  `toggleRelicDescription`、`showRules` 中 `run_->hero()` / `run_->heroName()` /
  `run_->difficulty()` 改为 `displayHero()` / `combat_.difficulty`；
  `forecastPoison` 在合作模式下走 `coop_->forecastPoison`。

---

## 四、联机流程说明

### 1. 大厅

主菜单 → 双人大厅：

- 创建房间：监听 0.0.0.0:7777，显示本机局域网 IP。
- 加入房间：输入对方 IP（键盘输入数字、点号，Enter 连接）。
- 难度选择：房主可切换简单 / 正常 / 困难 / 地狱（复用单机 4 档）。
- 双方点击「准备」。
- 双方都准备后，房主出现「开始合作冒险」。

### 2. 冒险层

开始合作冒险后：

- 房主创建 `AdventureRun`，广播 `RUN_SYNC(Map, NEW_RUN=1)`。
- 双方进入地图页；客机收到 `NEW_RUN` 重建自己的 `RunState`。
- 地图节点点击时，房主/客机均可发起 `PROPOSE_BATTLE`；对方显示「同意 / 拒绝」面板；
  双方同意后由房主 `startBattle` 并广播 `COOP_BATTLE_START`。
- 进入合作战斗。

### 3. 合作战斗

- **进场同步**：Guest 端发送 `BATTLE_READY`，携带自己当前的
  `HERO / HP / MAXHP / WINS / DECK / RELICS`；Host 收到后用双方真实数据构造
  `CoopCombat` 并立刻 `broadcastCoopState()`；Guest 收到第一份 `STATE_SYNC` 后停止重发
  `BATTLE_READY` 并进入战场。
- **P1 回合**（房主操作）：房主 `play` / `endTurn`，`CoopCombat` 结算并广播
  `STATE_SYNC`。
- **P2 回合**（客机操作）：客机发送 `PLAY_CARD` / `END_TURN`（发意图，锁定并清除瞄准箭头）；
  房主校验并执行，广播 `STATE_SYNC`；若 P2 最后一击导致敌人全灭，Host 立刻
  `queueVictory()`。
- **敌方阶段**：房主统一执行 `startEnemyPhase` / `tickEnemyPoison` / `actEnemyStep` /
  `nextRound`；广播 `STATE_SYNC`；客机根据前后状态差异播放动画。
- **战斗结束**：房主 `openResult`，`resolveBattle`，广播 `RUN_SYNC(Reward/Defeat)`；
  客机收到后切场景。

### 4. 奖励与营地

- **奖励页**：双方各自看到自己职业的三张奖励牌；各自选牌或跳过，本地
  `claimReward` / `skipReward` 并 `markLocalRewardChoice`；客机发送 `REWARD_CHOICE`；
  房主收到 `REWARD_CHOICE` 记为 `remoteRewardChoice_`；双方都选完后房主
  `clearRewardChoices` 并广播 `RUN_SYNC(Map)`；客机收到 Map 时清空本地 reward 状态，
  避免下一轮被跳过。
- **营地补给**：双方各自点击休整 / 取补给牌 / 强化卡牌；通过 `CAMP_CHOICE` 同步到对方；
  双方都选择后由房主执行并广播 `RUN_SYNC`。

### 5. 结束与退出

- 战斗胜利进入奖励页，战败进入「冒险结束」页；房主广播 `PAGE=Reward/Defeat`，
  双方都能正确切场景。
- 结束页的「返回主菜单」按钮在联机状态下会先调用 `leaveRoom()` 再跳转，避免
  `inRoom()` 残留影响单机流程。

---

## 五、协议一览

- **`ROOM_STATE`**（Host → Guest）：双方英雄、准备状态、HP、难度。
- **`READY`**（Guest → Host）：客机准备/取消准备。
- **`START_GAME`**（Host → Guest）：开始合作冒险（含 Encounter、Seed、难度、
  双方英雄与 HP）。
- **`PROPOSE_BATTLE`**（双向）：提议进入某个 Encounter，等待对方同意。
- **`ACCEPT_BATTLE`**（双向）：同意对方的提议。
- **`REJECT_BATTLE`**（双向）：拒绝对方的提议。
- **`COOP_BATTLE_START`**（Host → Guest）：正式进入合作战斗（Encounter、Seed）。
- **`BATTLE_READY`**（Guest → Host）：进入战斗后客机发送自己当前的
  `HERO / HP / MAXHP / WINS / DECK / RELICS`，请求同步；未收到首份 `STATE_SYNC` 前
  定时重发。
- **`STATE_SYNC`**（Host → Guest）：战斗全量状态，包含双方手牌/抽牌/弃牌/HP/护盾/
  能量/遗物/king/biohazard/ultimateSeen、敌人 HP/护盾/中毒/虚弱/易伤/charged/
  rageUsed/acted、回合与当前行动方。
- **`PLAY_CARD`**（Guest → Host）：客机出牌意图（Player、Hand、Target）。
- **`END_TURN`**（Guest → Host）：客机结束回合意图。
- **`RUN_SYNC`**（Host → Guest）：冒险共享状态 +
  `PAGE`（Map/Reward/Defeat/Home/Upgrade/Load/History/Lobby）+ `NEW_RUN`。
- **`RUN_ACTION`**（Guest → Host）：客机操作意图。
- **`REWARD_CHOICE`**（Guest → Host）：客机奖励选择完成标记。
- **`CAMP_CHOICE`**（双向）：营地选择（`REST` / `CARD` / `UPGRADE`，`UPGRADE` 带
  `INDEX`）。
- **`BYE`**（双向）：离开房间。

协议采用文本行格式：`TYPE|KEY=VALUE|KEY=VALUE\n`，由
`NetProtocol::serialize` / `parseLine` 处理，避免引入第三方 JSON 依赖。

---

## 六、编译与运行

在 `02_工程源码/DeckBuilder` 根目录使用 Visual Studio 自带的 CMake 执行：

```powershell
& "C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe" -S . -B win32-build -G "Visual Studio 18 2026" -A Win32
& "C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe" --build win32-build --config Release
```

生成的程序位于：

```
02_工程源码/DeckBuilder/win32-build/bin/DeckBuilder/Release/DeckBuilder.exe
```

若同目录缺少 DLL 或 `Resources`，可从已有发布目录复制。运行环境要求 Windows 10 及以上，
无需额外依赖。

**注意**：改动代码后编译出来的新 exe 需要手动覆盖到交付目录的
`03_Win32_Release\Release\DeckBuilder.exe`，否则外部测试拿到的还是旧版本。

---

## 七、双机测试步骤(包含联机准备部分)

1. 两台电脑接入同一局域网（或同一台电脑双开测试）。
2. 一端进入「双人大厅」→「创建房间（监听 7777）」，界面会显示本机局域网 IP。
3. 另一端进入「双人大厅」→「输入对方 IP」，用键盘输入对方 IP，按 Enter 或点击
   「加入房间」。
4. 双方点击「准备」；房主可先选择难度（简单 / 正常 / 困难 / 地狱）。
5. 房主点击「开始合作冒险」，双方进入地图。
6. 任意一方点击地图节点，对方出现「同意 / 拒绝」；双方都同意后进入合作战斗。
7. 战斗中双方各自独立手牌、能量、护盾、牌组；P1 → P2 → 敌方 → 下一回合；
   敌人血量按单机数值 ×2；客机出牌后箭头自动消失。
8. 战斗结束后双方各自选牌（奖励页），都选完回到地图。
9. 精英/毒雾战后进入营地，双方各自选择休整 / 补给 / 强化，都选完后进入下一关。
10. 新选的牌、强化的牌、扣掉的血量、营地回的 HP 都应正确带入下一场战斗。
11. 故意输掉一场，双方都应进入「冒险结束」页并可正常返回主菜单。
12. 从胜利/战败页返回主菜单后直接开一局单机，地图/奖励/营地都应正常工作，
    不会误判为联机卡住。
13. 房主创建房间后不等访客加入直接离开，或中途断开连接，不应报错或闪退。

常见问题：

- 连接失败请检查 Windows 防火墙是否允许 `DeckBuilder.exe` 或 TCP 7777 入站。
- 同一台电脑双开建议直接复制整个 `Release` 目录到两个不同路径。
- 如路径含中文或空格，遇到资源加载异常时建议整体复制到纯英文路径后重新编译。

---

## 八、已知限制

- **断线重连**：不支持。任何一方断线后双方都需回到主菜单重新建房/加入。
- **随机事件节点（问号节点）**：联机模式下对双方均禁用，需后续把事件选项改为
  `RUN_ACTION` 并完整同步 `eventState_` 交互；单机模式下正常可用。
- **读档 / 存档**：客机端已禁用，仅房主可操作；房主读档后需手动广播
  `RUN_SYNC(Load)`，目前流程中尚未自动触发。
- **客机战斗动画**：通过 `STATE_SYNC` 的状态 diff 播放受击/伤害/护盾/中毒动画；
  出牌动作为本地即时表现，不如房主端逐帧完整；如需完全一致，可在后续版本中引入
  操作事件流同步。
- **单机流程**：未引入联机分支影响，原有 `ctest` 单机验收保持通过。

---

## 九、文件归属

- **第一位组员交付**：单机核心，包含 `AppDelegate`、`MainMenuScene`（原版）、
  `MenuControls`、`BattleScene`（原版）、`SoloCombat`、`ContentCatalog`、
  `AdventureRun`（原版）、`BattleMotion`、`BattleHud`（原版）、`BoardUi`、
  `CardView`、`AdventureArt`、`RunState`。
- **第二位组员交付**：存档、统计、事件、升级模块，包含 `Expansion/`、
  `Persistence/`、`Statistics/`、`PersonalUi/` 等。
- **本人新增**：`Classes/Network/`（`NetProtocol`、`NetSession`）、
  `Classes/Coop/`（`CoopSession`、`CoopCombat`）。
- **本人接入修改**：`CMakeLists.txt`、`AdventureRun.h/.cpp`、
  `MainMenuScene.h/.cpp`、`BattleScene.h/.cpp`、`BattleHud.cpp`。
  
---

## 十、补充
### 1.C++ 特性使用说明
本模块使用了以下 C++ 特性（每项说明使用场景、为什么用、解决什么问题）：

- **`std::optional`（C++17）**：
  - 场景：`CoopPlayerState` 的 `pendingStart_`、`localProposal_`、`AdventureRun::upgradedDeckIndex_`
  - 为什么用：表达"未指定/未选择"的语义
  - 解决什么：避免用合法下标 0 或空字符串充当"空值"，防止误判
- **`std::map<std::string, std::string>`**：作为 `NetMessage::fields` 字段容器，免去第三方 JSON 依赖
- **`std::deque`**：`NetSession` 消息队列和 `CoopSession` 冒险消息队列，FIFO 消费，两端增删高效
- **`std::array`**：`CoopCombat::players_`（固定 2 人）、`units`，编译期定长，无动态分配
- **STL 算法 + 迭代器**：`std::find`、`std::remove_if`、`std::any_of`、`std::count_if` 清理手牌、判定胜负、统计
- **类与多态**：`BattleScene : Scene`、`MainMenuScene : Scene` 重写 `update / onExit / init`
- **`std::thread` + `std::mutex` + `std::lock_guard` + `std::atomic`**：`NetSession` 后台接收线程与主线程解耦，RAII 自动加解锁
- **`std::clamp` / 结构化绑定 / `std::string_view`**（C++17）：范围约束、一次解构多字段、只读字符串零拷贝

### 2.联机规则测试（`Tests/Coop`）

新增独立的纯 C++ 测试工程，不依赖 Cocos 引擎：

- **`CoopCombatTest`**：初始状态（敌人血量 ×2、双方独立英雄、手牌数）、出牌与回合顺序（P1→P2→敌方→下一回合）、`makeStateMessage` / `applyState` 幂等、`makeViewForPlayer` 本地视角、绝世牌保底触发
- **`NetProtocolTest`**：文本协议序列化 / 解析、字段转义（含 `|` 和换行）、空消息处理

构建与运行（需在完整工程中运行，因测试依赖 `SoloCombat`、`ContentCatalog`、`CardUpgrade` 等单机核心文件）：

```powershell
cmake -S Tests/Coop -B Tests/Coop/build -G "Visual Studio 18 2026" -A Win32
cmake --build Tests/Coop/build --config Release
ctest --test-dir Tests/Coop/build -C Release --output-on-failure

原交付与既有测试保持不动；联机分支全部在 `session.inRoom()` 或 `coopMode_` 内判断，
单机流程不受影响。
