# l4d2-speedrun-tas-tools 使用说明

## 1. 文件部署与数据路径

| 文件 / 目录 | 部署 / 存放路径 |
|---|---|
| `plugins/l4d2_speedrun_tas_tools.smx` | `<L4D2>/left4dead2/addons/sourcemod/plugins/`（若存在旧版 `SpeedrunTastools.smx` 请先删除） |
| `gamedata/st_signs.txt` | `<L4D2>/left4dead2/addons/sourcemod/gamedata/` |
| `vscripts/str_commands.nut`、`vscripts/str_extensions.nut` | `<L4D2>/left4dead2/scripts/vscripts/` |
| 自动生成的配置文件 | `<L4D2>/left4dead2/cfg/sourcemod/l4d2_speedrun_tas_tools.cfg` |
| `.STR` v2 录像文件目录 | `<L4D2>/left4dead2/addons/sourcemod/data/Speedrun Tas Tools/Replays/<地图名>/` |

---

## 2. 控制台命令

### 2.1 菜单与基础操作

| 命令 | 参数格式 | 说明 | 示例 |
|---|---|---|---|
| `sm_str` | 无 | 打开游戏内 STR 主菜单（聊天框可输入 `!str` / `/str`） | `sm_str` |
| `sm_replayrecord` | `<client>` | 开始录制指定客户端 | `sm_replayrecord 1` |
| `sm_replaysave` | `<client>` | 将指定客户端当前录制保存为 `.STR` v2 文件 | `sm_replaysave 1` |
| `sm_loadfile` | `<client> <filename>` | 加载当前地图目录下的 `.STR` v2 文件 | `sm_loadfile 1 B2.STR` |
| `sm_replay_continue` | `<client>` | 从 `StartFrame` 开始/继续同步回放 | `sm_replay_continue 1` |
| `sm_replay_pause` | `<client>` | 暂停指定客户端回放 | `sm_replay_pause 1` |
| `sm_replay_unpause` | `<client>` | 取消指定客户端暂停并恢复回放 | `sm_replay_unpause 1` |
| `sm_resetreplay` | `<client>` | 停止并重置指定客户端状态 | `sm_resetreplay 1` |
| `sm_smoothreplay` | `<client>` | 启用从当前位置到 `EndFrame` 的线性平滑过渡并自动续播 | `sm_smoothreplay 1` |

### 2.2 帧范围、分段与物品栏

| 命令 | 参数格式 | 说明 | 示例 |
|---|---|---|---|
| `sm_startframe` | `<client> <frame>` | 设置起始帧（0 起算） | `sm_startframe 1 120` |
| `sm_endframe` | `<client> <frame>` | 设置线性平滑结束帧 | `sm_endframe 1 180` |
| `sm_stopframe` | `<client> <frame>` | 设置自动停止帧（配合 `sm_replaytorecord 1` 可定点转录制） | `sm_stopframe 1 450` |
| `sm_replay_split` | `<client> <start> <end>` | 截取闭区间 `[start, end]`（`0 <= start <= end < 总帧数`）另存为 `_Splited.STR` | `sm_replay_split 1 0 300` |
| `sm_removeslot` | `<client> <slot>` | 移除指定槽位物品（`slot`：`1`=主武器、`2`=副武器、`3`=投掷物、`4`=医疗包、`5`=药丸） | `sm_removeslot 1 1` |

### 2.3 轨迹绘制与坐标输出

| 命令 | 参数格式 | 说明 | 示例 |
|---|---|---|---|
| `sm_replaydrawtrace` | `<client>` | 绘制已加载录像的绿色路径轨迹 | `sm_replaydrawtrace 1` |
| `sm_replaydrawtrace_posmap` | `<client>` | 按 `str_posmap_x/y/z` 偏移绘制红色路径轨迹 | `sm_replaydrawtrace_posmap 1` |
| `sm_replaydrawtraceclose` | `<client>` | 清除已绘制的调试轨迹 | `sm_replaydrawtraceclose 1` |
| `sm_printspawn` | 无 | 立即在服务器控制台输出全部生还者（含 Bot）坐标与朝向 | `sm_printspawn` |
| `sm_test` | `<client1> <client2>` | 在两名客户端当前坐标间绘制蓝色调试线段 | `sm_test 1 2` |

