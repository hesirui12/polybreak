<div align="center">

<img src="assets/icon.svg" width="128" alt="POLYBREAK icon">

# POLYBREAK

**C11 + raylib 的第一人称几何射击。噪声地形、堑壕、树林，敌人是六种程序化多面体。**

[![C11](https://img.shields.io/badge/C-11-2b5b84?logo=c&logoColor=white)](src/)
[![raylib](https://img.shields.io/badge/raylib-6.2-e59a9a)](https://www.raylib.com/)
[![build](https://img.shields.io/badge/build-gcc%20%7C%20llvm--mingw-4f8f4f)](build.sh)
[![platform](https://img.shields.io/badge/platform-Windows%20x64-0078d6)](build.bat)
[![assets](https://img.shields.io/badge/assets-zero%20textures%20%7C%20zero%20models-f0a93a)](#技术要点)

<img src="docs/screenshot-arena.png" width="820" alt="POLYBREAK gameplay">

</div>

---

## 这是什么

一个能从头玩到尾的第一人称射击：**9 波敌人 + 三阶段 Boss**，全部几何体、地面、树、音效都由代码生成，仓库里没有一张贴图、一个模型文件、一段音频。

设计目标是"形状就是规则"——你看到四棱锥就知道它冲得快但一枪就碎，看到立方体就知道它慢但耐打，看到土垄就知道子弹和光球会被挡。

## 快速开始

需要 `gcc`（MinGW / llvm-mingw）。raylib 6.2 不随仓库提交，先放进 `vendor/raylib/`：

```bash
# 1. 下载 raylib-6.2_win64_mingw-w64.zip，解压后让目录变成：
#    vendor/raylib/include/raylib.h
#    vendor/raylib/lib/libraylib.a

# 2. 构建 + 运行
./build.sh run      # git-bash / msys
build.bat           # Windows 双击
make run            # 有 make 时
```

产物 `build/polybreak.exe`，窗口图标读 `assets/icon-128.png`。

## 操作

| 键 | 行为 |
|---|---|
| `WASD` | 移动（贴地行走，上坡变慢） |
| 鼠标 | 视角 |
| 左键 | 开火（弹匣 9 发，打空自动换弹） |
| `R` | 换弹（1.1s） |
| `Shift` | 疾跑，消耗体力 |
| `Space` | 冲刺 0.15s，无敌，耗 25 体力 |
| `Esc` | 暂停 / 继续 |
| `F1` | 调试层：碰撞圈、AI 状态、FPS、实体计数 |
| 死亡 / 通关后 `R` | 重开 |

## 敌人

| 几何体 | 名称 | HP | 规则 | 打法 |
|---|---|---|---|---|
| 四棱锥 | **锥** TETRA | 30 | 成群直线冲脸 | 1 枪一个，边退边打 |
| 立方体 | **块** CUBE | 120 | 极慢，撞树/土垄会停顿 | 4 枪，绕树或下壕 |
| 八面体 | **晶** OCTA | 60 | 保持距离，需要地形视线才发射光球 | 2 枪，用山脊断它视线 |
| 圆环 | **刃** RING | 60 | 切向环绕 + 突进 | 别直线后退，往侧后拉 |
| 球体 | **雷** MINE | 30 | 贴脸后膨胀 0.6s 自爆 | 拉开距离或提前引爆 |
| 二十面体 | **核** CORE | 720 | 三阶段 Boss：追击 / 六向弹幕 / 双环+召唤 | 利用堑壕吃弹幕，冲刺穿环 |

## 技术要点

- **地形**：200×200m，200×200 网格（80k 三角面），3 层 Perlin fBm + 边界山脊；高度采样和网格用同一套三角剖分，所以脚下不会有缝
- **堑壕**：3 条折线按点到线段距离开挖，深 1.6m、净底宽 3.4m，两侧 0.55m 土垄；土垄吸收光球，山脊挡 hitscan
- **树林**：260 棵拒绝采样（坡度/壕沟/间距/出生点约束），树干挡人挡子弹，整片林合并成 2 个 draw call
- **无光照着色**：所有明暗在生成时按面法线烘焙进顶点色，运行时零光源、零 shader
- **战斗**：hitscan 对地形 / 树干 / 敌人取最近命中，0.03s 卡肉、闪白、碎片、弹道、震屏
- **音效**：`audio.c` 里用方波/噪声包络实时合成，`LoadSoundFromWave` 直接加载
- **确定性**：地图、树、壕沟由固定种子生成，同种子逐字节一致

## 结构

```
src/game.h        类型、常量、跨模块声明
src/game.c        生命周期、波次导演、每帧顺序、渲染
src/terrain.c     Perlin fBm、壕沟剖面、高度采样、地形射线
src/props.c       树/岩柱合并网格、树干碰撞
src/geom.c        多面体生成 + 顶点色烘焙
src/player.c      地形跟随移动、体力/冲刺、相机
src/enemy.c       敌人类型表、AI、分离、卡住自解
src/combat.c      hitscan、弹匣换弹、敌弹、接触伤害
src/fx.c          碎片、火花、弹道、震屏、飘字
src/hud.c         2D HUD
src/audio.c       程序化音效
src/main.c        窗口、CLI 模式、自检
tools/icon.js     图标生成器（SVG + PNG）
```

每帧顺序固定在 `game.c:GameUpdate`：
玩家 → 武器 → 敌人 → 敌弹 → 接触伤害 → 特效 → 波次导演 → 胜负。

## 验证

```bash
./build/polybreak.exe --selftest                    # 纯逻辑自检，无需窗口
./build/polybreak.exe --sim 300                     # 隐藏窗口跑整局（自动瞄准 + 走位 + 无敌）
./build/polybreak.exe --sim 40 --mortal --passive   # 站着挨打，验证死亡与重开
./build/polybreak.exe --capture --frames 60         # 截一帧到 shot_arena.png
./build/polybreak.exe --capture --menu --frames 20  # 菜单截图
```

最近一次结果：

| 检查 | 结果 |
|---|---|
| `--selftest`（12 项） | 全过：壕沟实测 1.60m 深、土垄 1508/1872 抬升且 0 处下沉、向下射线 60/60 误差 0.000m、树间距 ≥4m、同种子地图逐字节一致、200 次出生点全合法 |
| `--sim 300` | 141.7s 打通 9 波，82 杀，无崩溃 |
| `--sim 40 --mortal --passive` | 正确进入死亡态（hp 0）→ 重开后 wave 1 / hp 100 |
| `--capture` | 1440×810 稳 144 FPS；960×540 下 HUD 不错位 |

## 图标

`assets/icon.svg` 是唯一源文件，由 `tools/icon.js` 生成（正二十面体投影 + 面法线着色 + 瞄准环）：

```bash
node tools/icon.js          # 需要 npm i sharp 才能同时导出 PNG
```

## 已知限制

- 无跳跃/重力：移动就是高度场跟随，所以堑壕能下去也能直接走上来
- 树是静止的，没有风摆、阴影、雾
- 没有设置菜单、存档、手柄支持
- 数值只经过 bot 跑通验证：bot 2.4 分钟通关，比设计目标 4–6 分钟快，需要真人试玩后微调（数值集中在 `src/game.h` 顶部）

## 设计稿

初稿与实现记录（含偏离原因和验证数据）在 [DESIGN.md](DESIGN.md)。
