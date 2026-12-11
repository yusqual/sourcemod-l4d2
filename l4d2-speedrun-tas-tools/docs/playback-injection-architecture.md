# `l4d2-speedrun-tas-tools` 逐帧回放注入管线与 `.STR` v2 架构说明

本文档记录 v3.0.0 重构中基于本机 L4D2 源码（`D:/Code/l4d2_src`）定位的精度根因、逐帧注入管线设计、与 Movement Reader（MR）的机制对比以及 `.STR` v2 二进制格式规范。

---

## 1. L4D2 引擎执行管线与六大精度根因

在 L4D2 服务端，每个玩家 tick 按如下管线执行：

`OnPlayerRunCmd`（SourceMod Pre-Hook）→ `CBasePlayer::PlayerRunCommand` → `CPlayerMove::RunCommand` → `CTerrorGameMovement::ProcessMovement` → `ItemPostFrame` → `OnPlayerRunCmdPost`（SourceMod Post-Hook）。

对照源码逐阶段核验后，旧版 STR（v2.2）回放精度不足的六大核心根因如下：

| # | 根因 | L4D2 源码依据 | 旧版 STR 缺陷 | v3.0.0 重构方案 |
|---|---|---|---|---|
| 1 | **录制视角滞后 1 tick** | `OnPlayerRunCmd` 触发于 `PlayerRunCommand` 之前；此时 `EyeAngles()`（`pl.v_angle`，`baseplayer_shared.cpp:315`）仍是上一 tick 值，直到 `player.cpp:3766` 才拷入 `ucmd->viewangles` | 录制 `GetClientEyeAngles()` | 直接录制 `OnPlayerRunCmd` 参数 `wishangles[0..1]`（`ucmd->viewangles`）；仅在 `STR_BTN_TAKEOVER` 帧于 `OnPlayerRunCmdPost` 用 `GetClientEyeAngles()` 补正 |
| 2 | **回放未覆写 `wishangles`** | `CPlayerMove::SetupMove`（`player_command.cpp:144,178`）将 `ucmd->viewangles` 写入 `mv->m_vecViewAngles`；`WalkMove` / `AirMove` / `LadderMove` / `PlayerMove`（`gamemovement.cpp:5276`、`terrorgamemovement.cpp:884,1035`）全部按 `m_vecViewAngles` 计算加速度方向 | 仅调 `TeleportEntity`（修改 `pl.v_angle` + `fixangle`），未改 `wishangles`（MR 亦未改），导致当帧加速方向错位或受真人鼠标/Bot AI 污染 | 同步覆写 `wishangles[0..2]` + `TeleportEntity(..., targetAngles, ...)`，使运动方向角精确对齐当帧 |
| 3 | **混用异步 `ClientCommand` 按键且漏键** | `MaintainAutoDuckJump`/`Duck`（`cs_gamemovement.cpp:84,914`）、`CheckParameters` 蹲/静步限速（`terrorgamemovement.cpp:446,454`）、`LadderMove`（`gamemovement.cpp:3192`）均同步读取 `mv->m_nButtons` | 真人 `IN_DUCK`/`IN_FORWARD`/`BACK`/`MOVELEFT`/`MOVERIGHT` 仅发 `ClientCommand`（1~N tick 延迟、未入 `buttons`）；漏掉 `IN_SPEED`/`IN_WALK`；`IN_ATTACK2`/`IN_RELOAD` 双路径重触发 | 彻底移除回放期所有 `ClientCommand("+...")` 下发；真人采用 `buttons \|= cleanButtons` 叠加模式，Bot 采用 `buttons = cleanButtons` 严格覆写 |
| 4 | **`origin` 与 `TeleportEntity` 顺序颠倒** | `CBaseEntity::Teleport`（`baseentity.cpp:5039,5092`）用当前 `GetAbsOrigin()` 同步 VPhysics 阴影 `pPhys->SetPosition()` 并触发 `CollisionRulesChanged()`；传 `newPosition` 则打 `EF_NOINTERP` 破坏客户端插值 | 先 `TeleportEntity` 后 `DispatchKeyValueVector("origin", pos)`，导致 VPhysics 阴影恒定滞后 1 帧 | 严格先 `DispatchKeyValueVector("origin", pos)`（`SetAbsOrigin`，不打 `EF_NOINTERP`）再 `TeleportEntity(NULL, ang, vel)`，兼顾平滑插值与 VPhysics 阴影同帧同步 |
| 5 | **物理与输入快照缺失** | `in_main.cpp:990` 半帧 `KeyState` 可产生非 `±450` 移动量；`player_command.cpp:47` 用 `ucmd->random_seed` 决定弹道散布；`DoJump`（`terrorgamemovement.cpp:1927`）依赖 `m_duckUntilOnGround`；`CheckJumpButton`/`UpdateButtonState` 依赖 `m_nOldButtons`/`m_afButtonLast` | 未记录 `wishvel`、`impulse`、`seed` 与蹲伏状态机；首帧/恢复未同步边沿按键；每帧无条件 `SetEntityMoveType(MOVETYPE_WALK)`；爬梯跳过速度；漏播 `IDLE`/`TAKEOVER` | `.STR` v2 完整采集上述字段；首帧/寻帧/恢复时同步边沿按钮与完整蹲伏状态机；常规帧按需修正 `MoveType`；补齐 `STR_BTN_IDLE` / `STR_BTN_TAKEOVER` 回放 |
| 6 | **交互、切枪与边界缺陷** | `CBasePropDoor::Use`（`props.cpp:5441`）显式忽略真人 `IN_USE`，真人开门走 `choose_opendoor`/`choose_closedoor`（`terrorplayer.cpp:11852`）；切枪原生走 `ucmd->weaponselect` → `SelectItem`（`player_command.cpp:357`） | 仅靠 `player_use` + 兜底扫描；切枪缺 CSS 武器与搬运物、未利用 `weapon` 参数；尾帧截断 2 帧（`length - 2`）；`OnPlayTickEnd` 回调后覆盖新加载状态；帧数组句柄泄漏 | 先设 `origin`+`angles` 再于真人 `IN_USE` 上升沿发 `choose_opendoor`/`choose_closedoor`，配合 `door_open`/`door_close` 防重触发与旋转门定点裁剪兜底；扩展 37 项武器表并走原生 `weapon` 参数+Bot 防抢枪；完整播放 `0..length-1`；先复位状态再触发 `OnPlayTickEnd` |

