# L4D2 随机路线控制使用与原理指南

## 1. 设计背景与 BSP 图谱识别原理

L4D2 官方地图与第三方地图的随机路线存在多种实现方式（`logic_director_query → logic_case → point_template`、`logic_director_query → logic_compare → logic_relay`、`logic_auto → logic_case(PickRandom)` 等）。单纯枚举 `logic_relay` 既会混入大量无关实体（警报车、音效、过场、游戏模式等），又会漏掉不经过 relay 的随机路线（如 `c5m3_cemetery` 墓园迷宫、`c2m4_barns`、`c2m5_concert`）。

本插件通过 **Valve 文件系统直接解析当前地图 BSP 的 Lump 0 实体 I/O 图谱**（`use_valve_fs = true`，无需外部扩展或手工配置，兼容官图、DLC 与第三方 VPK 地图），精准识别满足以下条件的决策实体（`logic_case` / `logic_compare` / `logic_versus_random` / `logic_branch`）：

1. 由 `logic_director_query(OutAnger)` 或 `PickRandom` / `PickRandomShuffle` / `TestRandomChance` 驱动；
2. 其分支输出在多跳内触达导航阻挡（`func_nav_blocker` / `func_nav_connection_blocker` / `func_nav_attribute_region`）或门体控制（`prop_door_rotating` / `func_door` / `func_door_rotating`）。

---

## 2. 菜单功能与三种操作模式

输入 `sm_route`（或在已安装 `speedrun-tas-tools` 时于 `sm_str` 主菜单点击“随机路线控制(Route)”）打开主菜单，会列出当前地图检测到的所有随机路线控制器及各分支目标摘要。选中任意控制器进入分支菜单，支持三种点击模式切换：

- **立即触发 + 开局固定（默认）**：立即应用目标分支（若该控制器关联了同组 `point_template`，触发前会自动 `UnblockNav` + `Kill` 清理旧模板阻挡，防止新旧路线叠加），并同时锁定该路线，重开本局后自动生效。
- **仅开局固定（重开生效）**：在 `OnEntityCreated` / `SDKHook_SpawnPost` 阶段抢在 `logic_auto.OnMapSpawn` 之前拦截：
  - 对 `logic_director_query` 驱动的路线：将 `m_nMinRemapVal` 与 `m_nMaxRemapVal` 同时设为目标值且 `m_nNoise = 0`，引擎原生 100% 确定性输出目标分支；
  - 对 `PickRandom` 驱动的 `logic_case` / `logic_versus_random`：将其替换为仅包含固定分支输出的同名实体，引擎抽取时必然命中目标分支。
- **仅立即触发**：仅在当前局触发该分支。
- **清除全部模板阻挡（全开）**：对使用 `point_template` 生成阻挡的控制器（如 `c5m3_cemetery` 的 `case_maze_config`），一键清除所有分支的模板阻挡实体。
- **查看全部 Relay（调试）**：保留全量具名 `logic_relay` 扫描子菜单，供特殊地图手动排查使用。

---

## 3. 常见官方图自动识别清单

| 地图 | 控制器名称 | 驱动方式 | 说明 |
|---|---|---|---|
| `c1m1_hotel` | `case_second_floor_fire` | LDQ (`ldq_second_floor`) | 二楼随机火路（4 分支） |
| `c1m3_mall` | `case_path` / `compare_minifinale` | LDQ | 扶梯路径（8 分支）/ 走廊或楼梯间封闭（3 分支） |
| `c2m4_barns` | `randompath_1_case` | LDQ (`randompath_1_query`) | 谷仓随机通道开/封（2 分支） |
| `c2m5_concert` | `stadium_exit_whichside_case` | PickRandom (`logic_auto`) | 音乐会左/右侧直升机撤离路线（2 分支） |
| `c5m1_waterfront` | `case_route` | LDQ (`director_query`) | 三条路线封堵组合（6 分支） |
| `c5m3_cemetery` | `case_maze_config` | LDQ (`ldq_cemetery`) | 墓园迷宫 A/B/C/D 封路（4 分支，支持一键全开） |

---

## 4. 控制台命令示例

```text
sm_route                                // 游戏内打开菜单；控制台列出控制器
sm_route list                           // 列出当前地图所有随机路线控制器与分支
sm_route case_maze_config 2             // 立即切换并固定 c5m3 墓园路线 B（重开仍生效）
sm_route pin case_path 3                // 仅固定 c1m3 扶梯路线 3（重开后纯净生效）
sm_route fire case_route 1              // 仅立即触发
sm_route openall case_maze_config       // 清除墓园全部 A/B/C/D 阻挡
sm_route unpin                          // 解除全部路线固定
sm_route_fire Path_A_* Kill             // 通用实体 I/O（支持非网络化逻辑实体与末尾 * 通配符）
```

> 兼容别名：`sm_str_route`（无参直接打印列表）与 `sm_str_fire` 保持 100% 向后兼容。

---

## 5. VScript 同步触发 ConVar 与封装函数

### ConVar 协议（自动归零）

| ConVar（主 / 兼容别名） | 参数格式 | 说明 |
|---|---|---|
| `route_trigger_route` / `str_trigger_route` | `控制器;分支`、`pin;控制器;分支`、`fire;控制器;分支`、`openall;控制器`、`unpin[;控制器]` | 同步控制或开局固定随机路线分支 |
| `route_trigger_relay` / `str_trigger_relay` | `relay名` | 同步触发指定 targetname 的地图 `logic_relay` |

### VScript 封装（`vscripts/route_control.nut`）

```squirrel
IncludeScript("route_control");

// 推荐接口（同时保留 ST_STR_Route* / ST_STR_Relay 兼容别名）
RouteControl_Route("case_maze_config", 2);      // 立即切换并固定（支持序号/输出名/Case值/标签子串）
RouteControl_Pin("case_path", 3);               // 仅开局固定（重开后纯净生效）
RouteControl_Fire("case_route", 1);             // 仅立即触发
RouteControl_OpenAll("case_maze_config");       // 清除全部模板阻挡
RouteControl_Unpin();                           // 解除全部路线固定（传控制器名可单独解除）
RouteControl_Relay("relay_route_1_unblock");    // 同步触发指定 targetname 的 logic_relay
```

> 另：`vscripts/examples/c5m3_cemetery.nut` 保留作为纯 VScript 端（无需 SourceMod 插件）固定 `c5m3_cemetery` 墓园路线的参考脚本。

---

## 6. 与其他插件的可选联动（Soft Dependency）

本插件注册了插件库 `l4d2_route_control`，对外公共头文件位于 `scripting/include/l4d2_route_control.inc`。其他插件（如 `speedrun-tas-tools`）可通过以下方式软依赖联动，而无需硬绑定：

```sourcepawn
#include <l4d2_route_control>

bool g_bRouteControlLoaded = false;

public void OnAllPluginsLoaded()
{
    g_bRouteControlLoaded = LibraryExists("l4d2_route_control");
}

public void OnLibraryAdded(const char[] name)
{
    if (StrEqual(name, "l4d2_route_control"))
        g_bRouteControlLoaded = true;
}

public void OnLibraryRemoved(const char[] name)
{
    if (StrEqual(name, "l4d2_route_control"))
        g_bRouteControlLoaded = false;
}
```
