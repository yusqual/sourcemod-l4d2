# Speedrun TAS Tools 更新日志

记录 L4D2 速跑 TAS 工具（SourceMod 插件 + VScript）的功能变更与修复。

## [3.0.0] - 2026-12-11

### 破坏性变更（Breaking Changes）

- **插件入口与配置文件重命名**：主入口由 `scripting/SpeedrunTastools.sp` 重命名为 `scripting/l4d2_speedrun_tas_tools.sp`（编译产物 `plugins/l4d2_speedrun_tas_tools.smx`），`myinfo.name` 改为 `"l4d2-speedrun-tas-tools"`，`AutoExecConfig` 同步改为 `cfg/sourcemod/l4d2_speedrun_tas_tools.cfg`。部署时请从游戏目录移除旧版 `SpeedrunTastools.smx`。
- **`.STR` 二进制格式升级为 v2（不兼容旧版 v1）**：新增 16 字节文件头（魔数 `"STR2"` + 版本号 `2` + 帧长 `20` + 帧数），每帧由 13 cell 扩展为 20 cell（新增 `impulse`、`wishvel[3]`、`seed`、`DuckState`、`DuckTimeMsecs`）。加载旧版 v1 或损坏文件时明确报错拒绝，避免错读或崩溃。
- **清理废弃遗留文件**：删除未被引用的 `Boundingbox.inc`、`Checkpoints.inc`、`CollisionGroups.inc`、`Offsets.inc`、`Permissions.inc`、`Smooth.inc` 及 `STAPlayer.inc` 中对应的死代码；移除未使用的 `funcommands.games` 加载依赖。

### 核心重构与精度优化

- **修复录制视角恒定滞后 1 tick**：录制改为直接采集 11 参数 `OnPlayerRunCmd` 的 `wishangles[0..1]`（`ucmd->viewangles`），并在 `OnPlayerRunCmdPost` 补记同帧 `STR_BTN_IDLE` / `STR_BTN_TAKEOVER` 且对 TakeOver 帧以 `GetClientEyeAngles` 补正视角。
- **回放同步覆写 `wishangles` 与完整 `CUserCmd`**：同步注入 `wishangles[0..2]`、原始 `wishvel[0..2]`、`impulse`、`seed` 与 `weapon`（`ucmd->weaponselect`），实现 0 tick 移动方向对齐与一致的弹道散布。
- **彻底移除回放期异步 `ClientCommand` 按键下发**：消除 `+duck/+forward/...` 导致的 1~N tick 延迟、卡键与双路径重触发，并补齐 `IN_SPEED`/`IN_WALK`。真人采用 `buttons |= cleanButtons` 叠加模式（允许回放中手推/手射丧尸并兼容 `m_afButtonForced`），Bot 采用 `buttons = cleanButtons` 严格覆写。
- **修正坐标与 `TeleportEntity` 注入顺序**：严格先执行 `DispatchKeyValueVector("origin", pos)` 再执行 `TeleportEntity(NULL, ang, vel)`，兼顾客户端平滑插值与 VPhysics 阴影同帧同步。
- **同步 L4D2 蹲伏状态机与边沿按钮**：在首帧、寻帧、暂停恢复及多人同步解武装首帧时同步 `m_nOldButtons`、`m_afButtonLast`、`FL_DUCKING`、`m_bDucked`、`m_bDucking`、`m_duckUntilOnGround`、`m_nDuckTimeMsecs` 与 `m_vecViewOffset`；移除常规帧每 tick 盲目 `SetEntityMoveType(MOVETYPE_WALK)`；补齐 `STR_BTN_IDLE` / `STR_BTN_TAKEOVER` 回放。
- **优化开门、切枪与全帧播放**：
  - 真人 `IN_USE` 上升沿在更新坐标与视角后同步下发 `choose_opendoor`/`choose_closedoor`，并挂钩 `door_open`/`door_close` 协同旋转门定点裁剪兜底防二次开关；
  - `ItemList.inc` 扩展至 37 项（补齐 MP5/SG552/AWP/Scout 与油桶/煤气罐/氧气罐/烟花盒/地精/可乐），优先走原生 `weapon` 参数并阻止 Bot AI 中途抢枪；
  - 移除 `frameinfo_action` 预读与 `length - 2` 尾帧截断，100% 播放 `0..length-1` 全帧。

