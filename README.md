# POLYBREAK

C11 + raylib 6.2 的第一人称几何射击。噪声地形、树林、堑壕，敌人是六种程序化多面体。

设计稿见 [DESIGN.md](DESIGN.md)。

![arena](docs/screenshot-arena.png)

## 构建

依赖：`gcc`（MinGW / llvm-mingw，支持 `-lraylib -lopengl32 -lgdi32 -lwinmm`）+ raylib。

1. 从 raylib release 下载 `raylib-6.2_win64_mingw-w64.zip`，解压并把 `include/`、`lib/` 放进 `vendor/raylib/`（仓库不提交二进制）。
2. 构建：

```bash
./build.sh          # git-bash / msys
./build.sh run      # 构建并启动
build.bat           # Windows 双击，构建并启动
make run            # 有 make 时
```

产物：`build/polybreak.exe`。

## 操作

| 键 | 行为 |
|---|---|
| `WASD` | 移动（贴着地形走，上坡变慢） |
| 鼠标 | 视角 |
| 左键 | 开火（弹匣 9 发，打空自动换弹） |
| `R` | 换弹 |
| `Shift` | 疾跑（消耗体力） |
| `Space` | 冲刺（耗 25 体力，0.15s 无敌） |
| `Esc` | 暂停 / 继续 |
| `F1` | 调试层（碰撞圈、AI 状态、FPS） |
| 死亡/通关后 `R` | 重开 |

## 内容

- 200×200m 柏林噪声地形，80k 三角面，顶点色按高度/坡度着色
- 3 条折线堑壕（4.8m 宽、1.6m 深、两侧 0.55m 土垄），挖进高度场
- 260 棵随机树，树干挡人挡子弹，全林合并成 2 个 draw call
- 6 种几何体敌人 + Boss：

| 敌人 | 几何体 | 规则 |
|---|---|---|
| 锥 TETRA | 四棱锥 | 群冲，1 枪死 |
| 块 CUBE | 立方体 | 慢、硬、4 枪 |
| 晶 OCTA | 八面体 | 远程光球，需要地形视线 |
| 刃 RING | 圆环 | 切向环绕 + 突进 |
| 雷 MINE | 球体 | 贴脸膨胀自爆 |
| 核 CORE | 二十面体 | 三阶段 Boss，召唤锥、环形弹幕 |

- 9 波固定表驱动波次，波间回血 25，Boss 后通关
- HUD：左下血量，右下体力条 + 弹药（弹匣 / 无限备弹），准星、命中标记、波次与分数
- 全程序化：模型、音效都是代码生成，仓库里没有一张贴图、一个音频文件

## 验证

```bash
./build/polybreak.exe --selftest              # 纯逻辑自检，无需窗口
./build/polybreak.exe --sim 300                # 隐藏窗口跑完整局（自动瞄准 + 走位，无敌）
./build/polybreak.exe --sim 40 --mortal --passive   # 站着不动挨打，验证死亡与重开
./build/polybreak.exe --capture --frames 60    # 截一帧到 shot_arena.png
./build/polybreak.exe --capture --menu --frames 20
```

最近一次结果：

- `--selftest`：12 项全过（采样与网格一致、壕沟确实下挖 1.6m、土垄抬升、射线落点误差 0m、树间距 ≥4m、地图同种子一致、出生点合法）
- `--sim 300`：自动瞄准 bot 141.7s 通关，82 杀，无崩溃；`--mortal --passive` 正确进入死亡态并能重开
- `--capture`：1440×810 满帧 144 FPS（`SetTargetFPS(144)`）

## 结构

```
src/game.h        类型、常量、跨模块声明
src/game.c        生命周期、波次导演、每帧顺序、渲染
src/terrain.c     柏林 fBm、壕沟剖面、高度采样、地形射线
src/props.c       树/岩柱合并网格、树干碰撞
src/geom.c        多面体生成 + 顶点色烘焙
src/player.c      地形跟随移动、体力/冲刺、相机
src/enemy.c       敌人类型表、AI、分离、卡住自解
src/combat.c      hitscan、弹匣换弹、敌弹、接触伤害
src/fx.c          碎片、火花、弹道、震屏、飘字
src/hud.c         2D HUD
src/audio.c       程序化音效
src/main.c        窗口、CLI 模式、自检
```

每帧顺序固定在 `game.c:GameUpdate`：玩家 → 武器 → 敌人 → 敌弹 → 接触 → 特效 → 波次。

## 已知限制（v1 有意不做）

- 无跳跃/重力：移动就是高度场跟随，堑壕能走下去也能走上来
- 树木静止（没有风摆），无阴影，无雾
- 无设置菜单、无存档、无手柄
- 平衡只做过 bot 跑通验证，数值在 `src/game.h` 顶部集中可调
- 随机行为用固定种子，地图每次启动完全一致；换种子改 `MAP_SEED`