---

## 2. 单 Tick 注入时序管线

```mermaid
flowchart TD
    A["OnPlayerRunCmd(11 params)<br/>采样原始 buttons (IN_ATTACK 补声 / IN_ZOOM 自由视角)<br/>执行上一 tick 遗留的旋转门兜底扫描"] --> B{"首帧 / 寻帧 / 暂停恢复 /<br/>多人同步解武装?"}
    B -- "是" --> C["SyncPlaybackPhysicsState<br/>同步 m_nOldButtons & m_afButtonLast<br/>同步 FL_DUCKING / m_bDucked / m_bDucking /<br/>m_duckUntilOnGround / m_nDuckTimeMsecs / m_vecViewOffset<br/>恢复合法 MoveType"]
    B -- "否" --> D["仅在 MOVETYPE_NONE 或<br/>爬梯残留时修正 MoveType"]
    C --> E["1. 先设置坐标<br/>ExPlay=1 或同步首帧: DispatchKeyValueVector('origin', pos)"]
    D --> E
    E --> F["2. 再同步速度、视角与 VPhysics 阴影<br/>TeleportEntity(NULL, applyAngles, applyVel)"]
    F --> G["3. 同步覆写 CUserCmd<br/>- wishangles = targetAngles (非自由视角/仅速度模式)<br/>- wishvel[0..2] = frameWishVel[0..2]<br/>- buttons: 真人 |= cleanButtons / Bot = cleanButtons<br/>- impulse / seed / weapon (ucmd->weaponselect)"]
    G --> H["4. 同帧特殊交互 (origin & EyeAngles 已就绪)<br/>- IN_USE 上升沿: 缓存兜底视线 + 真人 choose_opendoor/closedoor<br/>- STR_BTN_IDLE / STR_BTN_TAKEOVER -> ST_Idle()"]
    H --> I["5. 推进帧指针并触发 OnPlayTick (Forward + VScript)<br/>脚本在此 SnapEyeAngles 可精准覆写开火视角且不偏移动方向"]
    I --> J["6. 播完 0..length-1 后先复位状态再触发 OnPlayTickEnd<br/>返回 Plugin_Changed -> 引擎执行 PlayerRunCommand"]
    J --> K["CPlayerMove::RunCommand<br/>m_afButtonForced 合并 -> SelectItem -> UpdateButtonState<br/>-> SetupMove (m_vecViewAngles=wishangles) -> ProcessMovement -> ItemPostFrame"]
```

