# 尖塔契约 DeckBuilder · 双人局域网联机模块

《程序设计范式》期末项目 · 联机开发部分

基于小组三人合作的 C++17、Cocos2d-x 4.0、CMake、Win32 工程。  
本模块在原有单机冒险、战斗、存档、统计、升级、事件之上，加入局域网双人合作能力，不改变原有单机流程与既有测试。

---

## 一、功能一览

- **大厅与房间**：主菜单「双人大厅」页，支持创建 / 加入局域网房间、显示本机 IP、双方准备、4 档难度选择
- **合作战斗**：Host 权威双人战斗，双方独立手牌/能量/护盾/牌组/遗物，共享敌人，P1 → P2 → 敌方 → 下一回合
- **战斗表现复用**：复用单机 `BattleScene`、`BattleHud`、`BattleMotion` 表现层，Guest 通过 `makeViewForPlayer` 渲染本地视角
- **冒险层同步**：共享地图进度 + 独立英雄 / 血量 / 牌组 / 奖励 / 营地选择
- **协作机制**：地图节点双方同意、奖励各自选完、营地各自选完
- **完整战斗继承**：奖励牌、营地补给、强化牌（`upgraded` 标记）、血量、遗物带入下一场战斗

---

## 二、快速开始

### 编译

在源码根目录执行（使用 Visual Studio 自带的 CMake）：

```powershell
& "C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe" -S . -B win32-build -G "Visual Studio 18 2026" -A Win32
& "C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe" --build win32-build --config Release
```

生成的程序位于：

```
win32-build/bin/DeckBuilder/Release/DeckBuilder.exe
```

若同目录缺少 DLL 或 `Resources`，可从已有发布目录复制。

### 运行联机

1. 两台电脑接入同一局域网（或同一台电脑双开测试）。
2. 一端进入「双人大厅」→「创建房间（监听 7777）」，界面会显示本机局域网 IP。
3. 另一端进入「双人大厅」→「输入对方 IP」，用键盘输入对方 IP，按 Enter 或点击「加入房间」。
4. 双方点击「准备」；房主可先选择难度（简单 / 正常 / 困难 / 地狱）。
5. 房主点击「开始合作冒险」，双方进入地图。
6. 任意一方点击地图节点，对方出现「同意 / 拒绝」；双方都同意后进入合作战斗。

> 若连接失败，请检查 Windows 防火墙是否允许 `DeckBuilder.exe` 或 TCP 7777 入站。

---

## 三、代码结构

### 新增模块

```
Classes/
├─ Network/                  网络层
│  ├─ NetProtocol.h/.cpp     文本协议：序列化 / 解析
│  └─ NetSession.h/.cpp      Winsock2 TCP 单例、接收线程、事件队列
└─ Coop/                     会话与规则层
   ├─ CoopSession.h/.cpp     房间状态机、消息分流
   └─ CoopCombat.h/.cpp      Host 权威双人战斗、状态同步
```

### 修改的原有文件

| 文件 | 改动 |
| --- | --- |
| `CMakeLists.txt` | 新增源码 + 链接 `ws2_32` |
| `Classes/AdventureRun.h/.cpp` | 新增 `exportState / importState(sharedOnly)` |
| `Classes/MainMenuScene.h/.cpp` | 大厅、地图/奖励/营地联机分支 |
| `Classes/BattleScene.h/.cpp` | `coopMode_` 分支、状态同步、diff 动效 |
| `Classes/BattleHud.cpp` | 本地视角渲染（`displayHero`） |

### 架构分层

```
┌──────────────────────────────────────────┐
│ 表现层  BattleScene / BattleHud          │
├──────────────────────────────────────────┤
│ 规则层  CoopCombat（Host 权威）           │
├──────────────────────────────────────────┤
│ 会话层  CoopSession（房间状态机）         │
├──────────────────────────────────────────┤
│ 网络层  NetSession / NetProtocol          │
├──────────────────────────────────────────┤
│ 底层    Winsock2 / Cocos2d-x              │
└──────────────────────────────────────────┘
```

---

## 四、核心设计

### Host 权威模型

- 所有规则计算、随机数、胜负判定都在 Host 的 `CoopCombat` 中
- Guest 只发意图（`PLAY_CARD` / `END_TURN`），Host 校验并广播全量状态 `STATE_SYNC`
- 随机数只跑在 Host，避免双端 RNG 漂移
- Guest 无法作弊

