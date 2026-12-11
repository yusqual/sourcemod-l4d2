# L4D2 NoDraw Brush Visualizer (`l4d2-nodraw-brush`)

扫描全图静态世界几何（Brush），将带有 `SURF_NODRAW` 或 `SURF_SKY` 标志的透明墙面、地面/平台与天空盒边界通过 VScript `DebugDrawLine` 绘制为持久网格线，便于速通与地图研究观察隐形碰撞面。

- **使用方法**：见 [USAGE.md](USAGE.md)（命令、ConVar 与 VScript 用法）。

## 目录结构

```text
l4d2-nodraw-brush/
├── README.md
├── scripting/
│   └── sm_nodraw_brush.sp     # SourceMod 插件主源码（编译输出 plugins/sm_nodraw_brush.smx）
└── vscripts/
    └── vs_nodraw_map.nut      # 纯 VScript 局部动态射线扫描可视化脚本
```

## 依赖与编译

- **运行依赖**：SourceMod ≥ 1.10（仅使用官方 `<sourcemod>` 与 `<sdktools>`，无需第三方扩展）。
- **编译方式**（在 Monorepo 根目录执行）：
  ```powershell
  .\build.ps1 -Project l4d2-nodraw-brush
  ```
- **部署路径**：
  - `plugins/sm_nodraw_brush.smx` → `<L4D2>/left4dead2/addons/sourcemod/plugins/`
  - `vscripts/vs_nodraw_map.nut` → `<L4D2>/left4dead2/scripts/vscripts/`（可选，纯 VScript 方案）

## 控制台命令

| 命令 | 参数 | 说明 |
|---|---|---|
| `sm_nodraw_map` | `[0\|1\|2]` | 扫描全图一次并绘制 Brush 表面：`0`=全部（默认）、`1`=仅墙面、`2`=仅地板 |
| `sm_nodraw_clear` | — | 清除当前通过 VScript `DebugDrawLine` 绘制的线条 |

## ConVar 配置

首次运行自动生成 `cfg/sourcemod/sm_nodraw_brush.cfg`：

| ConVar | 默认值 | 说明 |
|---|---|---|
| `sm_nodraw_scan_nodraw` | `1` | 是否扫描 `SURF_NODRAW` 表面（`0` 关 / `1` 开） |
| `sm_nodraw_scan_skybox` | `0` | 是否扫描 `SURF_SKY` 天空盒表面（`0` 关 / `1` 开） |
| `sm_nodraw_floor` | `1` | 是否绘制地面网格线（关闭可为墙面释放绘制预算） |
| `sm_nodraw_wall_grid` | `1` | 墙面是否绘制垂直网格线（`0` 仅水平线 / `1` 水平+垂直） |
| `sm_nodraw_map_grid` | `32.0` | 全图扫描网格间距（单位），越大越快越稀疏 |
| `sm_nodraw_map_tile` | `1024.0` | 墙面分块扫描尺寸（单位） |
| `sm_nodraw_map_radius` | `12000.0` | 无法读取地图边界时以玩家为中心的扫描半宽 |
| `sm_nodraw_color` | `255 200 0` | 墙面 NoDraw 网格线颜色（`R G B`） |
| `sm_nodraw_color_floor` | `80 255 120` | 地面 NoDraw 网格线颜色（`R G B`） |
| `sm_nodraw_color_skybox` | `100 180 255` | 天空盒网格线颜色（`R G B`） |
| `sm_nodraw_debug` | `0` | 为 `1` 时向服务器控制台打印单次扫描线段数量 |

## 纯 VScript 方案（`vs_nodraw_map.nut`）

无需安装 SourceMod 插件时，可在游戏内通过 VScript 加载并启用局部动态网格扫描：

```squirrel
IncludeScript("vs_nodraw_map");
NoDrawMap(true);        // 开启跟随玩家的动态网格扫描
NoDrawMap(true, true);  // 固定扫描中心到当前准星位置
NoDrawMap(false);       // 关闭扫描
```
