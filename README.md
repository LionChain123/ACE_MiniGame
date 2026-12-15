# ACE MiniGame

UE 5.8 C++ 第三人称探索与回合制战斗原型。玩家通过休息推进日期，收集风、林、火、山四种物品后进入战斗。战斗使用 Gameplay Ability System（GAS）管理技能、属性与伤害，使用 Common UI 实现操作菜单。

## 获取工程

~~~bash
git clone https://github.com/LionChain123/ACE_MiniGame.git
cd ACE_MiniGame
~~~

仓库包含 C++ 源码、配置、蓝图、关卡和动画资源，无需 Git LFS。也可在仓库首页选择 **Code → Download ZIP**，解压至较短的本地路径。运行工程需要 Unreal Engine 和 C++ 编译工具。

## 在 Windows 上运行

1. 安装 **Unreal Engine 5.8**（开发版本为 5.8.4）和 **Visual Studio 2022**，选择“使用 C++ 的游戏开发”、MSVC v143 和 Windows SDK。仓库根目录提供了 [.vsconfig](.vsconfig) 供核对组件。
2. 右键点击 [ACE_MiniGame.uproject](ACE_MiniGame.uproject)，选择 **Generate Visual Studio project files**。在 Windows 11 中可能需要先点“显示更多选项”。
3. 打开生成的解决方案，选择 **Development Editor / Win64**，生成 **ACE_MiniGame** 项目。
4. 双击 `ACE_MiniGame.uproject`，等待编辑器完成首次着色器编译。默认地图是 `Lvl_ThirdPerson`，点击 **Play** 开始。

## 快速体验

**直接体验战斗**　打开内容浏览器中的 `Content/Variant_Combat/Lvl_Combat`，点击 **Play**。轮到我方时选择轻攻击或重攻击，鼠标左键选敌，右键取消。角色会接近目标、攻击并返回原位。玩家的致命攻击会触发双人处决动画和特写镜头。

**体验完整流程**　从 `Content/ThirdPerson/Lvl_ThirdPerson` 开始。用 WASD 移动，鼠标转动视角，空格跳跃，Tab 查看菜单。靠近收集物按 E，在床边按 F 进入下一天。集齐四种物品后，在战斗入口按 E，进入战斗时每种消耗一份。

## 核心代码

| 模块 | 入口 | 关注点 |
| --- | --- | --- |
| 探索与跨关卡状态 | [DayGameInstance.cpp](Source/ACE_MiniGame/DayGameInstance.cpp) | 日期、收集物与关卡切换 |
| 回合调度 | [TurnManagerComponent.cpp](Source/ACE_MiniGame/Variant_Combat/Gameplay/TurnManagerComponent.cpp) | 行动顺序与回合推进 |
| 战斗编排 | [TurnBasedCombatGameMode.cpp](Source/ACE_MiniGame/Variant_Combat/TurnBasedCombatGameMode.cpp) | 队伍站位、行动与胜负结算 |
| 攻击能力 | [AttackGameplayAbility.cpp](Source/ACE_MiniGame/AttackGameplayAbility.cpp) | 接近、蒙太奇、处决与返回 |
| 属性与伤害 | [CombatAttributeSet.cpp](Source/ACE_MiniGame/Variant_Combat/Gameplay/CombatAttributeSet.cpp) · [CombatDamageEffect.cpp](Source/ACE_MiniGame/Variant_Combat/Gameplay/CombatDamageEffect.cpp) | 属性变化与 Gameplay Effect |
| 选敌与输入 | [TurnBasedCombatPlayerController.cpp](Source/ACE_MiniGame/Variant_Combat/TurnBasedCombatPlayerController.cpp) | 鼠标选敌与取消 |

工程基于 Unreal Engine 第三人称模板开发，保留了模板示例关卡。主要玩法位于上面列出的两个关卡中。