### 状态同步

- Host 每次状态变化广播全量 `STATE_SYNC`（单条 1～3 KB），任何时刻 Guest 都能一句话对齐
- Guest 端通过前后状态 diff 补播受击、伤害数字、护盾、中毒动画
- 通过 `makeViewForPlayer` 返回 `solo::Combat` 视图，`BattleHud` / `CardView` / `BattleMotion` 渲染代码零改动

### 冒险层同步

- 共享字段：`phase` / `active` / `completed` / `completedCount` / 地图进度
- 独立字段：`hero` / `hp` / 牌组 / 奖励 / 营地选择
- Guest 端 `importState(sharedOnly=true)` 只更新共享字段，保留自己的独立状态

---

## 五、协议一览

| 类型 | 方向 | 说明 |
| --- | --- | --- |
| `ROOM_STATE` | Host → Guest | 双方英雄、准备状态、HP、难度 |
| `READY` | Guest → Host | 客机准备/取消准备 |
| `START_GAME` | Host → Guest | 开始合作冒险 |
| `PROPOSE_BATTLE` | 双向 | 提议进入某个 Encounter |
| `ACCEPT_BATTLE` | 双向 | 同意对方的提议 |
| `REJECT_BATTLE` | 双向 | 拒绝对方的提议 |
| `COOP_BATTLE_START` | Host → Guest | 正式进入合作战斗 |
| `BATTLE_READY` | Guest → Host | 客机上报当前牌组/血量/遗物 |
| `STATE_SYNC` | Host → Guest | 战斗全量状态 |
| `PLAY_CARD` | Guest → Host | 客机出牌意图 |
| `END_TURN` | Guest → Host | 客机结束回合意图 |
| `RUN_SYNC` | Host → Guest | 冒险共享状态 + PAGE |
| `RUN_ACTION` | Guest → Host | 客机操作意图 |
| `REWARD_CHOICE` | Guest → Host | 客机奖励选择完成 |
| `CAMP_CHOICE` | 双向 | 营地选择 |
| `BYE` | 双向 | 离开房间 |

协议格式：`TYPE|KEY=VALUE|KEY=VALUE\n`，由 `NetProtocol` 处理，无第三方依赖。

---

## 六、测试

### 单机回归

```powershell
ctest --test-dir win32-build -C Release --output-on-failure
```

应全部通过（1/1 + 5/5 + 4/4）。

### 联机测试清单

- 建房 / 加入 / 准备 / 难度切换
- 地图节点双方同意
- P1 / P2 回合交替，敌人血量 ×2
- 双方各自选牌（各自职业的三张奖励牌）
- 双方各自营地补给
- 新选牌 / 强化牌 / 扣血 / 回血带入下一战
- 战败进入「冒险结束」页，返回主菜单不残留
- 返回主菜单后开启单机不误判联机

---

## 七、已知限制

- **断线重连**：不支持。任何一方断线后双方都需回到主菜单重新建房/加入。
- **随机事件节点**：联机模式下对双方禁用，单机模式正常可用。
- **读档 / 存档**：客机端禁用，仅房主可操作。
- **客机动画**：通过 `STATE_SYNC` 状态 diff 补播，非逐帧完整。

---

## 八、文档与资源

- `docs/NetworkCoopDelivery.md`：完整的交付说明（功能、协议、流程、测试、已知限制）
- `docs/AIUsageRecord.md`：AI 使用记录
- `Resources/`：游戏美术与音频资源（原工程交付）

---

## 九、文件归属

- **第一位组员**：单机核心（`AppDelegate`、`MainMenuScene` 原版、`MenuControls`、`BattleScene` 原版、`SoloCombat`、`ContentCatalog`、`AdventureRun` 原版、`BattleMotion`、`BattleHud` 原版、`BoardUi`、`CardView`、`AdventureArt`、`RunState`）
- **第二位组员**：存档、统计、事件、升级模块（`Expansion/`、`Persistence/`、`Statistics/`、`PersonalUi/`）
- **本人**：`Classes/Network/`（`NetProtocol`、`NetSession`）、`Classes/Coop/`（`CoopSession`、`CoopCombat`）+ 上文「修改的原有文件」中列出的文件

原交付与既有测试保持不动；联机分支全部在 `session.inRoom()` 或 `coopMode_` 内判断，单机流程不受影响。