### 新增功能

- 新增 ConVar `str_explay`（默认 `1`：`1`=ExPlay 逐帧纠偏模式，`0`=仅首帧定位的纯输入模式）及 VScript 封装 `ST_STR_SetExPlay(bEnable)`。
- 新增 VScript 触发器 `str_trigger_freeangle`（格式 `"client;0|1"`）与封装 `ST_STR_SetFreeAngle(hPlayer, bEnable)`，允许外部 Think 脚本按需接管玩家瞄准视角同时保持录像移动方向不偏移。

### Bug 修复与性能优化

- 修复 `Player_CreateFrameArray` 未释放旧 `ArrayList` 导致的句柄泄漏与 `SEG_LoadFromFile` 空目录菜单泄漏。
- 修复 `FinishReplayPlayback` / `ResetPlayerReplaySegment` 在 `OnPlayTickEnd` 之后重置状态导致回调内链式加载下一录像被清空的 Bug。
- 修复 `sm_smoothreplay` 未设置 `SmoothLineTickCount` 导致除零异常，并将 `IN_ZOOM` 自由视角平滑缓冲改为每客户端独立。
- 修复 `Cmd_ReplaySplit` 结束帧边界判断（`frame_end < framecount`）与 `Cmd_RemoveSlot` 空槽位调用 `AcceptEntityInput(-1, "Kill")` 报错。
- 修复 `Player_ResetAllReplayState` 无条件清空全局 `g_iReplaySyncStartTick` 干扰其他正在同步玩家的问题。
- 缓存 `host_timescale`、`pain_pills_decay_rate`、`sm_showframe` 等 ConVar 句柄；优化 `STR_UpdateDebugDisplay` 在关闭后仅清屏一次（不再每 tick 空跑 `RunScriptCode`）并新增 `[ExPlay]`/`[Input]` 模式标识。
- 全部源码统一 `#pragma newdecls required`、4 空格缩进与中文 Doxygen 函数注释。

### 文档

- 按 Monorepo 规范新建纯使用文档 [USAGE.md](USAGE.md) 与原理架构文档 [docs/playback-injection-architecture.md](docs/playback-injection-architecture.md)，并同步更新 [README.md](README.md) 与 [docs/str-guide.md](docs/str-guide.md)。

## 未发布

### STR 回放