---

## 3. 与 Movement Reader（MR）机制对比

| 维度 | Movement Reader（MR） | `l4d2-speedrun-tas-tools` v3.0.0 |
|---|---|---|
| 文件格式 | 文本行（`:` / `,` 分隔字符串，运行时每帧 `ExplodeString`） | 二进制 `.STR` v2（16 字节校验头 + 20-cell 定长记录，零字符串解析开销） |
| 视角采集 | 录制 `angles`（`wishangles`）+ `OnPlayerRunCmdPost` 补正 TakeOver | 一致：录制 `wishangles[0..1]` + `OnPlayerRunCmdPost` 补正 TakeOver |
| 移动方向 `wishangles` | 仅 `TeleportEntity` 改 `pl.v_angle`，未覆写 `wishangles` | **同时覆写 `wishangles[0..2]`**，运动方向 0 tick 滞后且可与瞄准视角解耦 |
| `wishvel` 精度 | 仅按 `WASD` 按键粗略重建 `±450` | 直接录制并回放原始 `wishvel[0..2]`（保留半帧 `KeyState` 精度并清除 Bot `upmove`） |
| `impulse` / `random_seed` | 未录制与回放 | 完整录制与注入，保证武器弹道散布一致 |
| 蹲伏状态机同步 | 仅在 Goto 寻帧时处理部分标志 | 起播/寻帧/恢复统一同步 `m_nOldButtons`、`m_afButtonLast`、`FL_DUCKING`、`m_bDucked`、`m_bDucking`、`m_duckUntilOnGround`、`m_nDuckTimeMsecs`、`m_vecViewOffset` |
| 按键模式 | 真人叠加 `buttons \|= mask`（可选 `AllowHostInputs` 发 `ServerCommand`） | 零异步命令；真人 `buttons \|= cleanButtons`（兼容手动推/射与 `m_afButtonForced`），Bot `buttons = cleanButtons` |
| 切枪与 Bot 防抢枪 | 仅 `FakeClientCommand("use ...")`，缺 CSS 武器与搬运物 | 37 项物品表；优先走原生 `weapon`（`ucmd->weaponselect`）+ Bot 清除 AI 切枪并锁定槽位 |
| 旋转门处理 | `choose_opendoor` + `choose_closedoor`（未处理旋转后隐身门） | 真人 `IN_USE` 上升沿 `choose_opendoor`/`choose_closedoor` + `door_open`/`door_close` 防重触发 + 旋转门定点裁剪兜底 |
| 外部脚本自由视角 | `AllowFreeAngle` 全局开关或帧标记 | 支持逐客户端同步 `str_trigger_freeangle`（`ST_STR_SetFreeAngle`），释放 `pl.v_angle` 同时保持 `wishangles` 路线不偏移 |

