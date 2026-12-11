# l4d2-nodraw-brush 使用说明

## 1. 文件部署

| 文件 | 部署目标路径 |
|---|---|
| `plugins/sm_nodraw_brush.smx` | `<L4D2>/left4dead2/addons/sourcemod/plugins/` |
| `vscripts/vs_nodraw_map.nut` | `<L4D2>/left4dead2/scripts/vscripts/`（可选，纯 VScript 方案） |

## 2. 控制台命令

所有命令均可由任意玩家或服务端控制台执行，无管理员权限要求。玩家也可在聊天框输入 `!nodraw_map`、`!nodraw_clear` 触发对应命令。

### 2.1 命令一览

| 命令 | 参数格式 | 说明 |
|---|---|---|
| `sm_nodraw_map` | `[0\|1\|2]` | 扫描全图一次并绘制 Brush 表面：`0` = 全部（默认，墙面+地板）、`1` = 仅墙面、`2` = 仅地板 |
| `sm_nodraw_clear` | 无 | 清除当前通过 VScript `DebugDrawLine` 绘制的线条 |

### 2.2 命令示例

```text
sm_nodraw_map          // 扫描全图并绘制墙面与地板（默认）
sm_nodraw_map 0        // 同上
sm_nodraw_map 1        // 仅绘制墙面
sm_nodraw_map 2        // 仅绘制地板
sm_nodraw_clear        // 清除全部绘制
```

### 2.3 使用说明

- 执行 `sm_nodraw_map` 会先自动清除旧绘制，再重新扫描全图，无需手动先执行 `sm_nodraw_clear`。
- 玩家执行时只绘制给该玩家；服务端控制台执行时绘制给第一个游戏内真人玩家，若无真人则回退到第一个游戏内客户端（含 Bot）。
- 执行前需至少开启 `sm_nodraw_scan_nodraw` 或 `sm_nodraw_scan_skybox` 之一，否则命令会提示先开启扫描开关。
- 线条持续 86400 秒（24 小时），切换或重载地图后消失；随时可用 `sm_nodraw_clear` 清除。
- 参数超出 `0`~`2` 时会提示正确用法并放弃本次扫描。
- 仅覆盖世界静态 Brush；`func_brush` 实体、透明位移面暂不绘制。

## 3. ConVar 配置项

首次运行自动生成 `cfg/sourcemod/sm_nodraw_brush.cfg`，也可在游戏控制台实时修改，下一次扫描时生效。

| ConVar | 默认值 | 取值范围 | 说明 |
|---|---|---|---|
| `sm_nodraw_scan_nodraw` | `1` | `0` / `1` | 是否扫描 `SURF_NODRAW` 表面 |
| `sm_nodraw_scan_skybox` | `0` | `0` / `1` | 是否扫描 `SURF_SKY` 天空盒表面 |
| `sm_nodraw_floor` | `1` | `0` / `1` | 是否绘制地面网格线（关闭可为墙面释放绘制预算） |
| `sm_nodraw_wall_grid` | `1` | `0` / `1` | 墙面是否绘制垂直网格线（`0` 仅水平线，`1` 水平+垂直） |
| `sm_nodraw_map_grid` | `32.0` | `>= 32`（低于按 `32` 处理） | 全图扫描网格间距（单位），越大越快越稀疏 |
| `sm_nodraw_map_tile` | `1024.0` | 自动提升至至少 2×网格间距 | 墙面分块扫描尺寸（单位），越小越接近局部命中效果，也越慢 |
| `sm_nodraw_map_radius` | `12000.0` | `>= 1024`（低于按 `1024` 处理） | 无法读取地图边界时，以玩家位置为中心的扫描半宽 |
| `sm_nodraw_color` | `255 200 0` | `R G B` | 墙面 NoDraw 网格线颜色 |
| `sm_nodraw_color_floor` | `80 255 120` | `R G B` | 地面 NoDraw 网格线颜色 |
| `sm_nodraw_color_skybox` | `100 180 255` | `R G B` | 天空盒网格线颜色 |
| `sm_nodraw_debug` | `0` | `0` / `1` | 为 `1` 时单次扫描后向服务器控制台打印线段数量 |

