---
title: "L4D2 STR说明文档"
date: 2026-12-11 16:30:00
tags: l4d2
categories: "其他"
permalink: "games/str_guide.html"
---

# STR (Speedrun TAS Tools) 使用文档

**版本**: 3.0.0  
**说明**: 为 L4D2 速通提供高精度逐帧录制/回放/调试功能的 TAS 工具集，包含 SourceMod 插件 (`l4d2_speedrun_tas_tools.sp`) 和 VScript 封装 (`str_commands.nut`)。

> 快速命令/ConVar/脚本速查请见 [../USAGE.md](../USAGE.md)；逐帧回放注入原理与 `.STR` v2 规范请见 [playback-injection-architecture.md](playback-injection-architecture.md)。

---

## 目录

1. [概述](#1-概述)
2. [安装与文件结构](#2-安装与文件结构)
3. [控制台命令](#3-控制台命令)
4. [ConVar 配置项](#4-convar-配置项)
5. [菜单系统](#5-菜单系统)
6. [VScript API](#6-vscript-api)
7. [STR 文件格式（v2）](#7-str-文件格式v2)
8. [Debug 显示](#8-debug-显示)
9. [VScript Forwards](#9-vscript-forwards)
10. [使用流程](#10-使用流程)
11. [注意事项](#11-注意事项)

---

## 1. 概述

STR 提供录制玩家逐帧输入和物理状态快照、高精度回放以及实时调试显示的功能：

- **SourceMod 插件** (`l4d2_speedrun_tas_tools.sp`) — 基于完整 11 参数 `OnPlayerRunCmd` / `OnPlayerRunCmdPost` 的录制、回放、`.STR` v2 文件 IO、菜单与轨迹绘制核心逻辑
- **VScript 封装** (`str_commands.nut`) — 通过 `Convars.SetValue()` 同步调用 SourceMod 插件各项功能，无 `SendToConsole` 的一帧延迟

---

## 2. 安装与文件结构

```text
left4dead2/
├── cfg/sourcemod/
│   └── l4d2_speedrun_tas_tools.cfg          ← 首次运行自动生成的 ConVar 配置
├── scripts/vscripts/
│   ├── str_commands.nut                     ← STR 同步控制 VScript 封装
│   └── str_extensions.nut                   ← SpawnWeaponEx / ST_TriggerTeleport 扩展工具
└── addons/sourcemod/
    ├── plugins/
    │   └── l4d2_speedrun_tas_tools.smx      ← 编译后的 STR 插件（请移除旧版 SpeedrunTastools.smx）
    ├── gamedata/
    │   └── st_signs.txt                     ← TakeOverBot / GoAwayFromKeyboard 签名
    └── data/Speedrun Tas Tools/
        └── Replays/
            └── <地图名>/
                └── <文件名>.STR             ← .STR v2 二进制录像文件
```

在对应地图脚本中 `IncludeScript("str_commands")` 即可引入 VScript 封装。

---

## 3. 控制台命令

### 3.1 菜单

| 命令 | 说明 |
|---|---|
| `sm_str` | 打开 STR 主菜单（聊天框可用 `!str` / `/str`） |

### 3.2 录制与回放

| 命令 | 参数 | 说明 |
|---|---|---|
| `sm_replayrecord` | `<client索引>` | 开始录制指定玩家 |
| `sm_replay_continue` | `<client索引>` | 从 `StartFrame` 开始/继续同步回放 |
| `sm_replay_pause` | `<client索引>` | 暂停回放 |
| `sm_replay_unpause` | `<client索引>` | 取消暂停并恢复回放 |
| `sm_resetreplay` | `<client索引>` | 重置/停止 Replay |

### 3.3 文件操作

| 命令 | 参数 | 说明 |
|---|---|---|
| `sm_replaysave` | `<client索引>` | 保存当前录制为 `.STR` v2 文件 |
| `sm_loadfile` | `<client索引> <文件名>` | 加载当前地图目录下的 `.STR` v2 文件 |
| `sm_replay_split` | `<client索引> <起始帧> <结束帧>` | 截取闭区间 `[起始帧, 结束帧]` 保存为 `_Splited.STR`（要求 `0 <= 起始帧 <= 结束帧 < 总帧数`） |

### 3.4 帧与物品栏参数

| 命令 | 参数 | 说明 |
|---|---|---|
| `sm_startframe` | `<client索引> <帧号>` | 设置回放起始帧 |
| `sm_endframe` | `<client索引> <帧号>` | 设置线性平滑结束帧 |
| `sm_stopframe` | `<client索引> <帧号>` | 设置回放自动停止帧（配合 `sm_replaytorecord 1` 可自动转录制） |
| `sm_removeslot` | `<client索引> <slot 1-5>` | 安全移除指定物品栏槽位武器 |

### 3.5 轨迹绘制

| 命令 | 参数 | 说明 |
|---|---|---|
| `sm_replaydrawtrace` | `<client索引>` | 绘制绿色 Replay 轨迹线 |
| `sm_replaydrawtrace_posmap` | `<client索引>` | 按 `str_posmap_x/y/z` 偏移绘制红色轨迹线 |
| `sm_replaydrawtraceclose` | `<client索引>` | 清除已绘制轨迹 |

### 3.6 其他

| 命令 | 参数 | 说明 |
|---|---|---|
| `sm_smoothreplay` | `<client索引>` | 线性平滑过渡并进入范围自动续播 |
| `sm_printspawn` | — | 手动输出所有生还者（含 Bot）坐标与朝向到服务器控制台 |
| `sm_test` | `<client1> <client2>` | 在两客户端当前位置间绘制蓝色调试线段 |

**生还者坐标自动输出**：地图加载完成后（`OnMapStart` + `str_survivorpos_first_delay` 秒）自动在服务器控制台输出全部生还者坐标与朝向；若名单尚未集齐则按 `str_survivorpos_retry_delay` 间隔重试，最多 `str_survivorpos_retry_max` 次。输出格式：

```text
[STR] 地图名 | 玩家名 | pos x y z | ang pitch yaw roll
```

---

## 4. ConVar 配置项

**配置文件**：插件通过 `AutoExecConfig` 在首次运行时生成 `cfg/sourcemod/l4d2_speedrun_tas_tools.cfg`，每次换图自动执行，也可在控制台实时修改。

### 4.1 行为开关

| ConVar | 默认值 | 说明 |
|---|---|---|
| `str_explay` | `1` | `1` = 逐帧同步坐标与速度纠偏（ExPlay 模式）；`0` = 仅首帧定位的纯输入模式 |
| `str_onlysetvel` | `0` | 仅应用速度，不覆写坐标和视角 |
| `sm_replaytorecord` | `0` | 到达 `StopFrame` 后自动转入录制模式 |
| `sm_replay_incapacitated` | `0` | 倒地状态是否允许继续回放 |
| `sm_replay_idle_anytime` | `0` | 无其他真人时是否允许闲置 |
| `sm_showframe` | `0` | 回放时在屏幕中心显示帧数与时间 |
| `sm_replaydebug` | `0` | 轨迹绘制全局透视开关 |

### 4.2 坐标映射

| ConVar | 默认值 | 说明 |
|---|---|---|
| `str_posmap_x` | `0.0` | 轨迹坐标映射 X 分量 |
| `str_posmap_y` | `0.0` | 轨迹坐标映射 Y 分量 |
| `str_posmap_z` | `0.0` | 轨迹坐标映射 Z 分量 |

### 4.3 VScript 触发器（自动归零）

以下 ConVar 主要供 VScript 同步调用，触发后立即归零：

| ConVar | 格式 | 说明 |
|---|---|---|
| `str_trigger_play` | `client索引` | 触发回放 |
| `str_trigger_record` | `client索引` | 触发录制 |
| `str_trigger_reset` | `client索引` | 触发重置 |
| `str_trigger_save` | `client索引` | 触发保存 |
| `str_trigger_pause` | `client索引` | 触发暂停 |
| `str_trigger_unpause` | `client索引` | 触发取消暂停 |
| `str_trigger_load` | `client;文件名` | 触发加载文件 |
| `str_trigger_switchslot` | `client;slot` | 触发切换武器槽位（`slot`: 1-5） |
| `str_trigger_freeangle` | `client;0\|1` | 开关外部脚本自由视角覆盖（释放 `pl.v_angle` 但保持 `wishangles` 路线不偏移） |

### 4.4 生还者坐标输出

| ConVar | 默认值 | 说明 |
|---|---|---|
| `str_survivorpos_first_delay` | `0.033` | `OnMapStart` 后首次输出生还者坐标的延迟（秒，最小 0.001） |
| `str_survivorpos_retry_delay` | `0.033` | 生还者名单未集齐时的重试间隔（秒，最小 0.001） |
| `str_survivorpos_retry_max` | `50` | 最大重试次数 |

---

## 5. 菜单系统

输入 `sm_str`（或聊天框 `!str` / `/str`）打开主菜单。

### 5.1 Debug 子菜单

Debug 子菜单通过 VScript HUD 在屏幕中央右侧实时显示：

```text
[玩家名]    [ExPlay] 帧:123/456  F: 130  VEL:   250  [513] +fwd +mright
```

- `[ExPlay]` / `[Input]`：当前 `str_explay` 模式标识
- `帧`：当前帧 / 总帧数（回放中）或 `-`（非回放）
- `F`：`m_fFlags`
- `VEL`：`m_vecAbsVelocity` 速度模长
- `[bitmask] +btn...`：按键位掩码及按键名称

关闭全部目标后仅清屏一次，不再每 tick 调用 VScript。

### 5.2 随机路线控制（可选联动插件）

服务器同时加载 `l4d2_route_control.smx` 时，`sm_str` 主菜单自动显示“随机路线控制(Route)”入口；未加载时自动隐藏。完整文档请见 [l4d2-route-control/docs/guide.md](../../l4d2-route-control/docs/guide.md)。

---

## 6. VScript API

### 6.1 `str_commands.nut`

```CPP
IncludeScript("str_commands");

// 核心控制（hPlayer 为 null 时默认取主机）
ST_STR(hPlayer, 0);                 // 开始录制
ST_STR(hPlayer, 1);                 // 开始播放
ST_STR(hPlayer, 2);                 // 重置/停止
ST_STRStop(hPlayer);                // 停止指定玩家；传 null 停止全部玩家
ST_STR_Save(hPlayer);               // 保存录制
ST_STR_Pause(hPlayer);              // 暂停回放
ST_STR_UnPause(hPlayer);            // 取消暂停
ST_STR_LoadFile(hPlayer, "B2.STR"); // 加载文件
ST_STR_SwitchSlot(hPlayer, 1);      // 切换武器槽位 1~5
ST_STR_SetFreeAngle(hPlayer, true); // 开启/关闭外部脚本自由视角覆盖

// ConVar 快捷设置
ST_STR_SetExPlay(true);             // true = ExPlay 模式，false = 纯输入模式
ST_STR_SetPlayToRecord(true);       // StopFrame 转录制
ST_STR_SetOnlySetVel(true);         // 仅速度模式
ST_STR_SetShowFrame(true);          // 屏幕中心显示帧数
ST_STR_SetReplayDebug(true);        // 轨迹全局透视
ST_STR_SetPlayWhenIncapped(true);   // 倒地继续回放
ST_STR_SetPosMap(x, y, z);          // 轨迹坐标偏移映射
```

### 6.2 `str_extensions.nut`

```CPP
IncludeScript("str_extensions");

// 生成带自定义弹匣/备弹/升级的武器实体
SpawnWeaponEx("weapon_rifle_ak47", Vector(0, 0, 0), null, 30, 90, 4);

// 闲置玩家 -> trigger 传送 -> 接管后执行回调
ST_TriggerTeleport(hPlayer, Vector(1000, 2000, 100), function(hPlayer, fElapsedSec) {
    ST_STR_LoadFile(hPlayer, "next.STR");
    ST_STR(hPlayer, 1);
});
```

---

## 7. STR 文件格式（v2）

### 7.1 存储位置

```text
addons/sourcemod/data/Speedrun Tas Tools/Replays/<地图名>/<文件名>.STR
```

### 7.2 `.STR` v2 结构摘要

`.STR` v2 采用 **16 字节文件头**（魔数 `"STR2"` + 版本 `2` + 帧长 `20` + 帧数）加 **20 cell（80 字节）/ 帧** 的定长二进制布局，**不兼容旧版 v1**。每帧完整记录：

- `FRAME_Buttons`（含 `STR_BTN_IDLE` / `STR_BTN_TAKEOVER` / `STR_BTN_FREE_ANGLE` 高位标志）、`FRAME_Impulse`
- `FRAME_PosX/Y/Z`、`FRAME_AngX/Y`（当帧 `wishangles`）、`FRAME_VelX/Y/Z`（`m_vecAbsVelocity`）
- `FRAME_WishVelX/Y/Z`、`FRAME_Seed`（`ucmd->random_seed`）
- `FRAME_Flags`、`FRAME_DuckState`（`m_bDucked`/`m_bDucking`/`m_duckUntilOnGround`）、`FRAME_DuckTimeMsecs`
- `FRAME_MoveType`、`FRAME_ActiveSlot`、`FRAME_Weapon`（支持 37 种武器及搬运物）

完整字节布局见 [playback-injection-architecture.md](playback-injection-architecture.md#4-str-v2-二进制格式规范)。

---

## 8. Debug 显示

- 通过主菜单 **调试(Debug)** 开启自身或在线 Bot 的实时监控；
- 使用 VScript HUD 槽位 `HUD_MID_BOX`，`!restart` 后在 `round_start` 自动重建；
- 关闭显示后自动清屏一次并停止每 tick VScript 调用。

---

## 9. VScript Forwards

插件暴露三个全局 Forward 与同名实体 VScript 回调：

```CPP
forward void OnPlayTick(int client, int frame, const char[] filename);
forward void OnRecordTick(int client, int frame);
forward void OnPlayTickEnd(int client, const char[] filename);
```

- `OnPlayTick` 在当帧坐标、视角与 `CUserCmd` 均已就绪后触发：脚本可在此调用 `SnapEyeAngles` 覆写开火瞄准视角而不偏移移动方向（`wishangles` 保持按录像执行）。
- `OnPlayTickEnd` 在插件完成状态复位之后触发：支持直接在回调内链式调用 `ST_STR_LoadFile` + `ST_STR(hPlayer, 1)` 无缝衔接下一段录像。

---

## 10. 使用流程

### 10.1 录制

1. 执行 `!str` → 选择 **开始Replay**
2. 执行速跑动作（可随时选择 **暂停** 步进回看或接续录制）
3. 选择 **保存Replay**（自动保存为 `.STR` v2 文件）

### 10.2 回放

1. 执行 `!str` → 选择 **加载Replay** 选中文件（或使用 `sm_loadfile` / `ST_STR_LoadFile`）
2. 可选：设置 `str_explay 1`（ExPlay）或 `str_explay 0`（纯输入验证），按需设置 `sm_startframe` / `sm_stopframe`
3. 选择 **播放Replay** → **继续**（或 `sm_replay_continue` / `ST_STR(hPlayer, 1)`）

---

## 11. 注意事项

1. **升级清理与格式版本**：升级至 v3.0.0 时请删除旧版 `SpeedrunTastools.smx`；旧版 v1 `.STR` 文件不可直接加载，需使用 v3.0.0 重新录制。
2. **纯 `CUserCmd` 注入与按键叠加**：v3.0.0 回放期不再发送任何异步 `+duck/+forward/+attack/+use` `ClientCommand`，彻底消除卡键与尾巴弹。真人采用 `buttons |= cleanButtons` 叠加模式，支持回放中手动推击/开火及外部脚本 `m_afButtonForced`；Bot 采用严格覆写模式并自动阻止 AI 抢枪。
3. **旋转门交互**：真人 `IN_USE` 上升沿同步触发 `choose_opendoor`/`choose_closedoor`，并配合 `door_open`/`door_close` 防重触发与旋转门定点裁剪兜底扫描，高速连跳中开关已转动旋转门与安全屋门均稳定生效。
4. **开火枪声补偿**：真人掩码注入开火时由 `weapon_fire` 事件按武器脚本补播本地枪声（含 CSS 武器；霰弹枪跳过防双声），且最后一帧开火亦能正常补播。
5. **外部自由视角**：按住 `IN_ZOOM` 可临时自由观察并在松开后 10 tick 平滑回正；若由外部 Think 脚本动态接管瞄准，推荐使用 `ST_STR_SetFreeAngle(hPlayer, true)`。