- **修复多人联机播放时动作键失效**：远程真人客户端播放 Replay 时不触发按 E（使用）/ 右键（推击）/ 左键（开火）等问题。原因：动作键此前仅通过 `ClientCommand` 下发到客户端本机执行，对远程联机客户端不可靠；现改为同时合并进服务端 `buttons` 掩码，由服务端判定并同步（门交互/推击/开火均为服务端逻辑）。MR 兼容模式与非 MR 模式均已修复。
- **修复播放时真人客户端开火无声**：服务端掩码注入的开火，开火者本人的客户端未预测该次开火、本地不播放枪声（L4D2 中本人枪声依赖客户端预测播放）。现通过 `weapon_fire` 事件对回放中的真人客户端用 `playgamesound` 补播枪声，武器→音效映射与 MR 1.3.12 一致（已对照游戏文件验证），并补充 MR 缺失的 CSS 系列武器（MP5/SG552/AWP/Scout，取自各武器脚本 SoundData）；霰弹枪跳过补播（服务端枪声可达本人，补播会双声，同 MR 1.3.13）。
- **移除真人客户端 `+attack` ClientCommand 双路径**：开火仅走服务端掩码合并（同 MR），消除该路径引入的问题：帧数据释放攻击后客户端闩住的 `+attack` 经 usercmd 反馈回路多打"尾巴弹"；客户端预测开火 tick 与服务端错位导致本人枪声忽有忽无；暂停落在开火帧时 `-attack` 发不出去，导致暂停期间持续开火。
- **修复移动中 use（开门/拾取）失效**：真人客户端掩码路径的 IN_USE 误用了 fake client ClientCommand 路径的"下一帧"（`ibuttonsEx`）时序约定——该提前 1 tick 是为补偿 ClientCommand 的"本机输入状态 → 下一帧 usercmd"管道延迟，掩码路径没有该延迟，导致 use 判定比录像因果早一帧：站立时前后帧位置相同不受影响；移动中（边走边按 E 开门）判定位置落后约一个身位（220u/s ≈ 7 单位/帧），恰在可用范围边缘按下时 `FindUseEntity` 落空、门无反应（主机实测 100% 复现）。现改为与攻击键同帧注入，与录制因果一致；fake client 路径保持不变。连跳时门交互的概率性失败为另一物理重现误差问题，分析记录于 `docs/TODO.md` §2.3。
- **修复连跳播放时门交互概率性失败（use 触发沿兜底扫描 + 定点裁剪）**：调查发现两个独立成因。其一为 use 判定瞬间的物理重现误差（播放移动为物理重现，连跳时与录制偏差放大）；其二为**引擎层行为：prop_door_rotating 门板转动过（被开关过）之后对通用射线检测隐身**——引擎自身 use 扫描与 `TR_TraceRay*` 均不再命中门板（实测通用 trace 穿过门板打到后方墙体），但门碰撞体仍在原位（`TR_ClipRayToEntityEx` 定点裁剪可命中），播放时因此穿门而过、门无反应。现于 use 触发沿缓存录制位置的眼睛坐标与视角，下一 tick 引擎判定未命中门时**枚举附近旋转门并逐个定点裁剪**，命中最近门（≤200 且未被墙遮挡）直接开/关；事件命中门时跳过兜底防二次开关门，tick 新鲜度校验丢弃跨会话遗留 pending。fake/真人客户端统一生效。详见 `docs/TODO.md` §2.3。

### 其他

- **新增 `sm_printspawn` 与自动生还者坐标输出**：地图加载完成后（`OnMapStart` + 1s 延迟，生还者未生成时自动重试，最多 10 次）将所有生还者（含 Bot）的坐标与朝向输出到服务器控制台；`sm_printspawn` 可随时手动输出。用于章节过渡后记录出生点，配合 `l4d2_transition_offset` 插件的过渡偏移量做路线规划与物资坐标换算。

### 文档

- `str-guide.md` 补充按键注入方式说明（掩码合并与 `ClientCommand` 的适用场景）。
- 新增 `docs/TODO.md`：记录"播放开火无弹道/弹痕"问题的调查结论（根因为特效 TE 接收者过滤器的预测规则剔除了开火者本人，MR 1.3.12 遗留 TODO）与两个修复方案（推荐 TE 钩子重发），及其他已知限制。

## 2026-09

### 新增

- STR 回放新增 **MR 形式播放方式**（`str_replay_stuck_repro`，默认开启）：采用类似 MR 的物理还原方式（origin → velocity → angles、按键掩码合并、不强制恢复 MOVETYPE_WALK），复现斜坡蹲起卡住状态。
- `NoDrawBrush` 增加 PluginInfo。
- `SpawnWeaponEx` 支持生成掉落武器实体。

## 2026-08

### 新增

- 添加**天空盒绘制**功能。
- 使用 VScript 绘制线条，支持墙面与地板绘制；墙面横线绘制改为**网格线**。
- 新增 `nodraw_brush` 功能。

### 移除

- 移除早期临时射线方案代码与冗余文件。

## 2026-07

### 新增