---

## 4. `.STR` v2 二进制格式规范

`.STR` v2 为小端序（Little-Endian）二进制格式，**不向后兼容 v1**；加载器会对文件头魔数、版本号、单帧长度与总字节数执行严格校验。

### 4.1 16 字节文件头

| 字节偏移 | 大小 | 类型 | 含义 | 期望值 |
|---|---|---|---|---|
| `0x00` | 4 B | `int32` | 魔数 `STR_FILE_MAGIC` | `0x32525453`（ASCII `"STR2"`） |
| `0x04` | 4 B | `int32` | 格式版本 `STR_FILE_VERSION` | `2` |
| `0x08` | 4 B | `int32` | 单帧 cell 数 `FRAME_Length` | `20` |
| `0x0C` | 4 B | `int32` | 总帧数 `frameCount` | `> 0`（文件总字节数 `>= 16 + frameCount * 80`） |

### 4.2 单帧数据布局（20 cell = 80 字节/帧）

| 索引 | 枚举名 | 类型 | 说明 |
|---|---|---|---|
| `0` | `FRAME_Buttons` | `int32` | 引擎 `IN_*` 按键位掩码 + 高位自定义事件位（见 4.3） |
| `1` | `FRAME_Impulse` | `int32` | `ucmd->impulse` |
| `2..4` | `FRAME_PosX/Y/Z` | `float32[3]` | `GetClientAbsOrigin` 世界坐标 |
| `5..6` | `FRAME_AngX/Y` | `float32[2]` | 当帧 `wishangles[0..1]`（Pitch / Yaw）；TakeOver 帧以 `GetClientEyeAngles` 补正 |
| `7..9` | `FRAME_VelX/Y/Z` | `float32[3]` | `m_vecAbsVelocity` 绝对速度向量 |
| `10..12` | `FRAME_WishVelX/Y/Z` | `float32[3]` | 原始 `ucmd` 的 `wishvel[0..2]`（forward / side / up） |
| `13` | `FRAME_Seed` | `int32` | `ucmd->random_seed` |
| `14` | `FRAME_Flags` | `int32` | `GetEntityFlags`（含 `FL_ONGROUND`、`FL_DUCKING` 等） |
| `15` | `FRAME_DuckState` | `int32` | L4D2 蹲伏状态机位打包（见 4.3） |
| `16` | `FRAME_DuckTimeMsecs` | `int32` | `m_nDuckTimeMsecs` |
| `17` | `FRAME_MoveType` | `int32` | `GetEntityMoveType`（如 `MOVETYPE_WALK`、`MOVETYPE_LADDER`） |
| `18` | `FRAME_ActiveSlot` | `int32` | 当前激活槽位（`1..5`，`-1` 表示未知） |
| `19` | `FRAME_Weapon` | `int32` | `ucmd->weaponselect` 映射至 `g_Items`（`0..36`，共 37 项） |

### 4.3 位打包常量

- **自定义事件位（复用于 `FRAME_Buttons` 高位，注入引擎前以 `~STR_BTN_CUSTOM_MASK` 剥离）**：
  - `STR_BTN_IDLE` = `1 << 26`（触发 `ST_Idle(client, false)`）
  - `STR_BTN_TAKEOVER` = `1 << 27`（触发 `ST_Idle(client, true)`）
  - `STR_BTN_FREE_ANGLE` = `1 << 28`（该帧跳过 `pl.v_angle` 锁定）
- **蹲伏状态机位（`FRAME_DuckState`）**：
  - `STR_DUCK_DUCKED` = `1 << 0`（`m_bDucked`）
  - `STR_DUCK_DUCKING` = `1 << 1`（`m_bDucking`）
  - `STR_DUCK_UNTIL_ONGROUND` = `1 << 2`（`m_duckUntilOnGround`）
