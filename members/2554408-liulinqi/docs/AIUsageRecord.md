# AI 使用记录

## 一、基本信息

- 项目：尖塔契约 DeckBuilder（C++17 / Cocos2d-x 4.0 / CMake / Win32）
- 本人负责模块：双人局域网联机
- AI 使用形式：对话式 AI 助手，用于代码分析、方案设计、代码生成、编译与运行排错、文档与答辩材料整理
- 使用时间：2026 年 12 月
- 说明：AI 输出均经过本人筛选、复制、修改、编译和运行验证；未直接采纳或已放弃的方案在下方注明。

---

## 二、使用目的与范围

1. 分析已有单机工程结构，确认联机模块的接入点。
2. 设计局域网双人合作架构：网络层、会话层、规则层、表现层接入方式。
3. 生成联机相关新增源码与对原有文件的最小接入修改。
4. 协助解决编译错误、运行时时序问题、联机流程 Bug。
5. 整理交付文档、答辩 PPT 结构、GitHub 上传说明。
6. 未使用 AI 生成美术资源、音频资源；未让 AI 直接操作仓库或提交代码。

---

## 三、按阶段记录

### 1. 工程分析与接入点确认

- 输入：原工程说明、CMakeLists、MainMenuScene、BattleScene、SoloCombat、AdventureRun、ContentCatalog、BattleHud 等文件。
- AI 输出：
  - 梳理单机分层：表现层 / 规则层 / 数据层；
  - 确认 `MainMenuScene::lobby()`、`BattleScene::setTeammateStatus()` 等预留接口；
  - 指出 `AdventureRun` 和 `SoloCombat` 为单玩家模型，联机需要新增权威状态。
- 人工处理：本人核对源码后确认接入点，决定不改单机规则、新增 `CoopCombat`。

### 2. 联机架构设计

- AI 输出：
  - Host 权威模型：Host 维护 `CoopCombat`，Guest 发意图，Host 校验并广播 `STATE_SYNC`；
  - 分层：`Network/`（TCP + 文本协议）、`Coop/`（房间状态机 + 战斗规则）；
  - 冒险层采用“共享进度 + 独立状态”，通过 `RUN_SYNC` 与 `importState(sharedOnly)` 实现；
  - 地图节点双方同意、奖励双方选完、营地双方选完的协作机制。
- 人工处理：本人确定采用 Host 权威方案；放弃早期独立 `CoopBattleScene` 简化方案，改为复用 `BattleScene`；断线重连经评估后决定不做。

### 3. 代码生成与接入

- AI 生成/建议的主要内容：
  - `Classes/Network/NetProtocol.h/.cpp`：文本协议序列化与解析；
  - `Classes/Network/NetSession.h/.cpp`：Winsock2 TCP、后台接收线程、事件队列、本机 IP 探测；
  - `Classes/Coop/CoopSession.h/.cpp`：房间状态、准备、难度、提议同意、营地/奖励选择；
  - `Classes/Coop/CoopCombat.h/.cpp`：双人权威战斗、状态序列化、本地视角 `makeViewForPlayer`；
  - `MainMenuScene`、`BattleScene`、`BattleHud`、`AdventureRun`、`CMakeLists.txt` 的接入修改。
- 人工处理：
  - 本人将代码放入工程并逐文件调整命名空间、头文件、接口签名；
  - 根据实际源码修正 AI 方案中的字段名和函数签名；
  - 删除未采用的早期 `CoopBattleScene` 流程引用；
  - 所有代码均经本地编译后提交到工程。

### 4. 编译与运行排错

- 典型问题与处理：
  - CMake 生成器与 VS 版本不匹配：改用本机 Visual Studio 18 2026 生成器；
  - `target_link_libraries` 混用 plain/keyword 签名：统一为 plain 并链接 `ws2_32`；
  - `MainMenuScene.h` 成员重复声明：人工删除重复项；
  - `solo::EnemyIntent`、`ContentCatalog::cardInfo` 命名空间错误：改为实际顶层类型/函数；
  - `NetSession` 线程与 `uintptr_t` 转换警告/错误：修正初始化和线程模型；
  - `BattleScene.cpp` 花括号不匹配、`openResult` 重复定义：人工定位并整段替换。
- 人工处理：本人根据编译器报错逐项修改，AI 仅提供定位和替换建议。

### 5. 联机功能测试与 Bug 修复

- 测试方式：
  - 单机原有 `ctest`；
  - 本机双开 `127.0.0.1`；
  - 局域网双机；
  - 完整流程：大厅 → 地图同意 → 战斗 → 奖励 → 营地 → Boss / 战败。
- 修复过的典型问题：
  - Guest 出牌后锁定未解锁、箭头残留；
  - P2 最后一击敌人后 Host 未触发结算；
  - 进战斗时牌组 / 强化 / HP 被重置：扩展 `CoopInput` 与 `BATTLE_READY` 携带真实数据；
  - Host 先选奖励导致 Guest 被跳过：增加 `REWARD_CHOICE` 双方完成机制；
  - 精英关第二个敌人初始显示已死亡：`setupCoopCombat` 使用当前 `encounter_`；
  - 战败后 Guest 卡在战斗场景：`RUN_SYNC` 处理 `PAGE=Defeat`；
  - 返回主菜单后单机误判联机：结束页调用 `leaveRoom()`；
  - `NetSession` 退出残留错误事件与线程竞态：调整 socket 关闭和线程模型；
  - `BATTLE_READY` 被吞：Guest 定时重发直到收到首份 `STATE_SYNC`。
- 人工处理：本人实际运行双开/局域网测试，记录现象并决定修复方案；AI 提供代码修改建议。

### 6. 文档、答辩与仓库操作

- AI 协助整理：
  - `docs/NetworkCoopDelivery.md` 交付说明；
  - 答辩 PPT 的页面结构与讲解稿；
  - GitHub 上传文件清单、分支/PR 操作说明；
  - 本 AI 使用记录。
- 人工处理：本人核对文档内容与实际代码一致，删除不准确表述，按课程要求调整格式。

---

## 四、AI 输出采纳与未采纳说明

- 采纳：网络层、会话层、`CoopCombat`、冒险层同步、状态 diff 动画、`BATTLE_READY` 数据继承、双方同意/等待机制、交付文档结构。
- 未采纳或放弃：
  - 早期独立 `CoopBattleScene` 简化战斗场景（后改为复用 `BattleScene`）；
  - 断线重连方案（评估后因时间原因不做）；
  - 随机事件节点联机交互（联机模式禁用事件入口）；
  - 部分过度抽象/额外重构建议（为保持单机流程稳定未采用）。
- 说明：AI 生成的代码和文本不是直接提交的最终版本，均经过本人阅读、修改、编译和测试。

---

## 五、验证证据

- 单机原有测试：CTest 通过（1/1、5/5、4/4）。
- Win32 Release 编译成功。
- 本机双开与局域网双机完成：
  - 建房/加入/准备/难度；
  - 地图节点双方同意；
  - 合作战斗 P1/P2 回合、敌方阶段；
  - 奖励双方各自选牌；
  - 营地双方各自选择；
  - 牌组、强化、HP 继承到下一战；
  - 战败进入结束页并返回主菜单；
  - 返回主菜单后可正常开始单机。
- 相关说明见 `docs/NetworkCoopDelivery.md`。

---

## 六、声明

本人在使用 AI 助手时，仅将其作为分析、设计和代码草稿工具。所有最终提交的代码、文档和测试结果均由本人确认、修改并实际运行验证。AI 未直接访问或修改小组仓库，未代替本人进行提交。