---

## 3. ConVar 配置项

首次运行自动生成 `cfg/sourcemod/l4d2_speedrun_tas_tools.cfg`，也可在游戏控制台实时修改。

### 3.1 回放与调试开关

| ConVar | 默认值 | 取值范围 | 说明 |
|---|---|---|---|
| `str_explay` | `1` | `0` / `1` | `1` = 逐帧同步坐标与速度纠偏（ExPlay 模式）；`0` = 仅首帧/恢复帧定位，后续纯输入回放 |
| `str_onlysetvel` | `0` | `0` / `1` | `1` = 仅设置速度，不覆写坐标与视角 |
| `sm_replaytorecord` | `0` | `0` / `1` | `1` = 到达 `StopFrame` 时自动由回放切换为录制模式 |
| `sm_replay_incapacitated` | `0` | `0` / `1` | `1` = 倒地状态继续回放；`0` = 倒地时暂停回放 |
| `sm_replay_idle_anytime` | `0` | `0` / `1` | `1` = 无其他真人玩家时仍允许触发闲置 |
| `sm_showframe` | `0` | `0` / `1` | `1` = 回放期间在屏幕中央显示当前帧与时间 |
| `sm_replaydebug` | `0` | `0` / `1` | `1` = 轨迹绘制开启全局透视（忽略深度遮挡） |

### 3.2 轨迹偏移映射

| ConVar | 默认值 | 说明 |
|---|---|---|
| `str_posmap_x` | `0.0` | `sm_replaydrawtrace_posmap` 的 X 轴偏移量 |
| `str_posmap_y` | `0.0` | `sm_replaydrawtrace_posmap` 的 Y 轴偏移量 |
| `str_posmap_z` | `0.0` | `sm_replaydrawtrace_posmap` 的 Z 轴偏移量 |

### 3.3 生还者出生坐标输出

| ConVar | 默认值 | 取值范围 | 说明 |
|---|---|---|---|
| `str_survivorpos_first_delay` | `0.033` | `>= 0.001` | 换图后首次输出生还者坐标的延迟（秒） |
| `str_survivorpos_retry_delay` | `0.033` | `>= 0.001` | 名单未集齐时的重试间隔（秒） |
| `str_survivorpos_retry_max` | `50` | `>= 0` | 最大重试次数，超限后输出当前已有名单 |

### 3.4 VScript 同步触发 ConVar（触发后自动归零）

| ConVar | 赋值格式 | 说明 |
|---|---|---|
| `str_trigger_load` | `"client;filename"` | 加载当前地图目录下的 `.STR` v2 文件 |
| `str_trigger_play` | `"client"` | 开始回放 |
| `str_trigger_record` | `"client"` | 开始录制 |
| `str_trigger_save` | `"client"` | 保存当前录制 |
| `str_trigger_pause` | `"client"` | 暂停回放 |
| `str_trigger_unpause` | `"client"` | 取消暂停 |
| `str_trigger_reset` | `"client"` | 停止并重置状态 |
| `str_trigger_switchslot` | `"client;slot"` | 切换武器槽位（`slot` 为 `1`~`5`） |
| `str_trigger_freeangle` | `"client;0\|1"` | 开启（`1`）或关闭（`0`）外部脚本自由视角覆盖 |

---

## 4. 游戏内菜单与交互操作

1. **打开菜单**：控制台执行 `sm_str`，或在聊天框输入 `!str` / `/str`。
2. **录制流程**：选择 **开始Replay** → 执行动作 → 选择 **暂停** 可按步进倍率（`1 / 4 / 16 / 64` 帧）前进/后退或 **继续(两秒后)** / **立即继续** → 选择 **保存Replay**。
3. **回放流程**：选择 **加载Replay** 并选中 `.STR` 文件 → 选择 **播放Replay** → 选择 **继续**（可随时 **暂停**、**跳转至开头/结尾**、**转为录制** 或 **绘制Replay轨迹**）。
4. **回放中自由视角与手动操作**：
   - 真人玩家回放期间按住 `IN_ZOOM`（默认中键/瞄准键）可放慢倍速并自由转动视角，松开后自动在 10 tick 内平滑回到录像视角并恢复原倍速。
   - 真人玩家回放期间可手动按左键开火或右键推击，输入会实时叠加生效。
