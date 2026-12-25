# 第 51 组《尖塔契约》交付核对

课程选题为“联机卡组构筑冒险”。[下载完整项目压缩包](releases/DeckBuilder_Final_Submission.zip)。下载后完整解压，先打开根目录的“开始阅读.html”，试玩程序为 DeckBuilder/Play/DeckBuilder.exe。压缩包含 Cocos2d-x 4.0 引擎、C++17 游戏源码、测试、Win32 Release 程序、DLL、资源和项目文档。大文件通过 Git LFS 存储，网页上下载得到的应为完整 ZIP。

## 对照课程说明

| 要求 | 本次交付位置与证据 |
| --- | --- |
| 图形界面、可编译与可执行程序 | ZIP 中的 DeckBuilder/Source、DeckBuilder/Play 和 README.md |
| 单机冒险、分支、战后选牌与首领 | ZIP 中的 Docs/Design.md、Source/Classes/AdventureRun.cpp、SoloCombat.cpp |
| 双人局域网合作 | ZIP 中的 Source/Classes/Network、Coop，README.md 有双机操作步骤 |
| C++ 特性、对象职责和结算顺序 | ZIP 中的 Docs/Design.md |
| 可复现测试 | ZIP 中的 Verify 和 Docs/Tests.md，整理时 11 项测试在 Win32 Release 下通过 |
| AI 辅助记录和第三方来源 | ZIP 中的 Docs/AI-Dialogue.md、Docs/Sources.md、引擎 licenses 目录 |
| 个人 Git 提交记录 | 仓库中已有黄楚雄、李佳明的源码提交与合并历史；刘林栖已提交个人目录占位文件，尚需补齐联机源码与测试记录 |

当前 GitHub 仓库完整保留了黄楚雄和李佳明可核查的个人源码目录。刘林栖在 2026 年 12 月 25 日新增了一个个人目录占位文件，文件中还没有联机源码。联机代码已在最终 ZIP 中。李佳明原始 AI 对话和刘林栖的 AI 使用情况尚未取得，文档只陈述可核查材料，不以文字说明代替原始记录。

完整 ZIP 不会因个人目录占位文件而形成可供核查的联机开发历史。答辩时需要由该成员说明并补交真实源码与历史。两台独立设备的联机操作需按 ZIP 内 Docs/Tests.md 进行现场验收。
