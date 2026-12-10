# Speedrun TAS Tools 更新日志

记录 L4D2 速跑 TAS 工具（SourceMod 插件 + VScript）的功能变更与修复。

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
