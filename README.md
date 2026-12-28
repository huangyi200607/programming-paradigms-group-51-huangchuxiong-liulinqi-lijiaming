# 尖塔契约 · DeckBuilder

2026 年《程序设计范式》期末项目 · 第 51 组 · 选题三

**[按文件查负责人](CONTRIBUTIONS.md)　·　[下载分工表 CSV](CONTRIBUTIONS.csv)**　表中列出 86 个文件。多人修改的 13 个文件按成员写明函数、字段或接入位置。

## 成员与代码入口

| 成员 | 学号 | 负责内容 | 当前 Git 记录 |
| --- | --- | --- | --- |
| 黄楚雄 | 2554411 | 单机冒险、卡牌结算、地狱难度搜索、菜单与战斗表现、美术接入和单机测试。主要文件包括 ContentCatalog.cpp、AdventureRun.cpp、SoloCombat.cpp、BattleMotion.cpp | [单机核心与基础工程](members/2554411-huangchuxiong/) · [个人说明](members/2554411-huangchuxiong/README.md) |
| 李佳明 | 2553829 | 存读档、统计与历史、随机事件、营地强化及对应界面与测试。主要文件包括 EventManager.cpp、CardUpgrade.cpp、AdventureSave.cpp、AdventureSession.cpp | [冒险扩展与测试](members/2553829-lijiaming/) · [个人说明](members/2553829-lijiaming/README.md) |
| 刘林栖 | 2554408 | TCP 通信、房间准备、双人战斗、地图与奖励同步、联机测试。主要文件包括 NetSession.cpp、NetProtocol.cpp、CoopSession.cpp、CoopCombat.cpp | [双人局域网联机模块](members/2554408-liulinqi/) · [个人说明](members/2554408-liulinqi/README.md) |

三位成员的个人代码和说明保留在各自目录。李佳明的个人分支通过 [合并请求 #1](https://github.com/huangyi200607/programming-paradigms-group-51-huangchuxiong-liulinqi-lijiaming/pull/1) 合入主分支，原有提交历史可查。主菜单、战斗场景和冒险状态在团队整合版中有共同接入改动，个人目录用于核查分工。

## 构建与验收

本仓库包含三位成员的个人模块、源码及说明。[完整项目压缩包](releases/DeckBuilder_Final_Submission.zip)放在 releases 目录，使用 Git LFS 存储。它包含完整游戏的引擎、图形资源、可执行程序、Win32 Release 构建和联机整合内容。下载完整 ZIP 后，先打开其中的“开始阅读.html”，再按根目录 README 运行或编译。[课程要求与交付核对](SUBMISSION.md)列出已完成内容和待补记录。

- [黄楚雄的单机规则测试与构建说明](members/2554411-huangchuxiong/README.md) · [AI 对话摘录及源码对照](members/2554411-huangchuxiong/docs/AI-Module-Index.md)
- [李佳明的个人模块、测试入口与分工说明](members/2553829-lijiaming/README.md)
- [李佳明的 AI 使用说明](members/2553829-lijiaming/docs/MyContribution.md)
- [刘林栖的联机代码与个人说明](members/2554408-liulinqi/README.md)
- [刘林栖的 AI 使用记录](members/2554408-liulinqi/docs/AIUsageRecord.md)

AI 辅助开发记录以实际对话与个人说明为准。黄楚雄的开发对话摘录收录在团队交付包 Docs/AI-Dialogue.md。刘林栖的 AI 使用情况总结已收入团队包。同学提供的李佳明“对话记录.md”也收入团队包，但文件开头明确说明问答和时间是事后编写，不能作为原始聊天记录。李佳明与刘林栖的逐轮原始对话仍待本人提供。