- `str_extensions.nut` 新增 `SpawnWeaponEx` 武器生成函数（含上膛弹数/备弹/升级参数），并补充文档（str-guide §6.2.2）。
- 新增 `ST_STR_SwitchSlot`（切换玩家武器槽位 1-5）与 `ST_TriggerTeleport` 回调方式触发。

### 文档

- 文档统一更新：Hexo frontmatter、代码块类型统一为 CPP。

## 2026-06

### 新增

- STR 添加 **VScript 钩子函数**：`OnPlayTick`（含帧号与文件名参数）、`OnRecordTick`、`OnPlayTickEnd`，VScript 侧可按 tick 感知录制/播放进度。

## 2026-05

### 重构

- 主插件由单文件拆分为模块结构：`STAPlayer`（玩家状态）、`ReplayRecording`（录制）、`ReplayPlayback`（播放+平滑插值）、`ReplayFileIO`（文件读写）、`ReplayCommands`（命令+菜单+轨迹绘制），`.STR` 文件格式保持兼容。
- 修复重构引入的问题：
  1. 播放后"跳转到结尾"不设置玩家位置信息；
  2. 播放中使用自由视角后不自动恢复原始倍速；
  3. tick/时间 HUD 显示异常。

### 新增

- 添加 VScript ConVar 设置接口、调试菜单，封装 Squirrel 脚本函数（`str_commands.nut`：`ST_STR` / `ST_STRSave` 等）。
- 新增 MR 菜单。
- 新增 **Debug HUD**（VScript HUD 显示按键/帧号/速度等）。

### 修复

- **多人联机同步**：多名玩家统一起始 tick 开始播放。
- **爬梯问题**（系列修复）：FakeClient 无法吸附爬梯（`InjectPlaybackButtons` 对爬梯帧下发 ClientCommand、设置 wishvel 方向向量加速引擎识别爬梯意图）；视角朝上异常；爬梯导致的速度异常；爬梯动作异常。
- 修复转为录制时按键卡住问题；接管后下一 tick 加载/播放卡在 0 tick 暂停状态；闲置接管帧加载播放 STR 被 block 的问题。
- `OnMapStart` 中为每槽位重新排队 `ResetButton`：修复地图过渡后 `+attack` 等按键卡死（跨地图 RequestFrame 回调丢失）。
- 修复过关状态未重置 bug。
- 代码缩进统一：制表符 → 4 空格。

## 2026-02

### 新增

- 新增**仅设置速度**模式（`str_onlysetvel`）：回放时不设置坐标和视角。

### 修复

- 修复爬梯导致的速度异常与爬梯动作问题。

## 历史版本（2019 - 2023，迁自旧 `changelog.txt`）

- **2023/01/08**：新增开关控制倒地状态下是否继续播放 Replay（默认关闭）。
- **2021/08/08**：移除电击器 Trick 的内置坐标映射计算，改为通过脚本或 `info_landmark` 计算并设置 `str_posmap_x` / `str_posmap_y` / `str_posmap_z`。
- **2021/06/12**：新增电击器 Trick 调试功能（`str_deftrick`）。
- **2021/03/28**：新增分离已有 Replay 文件功能（`sm_replay_split`）。
- **2021/03/27**：取消播放 Replay 时的闲置，修复转录制无故闲置问题。
- **2021/01/01**：修复按键信息延迟位置信息 1 tick 及由此引发的落地无声问题；新增播放状态立即转为录制特性。
- **2020/05/04**：支持录制与播放闲置/接管动作；新增 `sm_replay_idle_anytime`；新增 `OnRecordTick` / `OnPlayTick` 钩子。
- **2020/04/14**：修改闲置逻辑使闲置期间继续播放 Replay；优化轨迹曲线绘制算法。
- **2020/04/02**：修复爬梯无速度、意外停止按键滞留、停止绘制轨迹报错、过关保存空文件等问题；精简多人模式。
- **2019/10 - 2019/12**：早期录制/回放、线性平滑、轨迹绘制与从 `StopFrame` 转继续录制等功能演进。
