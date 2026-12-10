# L4D2 Speedrun TAS Tools (`l4d2-speedrun-tas-tools`)

Left 4 Dead 2 速跑 TAS（Tool-Assisted Speedrun）回放与辅助插件，提供逐帧录制/回放（`.STR`）、联机同步、视角平滑、Debug HUD、生还者出生坐标输出与 VScript 同步触发接口。

## 目录结构

```text
l4d2-speedrun-tas-tools/
├── README.md
├── CHANGELOG.md
├── docs/                                # 详细使用与 API 文档
│   ├── str-guide.md                     # STR 完整使用指南
│   ├── st-api-reference.md              # Speedrunner Tools API 参考
│   ├── speedrunner-tools-guide.md       # Speedrunner Tools 指南
│   ├── movement-reader-guide.md         # Movement Reader 指南
│   └── TODO.md                          # 已知限制与待办分析
├── gamedata/
│   └── st_signs.txt                     # TakeOverBot / GoAwayFromKeyboard 签名配置
├── scripting/
│   ├── SpeedrunTastools.sp              # 主插件入口（编译输出 plugins/SpeedrunTastools.smx）
│   └── STR/                             # 内部功能模块（*.inc）
└── vscripts/
    ├── str_commands.nut                 # STR 同步控制 VScript 封装
    └── str_extensions.nut               # 武器生成等扩展 VScript 工具
```

## 依赖与编译

- **运行依赖**：SourceMod ≥ 1.10、`gamedata/st_signs.txt`、SourceMod 自带 `funcommands.games.txt`。
- **可选联动插件**：[l4d2-route-control](../l4d2-route-control/)（已加载时会在 `sm_str` 主菜单自动显示“随机路线控制(Route)”入口，未加载时自动隐藏，互不强依赖）。
- **编译方式**（在 Monorepo 根目录执行）：
  ```powershell
  .\build.ps1 -Project l4d2-speedrun-tas-tools
  ```
- **部署路径**：
  - `plugins/SpeedrunTastools.smx` → `<L4D2>/left4dead2/addons/sourcemod/plugins/`
  - `gamedata/st_signs.txt` → `<L4D2>/left4dead2/addons/sourcemod/gamedata/`
  - `vscripts/*.nut` → `<L4D2>/left4dead2/scripts/vscripts/`

## 文档

- 完整使用说明见 [docs/str-guide.md](docs/str-guide.md)
- 变更记录见 [CHANGELOG.md](CHANGELOG.md)