颜色示例：

```text
sm_nodraw_color "255 0 0"
sm_nodraw_color_floor "0 255 0"
sm_nodraw_color_skybox "0 128 255"
```

`sm_nodraw_map 0`（全部）还会额外绘制青色地图包围盒轮廓，作为扫描范围参考。

## 4. 典型操作流程

1. 确认扫描开关：保留默认 `sm_nodraw_scan_nodraw 1`；如需观察天空盒边界，再执行 `sm_nodraw_scan_skybox 1`。
2. 执行 `sm_nodraw_map`（或 `sm_nodraw_map 1` / `sm_nodraw_map 2` 只观察墙面或地板）。
3. 若线条过密或扫描过慢，调大 `sm_nodraw_map_grid`（如 `64.0`）后重新执行；若墙面线条太少，调小 `sm_nodraw_map_tile`。
4. 观察结束后执行 `sm_nodraw_clear` 清除绘制。

## 5. 纯 VScript 方案（`vs_nodraw_map.nut`）

不加载 SourceMod 插件时，可在地图或模式脚本中引入该脚本，进行以玩家为中心的动态局部扫描：

```squirrel
IncludeScript("vs_nodraw_map");

NoDrawMap();            // 切换：已关闭则开启、已开启则关闭
NoDrawMap(true);        // 以玩家当前位置为中心开启动态扫描
NoDrawMap(true, true);  // 以开启瞬间准星指向的位置为固定中心开启
NoDrawMap(false);       // 关闭扫描
```

- 开启后按 `scan_step` 间隔持续刷新，标记盒寿命为 `draw_time`，会跟随玩家移动（固定中心模式除外）。
- 扫描中心取自 `player_index` 指定的玩家（默认 `1`）。
- 该脚本绘制射线命中的世界几何表面（不按 `SURF_*` 标志过滤），适合快速观察身边隐形碰撞面。

### 5.1 可调参数（`g_NoDrawCfg`）

在 `IncludeScript` 之后、调用 `NoDrawMap` 之前修改：

| 字段 | 默认值 | 说明 |
|---|---|---|
| `radius` | `640.0` | 扫描半宽（以扫描中心为原点） |
| `grid` | `80.0` | 射线网格间距 |
| `hBelow` | `-96.0` | 竖直扫描范围：中心下方 |
| `hAbove` | `384.0` | 竖直扫描范围：中心上方 |
| `heights` | `[0.0, 64.0, 160.0, 288.0]` | 墙面扫描高度偏移列表（相对中心） |
| `scan_step` | `0.1` | 刷新间隔（秒） |
| `draw_time` | `0.30` | 标记存活时长（秒），须大于 `scan_step` |
| `color_wall` | `[255, 80, 80]` | 墙面命中标记颜色 |
| `color_floor` | `[80, 255, 120]` | 水平面命中标记颜色 |
| `color_box` | `[0, 255, 255]` | 扫描范围轮廓颜色 |
| `mask_solid` | `33636363` | 射线掩码（`TRACE_MASK_PLAYER_SOLID`） |
| `player_index` | `1` | 扫描中心玩家索引 |
| `ignore_ents` | `true` | 仅绘制世界几何（静态 Brush），忽略玩家/NPC/实体 |
| `max_layers` | `6` | 每列竖直方向最多记录的表面层数 |

示例：

```squirrel
IncludeScript("vs_nodraw_map");

g_NoDrawCfg.radius = 960.0;
g_NoDrawCfg.grid = 64.0;
g_NoDrawCfg.scan_step = 0.2;

NoDrawMap(true, true);
```
