# L4D2 Route Control (`l4d2-route-control`)

基于 Valve 文件系统直接解析当前地图 BSP Lump 0 实体 I/O 图谱的 L4D2 随机路线控制插件，支持官图、DLC 与第三方 VPK 地图的自动识别、即时切换、开局确定性固定及模板阻挡全开。

可完全独立运行；同时对外注册插件库 `l4d2_route_control`，支持 `speedrun-tas-tools`（STR）等插件在主菜单中进行可选软联动。

- **使用方法**：见 [USAGE.md](USAGE.md)（命令、ConVar、菜单与 VScript 用法）。
- **原理与官图识别清单**：见 [docs/guide.md](docs/guide.md)。

## 目录结构

```text
l4d2-route-control/
├── README.md
├── docs/
│   └── guide.md                         # 原理说明、官图识别清单、命令与 VScript 指南
├── scripting/
│   ├── l4d2_route_control.sp            # 主插件入口（编译输出 plugins/l4d2_route_control.smx）
│   ├── include/
│   │   └── l4d2_route_control.inc       # 对外公共 Native 接口头文件（供其他插件可选联动）
│   └── route_control/
│       └── RelayRoute.inc               # BSP 图谱解析、拦截固定与菜单核心实现
└── vscripts/
    ├── route_control.nut                # 配套 VScript 同步触发封装（含 ST_STR_Route* 兼容别名）
    └── examples/
        └── c5m3_cemetery.nut            # 纯 VScript 墓园迷宫固定参考脚本
```

## 依赖与编译

- **运行依赖**：SourceMod ≥ 1.10（仅使用官方 `<sourcemod>`、`<sdktools>`、`<sdkhooks>`，零第三方依赖）。
- **编译方式**（在 Monorepo 根目录执行）：
  ```powershell
  .\build.ps1 -Project l4d2-route-control
  ```
- **部署路径**：
  - `plugins/l4d2_route_control.smx` → `<L4D2>/left4dead2/addons/sourcemod/plugins/`
  - `vscripts/route_control.nut` → `<L4D2>/left4dead2/scripts/vscripts/`

## 快速使用

### 控制台命令

| 命令 | 参数 | 说明 |
|---|---|---|
| `sm_route` | 无参（玩家） | 打开随机路线控制交互菜单 |
| `sm_route` / `sm_str_route` | `list` 或无参（控制台） | 列出当前地图所有随机路线控制器与分支 |
| `sm_route` / `sm_str_route` | `<控制器> <分支>` | 立即触发并固定指定分支（重开后自动生效） |
| `sm_route` / `sm_str_route` | `pin <控制器> <分支>` | 仅开局固定（重开或到达判定点时生效） |
| `sm_route` / `sm_str_route` | `fire <控制器> <分支>` | 仅在当前局立即触发 |
| `sm_route` / `sm_str_route` | `openall <控制器>` | 清除该控制器下全部 `point_template` 阻挡实体 |
| `sm_route` / `sm_str_route` | `unpin [控制器]` | 解除指定或全部路线固定 |
| `sm_route_fire` / `sm_str_fire` | `<targetname> <input> [param]` | 向任意实体（含非网络化逻辑实体，支持末尾 `*` 通配符）发送 Input |

### VScript 封装

```squirrel
IncludeScript("route_control");

RouteControl_Route("case_maze_config", 2);     // 立即切换并固定 c5m3 墓园路线 B
RouteControl_Pin("case_path", 3);              // 仅开局固定 c1m3 扶梯路线 3
RouteControl_Fire("case_route", 1);            // 仅立即触发
RouteControl_OpenAll("case_maze_config");      // 清除全部模板阻挡
RouteControl_Unpin();                          // 解除全部路线固定
RouteControl_Relay("relay_route_1_unblock");   // 同步触发单个 logic_relay
```

详细机制与官图识别清单见 [docs/guide.md](docs/guide.md)。