5. **Debug HUD**：在主菜单进入 **调试(Debug)**，勾选 **自身信息** 或任意在线 **Bot**，屏幕中央右侧即实时显示 `[名称] [ExPlay|Input] 帧:当前/总数 F:Flags VEL:速度 [位码] 按键`。
6. **可选菜单联动**：若服务器同时加载了 `l4d2_route_control.smx`，主菜单自动显示 **随机路线控制(Route)** 入口。

---

## 5. 配套 VScript 用法

### 5.1 `str_commands.nut`

在地图或模式脚本中引入：

```squirrel
IncludeScript("str_commands");
```

**常用函数：**

```squirrel
// 基础控制（hPlayer 为 null 时默认取主机 PlayerInstanceFromIndex(1)）
ST_STR_LoadFile(hPlayer, "B2.STR");      // 加载文件
ST_STR(hPlayer, 0);                      // 0 = 录制
ST_STR(hPlayer, 1);                      // 1 = 播放
ST_STR(hPlayer, 2);                      // 2 = 重置/停止
ST_STRStop(hPlayer);                     // 停止指定玩家；传 null 停止全部玩家
ST_STR_Save(hPlayer);                    // 保存当前录制
ST_STR_Pause(hPlayer);                   // 暂停回放
ST_STR_UnPause(hPlayer);                 // 取消暂停
ST_STR_SwitchSlot(hPlayer, 1);           // 切换槽位 1~5
ST_STR_SetFreeAngle(hPlayer, true);      // 开启/关闭脚本自由视角覆盖

// ConVar 快捷设置
ST_STR_SetExPlay(true);                  // true = ExPlay 模式，false = 纯输入模式
ST_STR_SetPlayToRecord(false);           // StopFrame 自动转录制
ST_STR_SetOnlySetVel(false);             // 仅速度模式
ST_STR_SetShowFrame(true);               // 显示帧数 HUD
ST_STR_SetReplayDebug(false);            // 轨迹全局透视
ST_STR_SetPlayWhenIncapped(false);       // 倒地继续回放
ST_STR_SetPosMap(0.0, 0.0, 0.0);         // 轨迹偏移映射
```

### 5.2 VScript 逐帧回调钩子

在根表中定义以下函数即可自动接收通知：

```squirrel
// 回放每 tick 触发（frame 为 1..总帧数；在此调用 SnapEyeAngles 可覆写开火视角）
::OnPlayTick <- function(hPlayer, frame, filename)
{
    if (filename == "B2.STR" && frame == 120)
    {
        ST_STR_SetFreeAngle(hPlayer, true);
    }
}

// 回放结束时触发（支持在回调内直接链式加载并播放下一段）
::OnPlayTickEnd <- function(hPlayer, filename)
{
    if (filename == "B2.STR")
    {
        ST_STR_LoadFile(hPlayer, "B3.STR");
        ST_STR(hPlayer, 1);
    }
}

// 录制每 tick 触发（frame 为 0..已录帧数-1）
::OnRecordTick <- function(hPlayer, frame)
{
}
```

### 5.3 `str_extensions.nut`

```squirrel
IncludeScript("str_extensions");

// 生成带自定义弹匣/备弹/升级的武器实体（upgradeBits: 1=燃烧弹, 2=高爆弹, 4=激光）
SpawnWeaponEx("weapon_rifle_ak47", Vector(0, 0, 0), null, 30, 90, 4);

// 闲置传送并触发回调
ST_TriggerTeleport(hPlayer, Vector(1000, 2000, 100), function(hPlayer, fElapsedSec) {
    ST_STR_LoadFile(hPlayer, "next.STR");
    ST_STR(hPlayer, 1);
});
```
