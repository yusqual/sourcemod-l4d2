# l4d2-route-control 使用说明

## 1. 文件部署

| 文件 | 部署目标路径 |
|---|---|
| `plugins/l4d2_route_control.smx` | `<L4D2>/left4dead2/addons/sourcemod/plugins/` |
| `vscripts/route_control.nut` | `<L4D2>/left4dead2/scripts/vscripts/` |
| `vscripts/examples/c5m3_cemetery.nut` | `<L4D2>/left4dead2/scripts/vscripts/`（可选，仅供 `c5m3_cemetery` 示例使用） |

## 2. 控制台命令

所有命令均可由任意玩家或服务端控制台执行，无管理员权限要求。玩家也可在聊天框输入 `!route`、`/route`、`!route_fire` 等触发对应命令。

### 2.1 命令一览

| 命令 | 参数格式 | 说明 |
|---|---|---|
| `sm_route` | 无（玩家） | 打开随机路线控制菜单 |
| `sm_route` | 无（服务端控制台） | 列出当前地图所有随机路线控制器与分支 |
| `sm_route` | `list` | 列出当前地图所有随机路线控制器与分支 |
| `sm_route` | `<控制器> <分支>` | 立即触发并固定指定分支（重开本局后仍生效） |
| `sm_route` | `pin <控制器> <分支>` | 仅开局固定指定分支，不立即触发 |
| `sm_route` | `fire <控制器> <分支>` | 仅在当前局立即触发指定分支 |
| `sm_route` | `openall <控制器>` | 清除该控制器下全部模板阻挡实体（路线全开） |
| `sm_route` | `unpin [控制器]` | 解除指定控制器的固定；省略控制器时解除全部固定 |
| `sm_str_route` | 同 `sm_route` | 兼容别名；无参调用对玩家直接打印列表而不会打开菜单 |
| `sm_route_fire` | `<targetname> <input> [param]` | 向任意实体发送 Input（支持非网络化逻辑实体与末尾 `*` 通配符） |
| `sm_str_fire` | 同 `sm_route_fire` | 兼容别名 |

### 2.2 控制器与分支标识

- **控制器**：可填写控制器 targetname（如 `case_maze_config`），或 `list` 输出中的 1-based 序号（如 `1`）。
- **分支**：支持以下任意一种写法（均忽略大小写）：
  - 1-based 分支序号（如 `2`）；
  - 输出名（如 `OnCase02`）或去掉 `On` 前缀的名称（如 `Case02`）；
  - `logic_case` 的 Case 值（如 `1`~`4`）；
  - 分支摘要标签中的子串（如 `Path_B`、`relay_hallway_close`）。

先执行 `sm_route list` 查看控制器与分支的序号和标签，例如：

```text
[STR] 地图 c5m3_cemetery 检测到 1 个随机路线控制器:
  [1] case_maze_config (case, 驱动:LDQ, 固定:无)
      1) OnCase01 -> template_Path_A, Path_A_navblock (+3)
      2) OnCase02 -> template_Path_B, Path_B_navblock (+3)
      3) OnCase03 -> template_Path_C, Path_C_navblock (+3)
      4) OnCase04 -> template_Path_D, Path_D_navblock (+3)
```

### 2.3 命令示例

| 示例 | 效果 |
|---|---|
| `sm_route` | 玩家打开菜单；服务端控制台列出控制器与分支 |
| `sm_route list` | 列出当前地图所有随机路线控制器与分支 |
| `sm_route case_maze_config 2` | 立即切换到墓园路线 B 并固定 |
| `sm_route 1 OnCase03` | 用序号指定控制器，立即触发并固定 `OnCase03` 分支 |
| `sm_route pin case_path 3` | 仅固定 c1m3 扶梯路线 3，重开后生效 |
| `sm_route fire case_route 1` | 仅在当前局立即触发 `case_route` 分支 1 |
| `sm_route openall case_maze_config` | 清除墓园 A/B/C/D 全部模板阻挡 |
| `sm_route unpin case_path` | 仅解除 `case_path` 的固定 |
| `sm_route unpin` | 解除当前地图全部路线固定 |
| `sm_route_fire Path_A_* Kill` | 向所有 `Path_A_` 前缀实体发送 `Kill` |
| `sm_route_fire case_maze_config InValue 2` | 向 `case_maze_config` 发送 `InValue 2` |

> 固定状态仅在当前地图会话内有效，切换地图后自动清空；`unpin` 可随时解除。

## 3. ConVar 配置项（VScript 同步触发）

以下 ConVar 供 VScript 通过 `Convars.SetValue()` 调用插件，触发后插件自动将其归零，无需手动恢复。

