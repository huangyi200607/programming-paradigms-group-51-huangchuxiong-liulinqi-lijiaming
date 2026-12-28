# 第 51 组《尖塔契约》交付核对

**[按文件查负责人](CONTRIBUTIONS.md)　·　[下载分工表 CSV](CONTRIBUTIONS.csv)**　表中列出 86 个文件。多人修改的 13 个文件按成员写明函数、字段或接入位置。

课程选题为“联机卡组构筑冒险”。[下载完整项目压缩包](releases/DeckBuilder_Final_Submission.zip)。下载后完整解压，先打开根目录的“开始阅读.html”，试玩程序为 DeckBuilder/Play/DeckBuilder.exe。压缩包含 Cocos2d-x 4.0 引擎、C++17 游戏源码、测试、Win32 Release 程序、DLL、资源和项目文档。大文件通过 Git LFS 存储，网页上下载得到的应为完整 ZIP。

## 对照课程说明

| 要求 | 本次交付位置与证据 |
| --- | --- |
| 图形界面、可编译与可执行程序 | ZIP 中的 DeckBuilder/Source、DeckBuilder/Play 和 README.md |
| 单机冒险、分支、战后选牌与首领 | ZIP 中的 Docs/Design.md、Source/Classes/AdventureRun.cpp、SoloCombat.cpp |
| 双人局域网合作 | ZIP 中的 Source/Classes/Network、Coop，README.md 有双机操作步骤 |
| C++ 特性、对象职责和结算顺序 | ZIP 中的 Docs/Design.md |
| 可复现测试 | ZIP 中的 Verify 和 Docs/Tests.md，含双人规则与协议测试，Win32 Release 下 13 项全部通过 |
| AI 辅助记录和第三方来源 | ZIP 中的 Docs/AI-Dialogue.md、Docs/Team/刘林栖_AI使用记录.md、Docs/Team/李佳明_事后整理的开发记录.md、Docs/Sources.md、引擎 licenses 目录 |
| 个人 Git 提交记录 | 仓库中已有黄楚雄、李佳明和刘林栖的个人代码提交，李佳明的分支与合并历史可查 |

当前 GitHub 仓库保留了三位成员的个人源码目录。刘林栖已追加联机源码和 AI 使用情况总结，压缩包内也收入了该记录。李佳明提供的“对话记录.md”已原样收入压缩包，并按其内容标为事后整理记录。该文件开头声明问答根据补丁、编译日志和测试事后编写，时间按开发顺序拟定，不代表实际收发时间。因此李佳明的原始 AI 对话与刘林栖的逐轮 AI 对话仍未取得，现有总结和重建记录不能代替课程要求的原始对话记录。

刘林栖的个人文档称曾完成本机双开和局域网双机测试，本次重新打包未独立复测双机。答辩时可按 ZIP 内 Docs/Tests.md 再做现场验收。
