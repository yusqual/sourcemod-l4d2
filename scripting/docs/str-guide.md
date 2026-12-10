---
title: "L4D2 STR说明文档"
date: 2026-07-06 14:00:01
tags: l4d2
categories: "其他"
permalink: "games/str_guide.html"
---

# STR (Speedrun TAS Tools) 使用文档

**版本**: 2.2  
**说明**: 为 L4D2 速通提供录制/回放/调试功能的 TAS 工具集，包含 SourceMod 插件 (`SpeedrunTastools.sp`) 和 VScript 封装 (`str_commands.nut`)。

---

## 目录

1. [概述](#1-概述)
2. [安装与文件结构](#2-安装与文件结构)
3. [控制台命令](#3-控制台命令)
4. [ConVar 配置项](#4-convars-配置项)
5. [菜单系统](#5-菜单系统)
6. [VScript API](#6-vscript-api)
7. [STR 文件格式](#7-str-文件格式)
8. [Debug 显示](#8-debug-显示)
9. [VScript Forwards](#9-vscript-forwards)
10. [使用流程](#10-使用流程)
11. [注意事项](#11-注意事项)

---

## 1. 概述

STR 提供录制玩家逐帧输入和移动数据、回放录制内容、以及实时调试显示的功能。

- **SourceMod 插件** (`SpeedrunTastools.sp`) — 录制、回放、文件 IO、菜单、轨迹绘制等核心逻辑
- **VScript 封装** (`str_commands.nut`) — 通过 `Convars.SetValue()` 同步调用 SourceMod 插件的各项功能，无 `SendToConsole` 的一帧延迟

所有函数使用 `Convars.SetValue()` → `HookConVarChange` 机制，SourceMod 侧在当前帧同步执行回调。

---

## 2. 安装与文件结构

```
addons/sourcemod/
├── plugins/
│   └── SpeedrunTastools.smx          ← 编译后的 STR 插件
├── scripting/
│   ├── SpeedrunTastools.sp           ← 插件源码
│   ├── STR/                          ← 模块文件
│   │   ├── STAPlayer.inc             ← 玩家状态管理
│   │   ├── ReplayRecording.inc       ← 录制逻辑
│   │   ├── ReplayPlayback.inc        ← 回放逻辑 + Debug HUD
│   │   ├── ReplayFileIO.inc          ← 文件保存/加载/分割
│   │   ├── ReplayCommands.inc        ← 命令处理 + 菜单
│   │   ├── ReplayFrame.inc           ← 帧数据结构
│   │   ├── Menus.inc                 ← 菜单枚举
│   │   ├── Formats.inc, Vector.inc, Time.inc, ItemList.inc
│   │   └── ...
│   ├── str_commands.nut              ← VScript 封装（放入 scripts/vscripts/）
│   └── compile.exe                   ← 编译器
└── data/
    └── str/                          ← 录制文件存储目录
        └── <地图名>/
            └── <文件名>.STR
```

VScript 端需将 `str_commands.nut` 放入 `scripts/vscripts/` 目录，并在对应 map 脚本中 `IncludeScript("str_commands")` 引入。

---

## 3. 控制台命令

### 3.1 菜单

| 命令 | 说明 |
|------|------|
| `sm_str` | 打开 STR 主菜单 |

### 3.2 录制与回放

| 命令 | 参数 | 说明 |
|------|------|------|
| `sm_replayrecord` | `[client索引]` | 开始录制指定玩家（默认自身） |
| `sm_replay_continue` | `[client索引]` | 继续/开始回放 |
| `sm_replay_pause` | `[client索引]` | 暂停回放 |
| `sm_replay_unpause` | `[client索引]` | 取消暂停 |
| `sm_resetreplay` | `[client索引]` | 重置/停止 Replay |

### 3.3 文件操作

| 命令 | 参数 | 说明 |
|------|------|------|
| `sm_replaysave` | `[client索引]` | 保存录制的 Replay 到文件 |
| `sm_loadfile` | `[client索引] [文件名]` | 加载 .STR 文件 |
| `sm_replay_split` | `[client索引]` | 分割 Replay（从当前帧截断） |

### 3.4 帧与参数

| 命令 | 参数 | 说明 |
|------|------|------|
| `sm_startframe` | `[值]` | 设置回放起始帧 |
| `sm_endframe` | `[值]` | 设置回放结束帧 |
| `sm_stopframe` | `[值]` | 设置回放停止帧（到达后自动停止） |
| `sm_removeslot` | `[slot]` | 移除指定物品栏槽位 |

### 3.5 轨迹绘制

| 命令 | 参数 | 说明 |
|------|------|------|
| `sm_replaydrawtrace` | `[client索引]` | 绘制 Replay 轨迹线 |
| `sm_replaydrawtrace_posmap` | `[client索引] [x] [y] [z]` | 按坐标映射偏移绘制轨迹 |
| `sm_replaydrawtraceclose` | — | 关闭轨迹绘制 |

### 3.6 其他

| 命令 | 参数 | 说明 |
|------|------|------|
| `sm_smoothreplay` | `[client索引]` | 线性平滑回放（从起点平滑过渡到终点） |
| `sm_printspawn` | — | 手动输出所有生还者（含 Bot）的坐标与朝向到服务器控制台 |
| `sm_str_route` | `[pin\|fire] <控制器> <分支>` / `unpin [控制器]` / `openall <控制器>` | 扫描、触发或开局固定当前地图随机路线（无参列出全部检测到的路线控制器与分支） |
| `sm_str_fire` | `<targetname> <input> [param]` | 向任意实体（含非网络化逻辑实体，支持末尾 `*` 通配符）发送任意 Input |
| `sm_test` | — | 调试用测试命令 |

**生还者坐标自动输出**：地图加载完成后（`OnMapStart` + `str_survivorpos_first_delay` 秒），插件会自动将所有生还者的坐标与朝向输出到服务器控制台；若生还者名单尚未集齐（章节过渡后还原的 Bot 生成较慢），会按 `str_survivorpos_retry_delay` 间隔重试，最多 `str_survivorpos_retry_max` 次，重试耗尽仍不齐时输出当前已有名单兜底。等待目标人数优先取过关瞬间（`map_transition` 事件）记录的名单人数（有几人等几人）；无记录时（服务器开局第一张图）退回"等到第一个生还者"。延迟/重试参数可配置，见 [4.4 节](#44-生还者坐标输出)。输出格式：

```
[STR] 地图名 | 玩家名 | pos x y z | ang pitch yaw roll
```

典型用途：章节过渡后记录生还者出生点，配合 `l4d2_transition_offset` 插件的过渡偏移量做路线规划、物资坐标换算与出生位置校验。

---

## 4. ConVar 配置项

**配置文件**：插件通过 `AutoExecConfig` 在首次运行时生成 `cfg/sourcemod/SpeedrunTastools.cfg`，其中包含全部 ConVar，每次换图自动执行。也可在游戏内直接用控制台修改。

### 4.1 行为开关

| ConVar | 默认值 | 说明 |
|--------|--------|------|
| `sm_replaytorecord` | `0` | 回放结束后自动转入录制模式 |
| `str_onlysetvel` | `0` | 仅应用速度，不改变位置和视角 |
| `sm_replay_incapacitated` | `0` | 倒地状态是否允许继续回放 |
| `sm_replay_idle_anytime` | `0` | 无人时是否允许闲置 Bot |
| `sm_showframe` | `0` | 屏幕中心显示帧信息 |
| `sm_replaydebug` | `0` | 全局透视轨迹 Debug 开关 |

### 4.2 坐标映射

| ConVar | 默认值 | 说明 |
|--------|--------|------|
| `str_posmap_x` | `0.0` | 轨迹坐标映射 X 分量 |
| `str_posmap_y` | `0.0` | 轨迹坐标映射 Y 分量 |
| `str_posmap_z` | `0.0` | 轨迹坐标映射 Z 分量 |

### 4.3 VScript 触发器（自动归零）

以下 ConVar 主要用于 VScript 调用，值会在回调处理后自动归零：

| ConVar | 格式 | 说明 |
|--------|------|------|
| `str_trigger_play` | `client索引` | 触发回放 |
| `str_trigger_record` | `client索引` | 触发录制 |
| `str_trigger_reset` | `client索引` | 触发重置 |
| `str_trigger_save` | `client索引` | 触发保存 |
| `str_trigger_pause` | `client索引` | 触发暂停 |
| `str_trigger_unpause` | `client索引` | 触发取消暂停 |
| `str_trigger_load` | `client;文件名` | 触发加载文件 |
| `str_trigger_switchslot` | `client;slot` | 触发切换武器槽位（slot: 1-5）|
| `str_trigger_relay` | `relay名` | 触发指定 targetname 的地图 `logic_relay` |
| `str_trigger_route` | `控制器;分支` / `pin;控制器;分支` / `fire;控制器;分支` / `openall;控制器` / `unpin[;控制器]` | 控制或开局固定当前地图的随机路线分支 |

### 4.4 生还者坐标输出

控制 3.6 节"生还者坐标自动输出"的延迟与重试行为。参数在定时器每次触发时实时读取，游戏内修改后立即生效，无需重载插件。

| ConVar | 默认值 | 说明 |
|--------|--------|------|
| `str_survivorpos_first_delay` | `0.033` | OnMapStart 后首次输出生还者坐标的延迟（秒），最小 0.001 |
| `str_survivorpos_retry_delay` | `0.033` | 生还者尚未生成时的重试间隔（秒），最小 0.001 |
| `str_survivorpos_retry_max` | `50` | 最大重试次数，超过后放弃等待并输出当前已有名单 |

---

## 5. 菜单系统

输入 `!str` 或 `/str` 打开主菜单。

### 5.1 菜单流程

```
主菜单
├── 录制                                  → 开始录制自身
├── 停止/重置                             → 停止录制/回放
├── 继续/播放                             → 开始回放（需先加载文件）
├── 暂停                                  → 暂停回放（播放中显示）
├── 加载文件                              → 输入文件名加载 .STR
├── 保存到文件                            → 保存当前录制为 .STR
├── 起始帧 / 结束帧 / 停止帧              → 设置回放范围
├── sm_replaytorecord: ON/OFF             → 切换回放转录制开关
├── sm_replay_incapacitated: ON/OFF       → 切换倒地继续回放
├── str_onlysetvel: ON/OFF                → 切换仅设置速度
├── 平滑回放                              → 执行线性平滑回放
├── 分离 Replay                           → 从当前帧截断
├── Debug 调试                            → 屏幕 HUD 调试显示
│   ├── [自身]          ON/OFF            → 显示自身调试信息
│   └── [Bot 名称]      ON/OFF            → 显示指定 Bot 调试信息
├── 随机路线控制(Route)                    → 自动解析 BSP 实体图谱，查看/触发/开局固定随机路线
└── 退出菜单
```

### 5.2 Debug 子菜单

Debug 子菜单使用 VScript HUD 在屏幕上实时显示逐帧调试信息：
- **[名称]** — 左对齐，10 字符宽
- **帧** — 当前帧 / 总帧数（回放中）或 `-`（非回放）
- **F** — `m_fFlags`（如 130 表示空中，128 表示爬梯）
- **VEL** — 当前速度大小
- **[bitmask] +btn1 +btn2...** — 按键位掩码及对应按键名

### 5.3 随机路线控制子菜单

L4D2 官图与第三方图的随机路线存在多种实现方式（`logic_director_query → logic_case → point_template`、`logic_director_query → logic_compare → logic_relay`、`logic_auto → logic_case(PickRandom)` 等），单纯枚举 `logic_relay` 既会混入大量无关实体（警报车、音效、过场、游戏模式等），又会漏掉不经过 relay 的随机路线（如 `c5m3_cemetery` 墓园迷宫、`c2m4_barns`、`c2m5_concert`）。

本插件通过 **Valve 文件系统直接解析当前地图 BSP 的 Lump 0 实体 I/O 图谱**（无需外部扩展或手工配置，兼容官图、DLC 与第三方 VPK 地图），精准识别满足以下条件的决策实体：

- 由 `logic_director_query`（`OutAnger`）或 `PickRandom` / `PickRandomShuffle` / `TestRandomChance` 驱动；
- 其分支输出在多跳内触达导航阻挡（`func_nav_blocker` / `func_nav_connection_blocker` / `func_nav_attribute_region`）或门体控制（`prop_door_rotating` / `func_door` / `func_door_rotating`）。

#### 5.3.1 菜单功能与三种操作模式

打开"随机路线控制(Route)"后，会列出当前地图检测到的所有随机路线控制器及各分支目标摘要，选中任意控制器可进入分支菜单：

- **立即触发 + 开局固定（默认）**：立即应用目标分支（若该控制器关联了同组 `point_template`，触发前会自动 `UnblockNav` + `Kill` 清理旧模板阻挡，防止新旧路线叠加），并同时锁定该路线，重开本局后自动生效。
- **仅开局固定（重开生效）**：在 `OnEntityCreated` / `SDKHook_SpawnPost` 阶段抢在 `logic_auto.OnMapSpawn` 之前拦截：
  - 对 `logic_director_query` 驱动的路线：将 `m_nMinRemapVal` 与 `m_nMaxRemapVal` 同时设为目标值且 `m_nNoise = 0`，引擎原生 100% 确定性输出目标分支；
  - 对 `PickRandom` 驱动的 `logic_case` / `logic_versus_random`：将其替换为仅包含固定分支输出的同名实体，引擎抽取时必然命中目标分支。
- **仅立即触发**：仅在当前局触发该分支。
- **清除全部模板阻挡（全开）**：对使用 `point_template` 生成阻挡的控制器（如 `c5m3_cemetery` 的 `case_maze_config`），一键清除所有分支的模板阻挡实体。
- **查看全部 Relay（调试）**：保留原始全量具名 `logic_relay` 扫描入口，供特殊地图手动排查使用。

#### 5.3.2 常见官方图自动识别清单

| 地图 | 自动识别的控制器 | 驱动方式 | 分支说明 |
|------|------------------|----------|----------|
| `c1m1_hotel` | `case_second_floor_fire` | LDQ (`ldq_second_floor`) | 二楼随机火路（4 分支） |
| `c1m3_mall` | `case_path` / `compare_minifinale` | LDQ | 扶梯路径（8 分支）/ 走廊或楼梯间封闭（3 分支） |
| `c2m4_barns` | `randompath_1_case` | LDQ (`randompath_1_query`) | 谷仓随机通道开/封（2 分支） |
| `c2m5_concert` | `stadium_exit_whichside_case` | PickRandom (`logic_auto`) | 音乐会左/右侧直升机撤离路线（2 分支） |
| `c5m1_waterfront` | `case_route` | LDQ (`director_query`) | 三条路线封堵组合（6 分支） |
| `c5m3_cemetery` | `case_maze_config` | LDQ (`ldq_cemetery`) | 墓园迷宫 A/B/C/D 封路（4 分支，支持一键全开） |

#### 5.3.3 命令行与 VScript 用法

控制台测试示例：

```
sm_str_route                         // 列出当前地图所有随机路线控制器与分支
sm_str_route case_maze_config 2      // 立即切换并固定 c5m3 墓园路线 B（重开仍生效）
sm_str_route pin case_path 3         // 仅固定 c1m3 扶梯路线 3（重开后纯净生效）
sm_str_route openall case_maze_config // 清除墓园全部 A/B/C/D 阻挡
sm_str_route unpin                   // 解除全部路线固定
sm_str_fire Path_A_* Kill            // 通用实体 I/O（支持非网络化逻辑实体与末尾 * 通配符）
```

> 另：`scripting/c5m3_cemetery.nut` 保留作为纯 VScript 端（无需 SourceMod 插件）固定 `c5m3_cemetery` 墓园路线的参考脚本。

---

## 6. VScript API

### 6.1 str_commands.nut

#### 6.1.1 引入方式

在 map 脚本中添加：

```CPP
IncludeScript("str_commands");
```

#### 6.1.2 核心操作

```CPP
// 录制 / 播放 / 重置
ST_STR(hPlayer, 0);    // 开始录制
ST_STR(hPlayer, 1);    // 开始播放
ST_STR(hPlayer, 2);    // 重置/停止

// 停止（单个或全部）
ST_STRStop(hPlayer);   // 停止指定玩家；hPlayer 为 null 则停止所有

// 保存
ST_STR_Save(hPlayer);  // 保存录制到文件

// 暂停 / 取消暂停
ST_STR_Pause(hPlayer);
ST_STR_UnPause(hPlayer);

// 加载文件
ST_STR_LoadFile(hPlayer, "文件名");  // 例如: ST_STR_LoadFile(hPlayer, "B2.STR")

// 切换武器槽位
ST_STR_SwitchSlot(hPlayer, 1); // slot 1-5: 主武器/副武器/投掷物/医疗包/药

// 随机路线控制（立即同步执行）
ST_STR_Route("case_maze_config", 2);      // 立即切换并固定分支（支持序号/输出名/Case值/标签子串）
ST_STR_RoutePin("case_path", 3);          // 仅开局固定（重开后纯净生效）
ST_STR_RouteFire("case_route", 1);        // 仅立即触发
ST_STR_RouteOpenAll("case_maze_config");  // 清除全部模板阻挡
ST_STR_RouteUnpin();                      // 解除全部路线固定（传控制器名可单独解除）

// 触发指定 targetname 的单个 logic_relay（同步执行）
ST_STR_Relay("relay_route_1_unblock");
```

#### 6.1.3 ConVar 设置

```CPP
ST_STR_SetPlayToRecord(true);   // 回放结束后自动转入录制
ST_STR_SetOnlySetVel(true);     // 仅应用速度
ST_STR_SetShowFrame(true);      // 屏幕中心显示帧号
ST_STR_SetReplayDebug(true);    // 轨迹全局透视
ST_STR_SetPlayWhenIncapped(true); // 倒地允许回放
ST_STR_SetPosMap(x, y, z);     // 设置坐标映射偏移
```

#### 6.1.4 参数约定

- `hPlayer` — 玩家句柄。为 `null` 时默认取 `PlayerInstanceFromIndex(1)` (主机)
- `sFileName` — 仅文件名，不含路径。如 `"B2.STR"`
- 所有操作在同一帧同步执行，无延迟

#### 6.1.5 典型用法

```CPP
// 1. 加载文件并开始回放
ST_STR_LoadFile(hPlayer, "mysave");
ST_STR(hPlayer, 1);  // mode 1 = 播放

// 2. 回放结束后自动转入录制
ST_STR_SetPlayToRecord(true);
ST_STR_SetShowFrame(true);

// 3. 批量停止所有玩家
ST_STRStop(null);

// 4. 设置仅速度模式（不改变位置和视角）
ST_STR_SetOnlySetVel(true);
```

### 6.2 str_extensions.nut

基于 STR 和 Speedrunner Tools 模组封装的工具函数，需额外引入：

```CPP
IncludeScript("str_extensions");
```

依赖：`str_commands.nut`、Speedrunner Tools 模组（`ST_Idle`、`SpawnTrigger`）。

#### 6.2.1 ST_TriggerTeleport

闲置玩家 → 在目标位置生成 trigger → 玩家碰到后接管、输出耗时、执行回调。

```CPP
ST_TriggerTeleport(hPlayer, vecPos, fCallback);
```

| 参数 | 类型 | 说明 |
|------|------|------|
| `hPlayer` | handle | 目标玩家句柄 |
| `vecPos` | Vector | trigger 生成位置 |
| `fCallback` | function | `function(hPlayer, fElapsedSec)`，可为 null |

**示例：**

```CPP
ST_TriggerTeleport(hPlayer, Vector(1000, 2000, 100), function(hPlayer, fTime) {
    printl("Hit trigger in " + fTime + " seconds");
    ST_STR_LoadFile(hPlayer, "next.STR");
    ST_STR(hPlayer, 1);
});
```

#### 6.2.2 SpawnWeaponEx

在地面生成可自定义上膛弹数、备弹数、升级的武器实体。`m_iClip1` 和 `m_upgradeBitVec` 直接设在地面武器上（拾取后保留），备弹通过 `player_use` 事件 hook 在拾取后自动设置。

```CPP
SpawnWeaponEx(sName, vecPos, vecAng, iClip, iReserve, iUpgradeBits, sTarget);
```

| 参数 | 类型 | 默认值 | 说明 |
|------|------|--------|------|
| `sName` | string | — | 物品名 (`"item13"`) 或实体类名 (`"weapon_shotgun_chrome"`) |
| `vecPos` | Vector | — | 生成位置 |
| `vecAng` | Vector | `Vector(0, random, 0)` | 生成角度 |
| `iClip` | int | null | 上膛弹数 (`m_iClip1`) |
| `iReserve` | int | null | 备弹数（拾取后通过 `SetAmmo` 设置） |
| `iUpgradeBits` | int | null | 升级标志位：`1`=燃烧弹, `2`=高爆弹, `4`=激光瞄准 |
| `sTarget` | string | `"ent_speedrun_item"` | 实体的 targetname |

**返回值**: 生成的武器实体 handle。

**示例：**

```CPP
// 生成 30 发弹夹 + 90 备弹 + 激光的步枪
SpawnWeaponEx("weapon_rifle_ak47", Vector(0, 0, 0), null, 30, 90, 4);

// 通过物品名生成
SpawnWeaponEx("item13", Vector(100, 200, 50), Vector(0, 90, 0), 8, 56);

// 生成带燃烧弹升级的 shotgun
SpawnWeaponEx("weapon_autoshotgun", Vector(...), null, 10, 64, 1);
```

**实现说明：** 备弹通过 `OnGameEvent_player_use` 事件在拾取时设置。`g_STLib.WeaponAmmoOffset` 表提供各武器的 `m_iAmmo` 字节偏移，用于 `SetAmmo` / `NetProps.SetPropInt`。

---

## 7. STR 文件格式

### 7.1 存储位置

```
addons/sourcemod/data/str/<地图名>/<文件名>.STR
```

### 7.2 格式说明

`.STR` 文件为自定义二进制/文本混合格式，每帧包含以下数据：

| 字段 | 说明 |
|------|------|
| `FRAME_PosX/Y/Z` | 玩家坐标 |
| `FRAME_AngX/Y` | 视角（pitch, yaw） |
| `FRAME_VelX/Y/Z` | 速度向量 |
| `FRAME_Buttons` | 按键掩码（IN_ATTACK, IN_JUMP 等） |
| `FRAME_MOVETYPE` | 移动类型（用于爬梯检测） |
| `FRAME_WEAPON` | 当前武器索引 |

---

## 8. Debug 显示

### 8.1 开启方式

1. 菜单中进入 "Debug 调试" 子菜单
2. 勾选 "自身" 和/或目标 Bot

### 8.2 显示内容

在屏幕中央右侧实时显示（VScript HUD）：

```
[玩家名]    帧:123/456  F: 130  VEL:   250  [513] +fwd +mright
```

- 仅显示当前在线的 Fake Client（Bot），纯 AI Bot 不显示
- `!restart` 后 HUD 会自动重建
- 被禁用的玩家会清空 HUD 显示

### 8.3 VScript 技术细节

- 使用 HUD slot 9（`HUD_MID_BOX`）
- 每 tick 刷新，使用 `HUDPlace` + `HUDSetLayout`
- 数据经过转义（`"` → `'`，`\n` → `\\n`）嵌入 VScript 字符串

---

## 9. VScript Forwards

插件提供三个全局 Forward 供第三方插件和 VScript 使用：

```CPP
// 回放每 tick 触发
forward void OnPlayTick(int client, int frame, const char[] filename);

// 录制每 tick 触发
forward void OnRecordTick(int client, int frame);

// 回放结束时触发
forward void OnPlayTickEnd(int client, const char[] filename);
```

STR 自身也会对 client 调用 VScript 函数（如果存在）：

```CPP
// 回放每帧
if ("OnPlayTick" in getroottable()) OnPlayTick(self, curframe, "filename");

// 录制每帧
if ("OnRecordTick" in getroottable()) OnRecordTick(self, curframe);

// 回放结束（自然结束 / stopFrame 停止 / 手动重置）
if ("OnPlayTickEnd" in getroottable()) OnPlayTickEnd(self, "filename");
```

### 参数说明

| 参数 | 类型 | 说明 |
|------|------|------|
| `client` | `int` | 客户端索引 |
| `frame` | `int` | 当前帧号 |
| `filename` | `string` | 已加载的 .STR 文件名（不含路径），如 `"B2.STR"` |

### 触发时机

| Forward | VScript | 触发条件 |
|---------|---------|----------|
| `OnPlayTick` | `OnPlayTick(self, frame, filename)` | 回放中每 tick |
| `OnRecordTick` | `OnRecordTick(self, frame)` | 录制中每 tick |
| `OnPlayTickEnd` | `OnPlayTickEnd(self, filename)` | 回放自然结束、到达 stopFrame、或手动 `sm_resetreplay` |

### VScript 使用示例

```CPP
// 在 map 脚本或 vs_st_speedrun.nut 中定义即可，STR 会自动调用

::OnPlayTick <- function(hPlayer, frame, filename)
{
    // 回放每帧触发 — 可用于同步 UI、日志、外部计时器等
    printl(format("[STR] Playing %s — frame %d", filename, frame));
}

::OnPlayTickEnd <- function(hPlayer, filename)
{
    // 回放结束时触发 — 可用于自动加载下一个文件、切换模式等
    printl(format("[STR] Playback of %s finished", filename));

    // 例如：链式加载下一个分段
    // ST_STR_LoadFile(hPlayer, "B3.STR");
    // ST_STR(hPlayer, 1);
}

::OnRecordTick <- function(hPlayer, frame)
{
    // 录制每帧触发 — 可用于监控录制进度、实时保存等
    printl(format("[STR] Recording — frame %d", frame));
}
```

---

## 10. 使用流程

### 10.1 录制

```
1. !str → 选择 "录制"
2. 进行游戏操作
3. !str → 选择 "停止/重置"
4. !str → 选择 "保存到文件" → 输入文件名
```

### 10.2 回放

```
1. !str → 选择 "加载文件" → 输入文件名
2. 设置起始帧/结束帧（可选）
3. !str → 选择 "继续/播放"
4. 回放过程中按 IN_ZOOM（默认右键）锁定视角，松开后平滑过渡回录制视角
```

### 10.3 VScript 调用

```CPP
// 录制
ST_STR(hPlayer, 0);
// ... 录制 N 帧 ...
ST_STR_Save(hPlayer);

// 回放
ST_STR_LoadFile(hPlayer, "mysave");
ST_STR(hPlayer, 1);
```

---

## 11. 注意事项

1. **先加载再回放**：调用 `ST_STR(hPlayer, 1)` 之前必须先用 `ST_STR_LoadFile` 加载文件
2. **爬梯回放**：插件自动处理爬梯帧的 `MOVETYPE_LADDER` 和方向向量，FakeClient 播放正常
3. **wishvel 注入**：播放时插件根据帧按键向 `OnPlayerRunCmd` 的 wishvel 参数（`cmd->forwardmove/sidemove`）注入 ±450，保证引擎加速阶段有 wish 方向。若不注入，`TeleportEntity` 写入的速度会被当 tick 摩擦衰减至稳态（约 220×0.867≈191），fake client 与联机客户端平地速度将达不到 220（主机因本机 `+forward` 生效不受影响）。`str_onlysetvel 1` 时不注入
4. **联机真人播放者自身视角的已知限制**：服务端权威速度正确（旁观者看到 220），但播放者第一视角的速度由客户端本地预测计算，预测使用客户端本机按键状态（服务端注入的 forwardmove 与每 tick 传送对预测不可见），因此播放者自己看到的速度会在摩擦衰减曲线上跳动（MR 同样存在此问题，属服务端注入式 replay 的固有限制）。观看侧 workaround：播放时自己按住 W 即可稳定显示 220
5. **use 键单路径注入**：真人客户端的 use 只通过服务端掩码合并（`ibuttonsEx`，提前 1 tick）注入，不发送 `+use` ClientCommand——否则经"本机按键 → usercmd"反馈回路会晚若干 tick 再产生一个 use 上升沿，手里已持有携带物（油桶等）时等于"再按一次E"，出现先拾取后丢弃；fake client 无此反馈回路，保留 ClientCommand 原路径
6. **按键释放**：回放结束/重置时自动调用 `ResetButton` 释放所有按键，防止 `+attack` 卡死
7. **暂停状态**：暂停时玩家位置被锁定在原点 (0, 0, 0)
8. **自由视角**：回放时按住右键（IN_ZOOM）锁定视角观察周围，松开后 10 tick 内平滑过渡回录制视角
9. **Debug HUD 限制**：HUD_MID_BOX 区域有裁剪限制，同时显示目标过多可能导致文字被裁剪
10. **attack 键单路径注入与开火声音补偿**：真人客户端的开火只通过服务端掩码合并注入，不发送 `+attack` ClientCommand——该指令经"本机按键 → usercmd"反馈回路比掩码晚 1~N tick 生效，会多打"尾巴弹"、与掩码开火 tick 错位，暂停落在开火帧时还会因 `-attack` 发不出去而持续开火（fake client 无此反馈回路，保留 ClientCommand 路径以覆盖爬梯帧）。掩码注入的开火对本人客户端无声（L4D2 中本人枪声依赖客户端预测播放），插件在 `weapon_fire` 事件中对回放中的真人客户端用 `playgamesound` 补播枪声（基础映射同 MR 1.3.12，并补充 MR 缺失的 CSS 系列：`smg_mp5→Weapon_MP5Navy.Single`、`rifle_sg552→Weapon_SG552.Single`、`sniper_awp→Weapon_AWP.Single`、`sniper_scout→Weapon_Scout.Single`；霰弹枪服务端声音可达本人，跳过补播防双声，同 MR 1.3.13）