| ConVar（主 / 兼容别名） | 默认值 | 赋值格式 | 说明 |
|---|---|---|---|
| `route_trigger_route` / `str_trigger_route` | `0` | `"<控制器>;<分支>"` | 立即触发并固定指定分支 |
| | | `"pin;<控制器>;<分支>"` | 仅开局固定指定分支 |
| | | `"fire;<控制器>;<分支>"` | 仅立即触发指定分支 |
| | | `"openall;<控制器>"` | 清除该控制器全部模板阻挡 |
| | | `"unpin"` / `"unpin;<控制器>"` | 解除全部 / 指定控制器的固定 |
| `route_trigger_relay` / `str_trigger_relay` | `0` | `"<relay名>"` | 触发指定 targetname 的地图 `logic_relay` |

控制台手动触发示例：

```text
route_trigger_route "case_maze_config;2"
route_trigger_route "pin;case_path;3"
route_trigger_relay "relay_route_1_unblock"
```

## 4. 游戏内菜单与交互操作

1. **打开主菜单**：游戏内控制台执行 `sm_route`，或聊天框输入 `!route` / `/route`。
2. **主菜单**：列出当前地图检测到的随机路线控制器（已固定的控制器会显示 `[固定: 分支]`）。可选中控制器进入分支菜单；底部另有 **解除全部路线固定**（存在固定时显示）、**查看全部 Relay (调试)**、**关闭菜单**。
3. **分支菜单**：
   - 顶部 **切换模式: [...]**：循环切换点击模式，依次为 `立即触发 + 开局固定` → `仅开局固定(重开生效)` → `仅立即触发`；
   - 分支条目：显示 `输出名: 标签`，已固定分支带 `[固定]` 前缀，点击后按当前模式执行；
   - **清除全部模板阻挡 (全开)**：仅对存在模板阻挡的控制器显示；
   - **取消此路线固定**：仅在该控制器已固定时显示；
   - **< 返回路线列表**：返回主菜单。
4. **全部 Relay (调试) 菜单**：点击任意具名 `logic_relay` 即向其发送 `Trigger`，用于手动排查特殊地图。

## 5. 配套 VScript 用法

### 5.1 `route_control.nut`

在地图或模式脚本中引入：

```squirrel
IncludeScript("route_control");
```

| 函数 | 参数 | 说明 |
|---|---|---|
| `RouteControl_Route(ctrl, branch)` | 控制器、分支 | 立即触发并固定分支（重开仍生效） |
| `RouteControl_Pin(ctrl, branch)` | 控制器、分支 | 仅开局固定分支 |
| `RouteControl_Fire(ctrl, branch)` | 控制器、分支 | 仅立即触发分支 |
| `RouteControl_OpenAll(ctrl)` | 控制器 | 清除该控制器下全部模板阻挡 |
| `RouteControl_Unpin(ctrl)` | 控制器（可省略） | 解除指定或全部路线固定 |
| `RouteControl_Relay(name)` | `logic_relay` 的 targetname | 同步触发单个 `logic_relay` |

控制器与分支的写法与第 2.2 节的控制台命令一致。调用示例：

```squirrel
IncludeScript("route_control");

RouteControl_Route("case_maze_config", 2);     // 立即切换并固定墓园路线 B
RouteControl_Pin("case_path", 3);              // 仅开局固定 c1m3 扶梯路线 3
RouteControl_Fire("case_route", 1);            // 仅立即触发
RouteControl_OpenAll("case_maze_config");      // 清除全部模板阻挡
RouteControl_Unpin("case_path");               // 解除单个控制器固定
RouteControl_Unpin();                          // 解除全部路线固定
RouteControl_Relay("relay_route_1_unblock");   // 触发单个 logic_relay
```

兼容旧版 STR 命名的别名（与上表函数一一对应）：

```squirrel
ST_STR_Route("case_maze_config", 2);
ST_STR_RoutePin("case_path", 3);
ST_STR_RouteFire("case_route", 1);
ST_STR_RouteOpenAll("case_maze_config");
ST_STR_RouteUnpin();
ST_STR_Relay("relay_route_1_unblock");
```

### 5.2 `examples/c5m3_cemetery.nut`

纯 VScript 实现的 `c5m3_cemetery` 墓园路线固定脚本（无需加载 SourceMod 插件）：

```squirrel
IncludeScript("c5m3_cemetery");

MazeOpenAll();       // 清除 A/B/C/D 全部阻挡，四条路线全开
MazeFixPath(2);      // 强制封堵路线 2（1=A, 2=B, 3=C, 4=D），其余全开
```

> 需等待地图自身的开局随机化（`OnMapSpawn` I/O，即 `round_start` 之后）完成后再调用，否则可能被随后的随机结果覆盖。

## 6. 菜单联动

- 服务器同时加载 `l4d2-speedrun-tas-tools`（STR）时，其主菜单 `sm_str` 中会额外显示 **随机路线控制(Route)** 入口，点击即打开本插件的随机路线菜单。
- 其他插件通过 Native 接口联动本插件的开发者用法，参见 [docs/guide.md](docs/guide.md) 与 `scripting/include/l4d2_route_control.inc`。
