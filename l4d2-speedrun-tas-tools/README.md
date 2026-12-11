# L4D2 Speedrun TAS Tools (`l4d2-speedrun-tas-tools`)

Left 4 Dead 2 速跑 TAS（Tool-Assisted Speedrun）高精度逐帧录制与回放插件（v3.0.0），提供 `.STR` v2 二进制录制/回放、纯 `CUserCmd` + `ExPlay` 双模式回放、联机同步、自由视角与平滑过渡、Debug HUD、生还者出生坐标输出与 VScript 同步触发接口。

## 目录结构

```text
l4d2-speedrun-tas-tools/
├── README.md                                 # 项目总览与部署说明
├── USAGE.md                                  # 纯使用说明（命令、ConVar、菜单与 VScript 用法）
├── CHANGELOG.md                              # 版本变更记录
├── docs/                                     # 原理、架构与扩展文档
│   ├── playback-injection-architecture.md    # 逐帧注入管线原理、MR 对比与 .STR v2 格式规范
│   ├── str-guide.md                          # STR 综合参考指南
│   ├── st-api-reference.md                   # Speedrunner Tools API 参考
│   ├── speedrunner-tools-guide.md            # Speedrunner Tools 指南
│   ├── movement-reader-guide.md              # Movement Reader 指南
│   └── TODO.md                               # 已知限制与待办分析
├── gamedata/
│   └── st_signs.txt                          # TakeOverBot / GoAwayFromKeyboard 签名配置
├── scripting/
│   ├── l4d2_speedrun_tas_tools.sp            # 主插件入口（编译输出 plugins/l4d2_speedrun_tas_tools.smx）
│   └── STR/                                  # 内部功能模块（*.inc）
│       ├── STAPlayer.inc                     # 玩家状态集中管理
│       ├── ReplayFrame.inc                   # .STR v2 帧结构与标志位定义
│       ├── ReplayFileIO.inc                  # .STR v2 文件头校验与读写/分割
│       ├── ReplayRecording.inc               # 录制管线（含 OnPlayerRunCmdPost 补正）
│       ├── ReplayPlayback.inc                # 高精度回放注入管线、兜底门扫描、枪声补偿与 Debug HUD
│       ├── ReplayCommands.inc                # 控制台命令、游戏内菜单与轨迹绘制
│       ├── SurvivorPositions.inc             # 生还者出生坐标自动/手动输出
│       ├── ItemList.inc                      # 37 项武器与搬运物类名表
│       ├── Menus.inc                         # 主菜单枚举与辅助函数
│       ├── Formats.inc                       # 路径与聊天前缀宏
│       ├── Time.inc                          # 时间格式化工具
│       └── Vector.inc                        # 向量与线性插值工具
└── vscripts/
    ├── str_commands.nut                      # STR 同步控制 VScript 封装
    └── str_extensions.nut                    # 武器生成与传送触发扩展 VScript 工具
```

## 依赖、编译与部署

- **运行依赖**：SourceMod ≥ 1.10、`gamedata/st_signs.txt`（已移除无用的 `funcommands.games.txt` 依赖）。
- **可选联动插件**：[l4d2-route-control](../l4d2-route-control/)（已加载时在 `sm_str` 主菜单自动展示“随机路线控制(Route)”入口，未加载时自动隐藏）。
- **编译方式**（在 Monorepo 根目录执行）：
  ```powershell
  .\build.ps1 -Project l4d2-speedrun-tas-tools
  ```
- **部署路径**：
  - `plugins/l4d2_speedrun_tas_tools.smx` → `<L4D2>/left4dead2/addons/sourcemod/plugins/`（升级自旧版时请移除旧 `SpeedrunTastools.smx` 以免命令冲突）
  - `gamedata/st_signs.txt` → `<L4D2>/left4dead2/addons/sourcemod/gamedata/`
  - `vscripts/*.nut` → `<L4D2>/left4dead2/scripts/vscripts/`
- **版本兼容性提示**：v3.0.0 起 `.STR` 升级为带 16 字节校验头的 v2 二进制格式（20 cell/帧），不向后兼容旧版 v1 录像文件。

## 文档导航

- **快速上手与命令/ConVar/VScript 用法**：[USAGE.md](USAGE.md)
- **回放注入管线原理与 `.STR` v2 规范**：[docs/playback-injection-architecture.md](docs/playback-injection-architecture.md)
- **综合文档**：[docs/str-guide.md](docs/str-guide.md)
- **版本更新记录**：[CHANGELOG.md](CHANGELOG.md)
