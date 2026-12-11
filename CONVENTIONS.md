# Monorepo 开发与目录规范（CONVENTIONS.md）

本文档定义 `SourceMod` Monorepo 的目录结构、共享 SDK 管理、统一编译方式、文档与配套 VScript 路径约定。  
**所有新建插件及从既有项目拆分出的独立插件，必须严格遵守本规范。**

> 代码注释规范（中文 Doxygen）请同步遵守 [AGENTS.md](AGENTS.md)。

---

## 1. Monorepo 顶层目录结构

```text
SourceMod/
├── .git/                     # 唯一的顶层 Git 仓库（禁止在子目录嵌套独立 .git）
├── .gitignore                # 顶层通用忽略规则（.smx / plugins/ / compiled/ / ENVIRONMENTS.md 等）
├── AGENTS.md                 # AI 与开发者通用编码/注释规范入口
├── CONVENTIONS.md            # 本文档：Monorepo 结构、构建与路径规范
├── ENVIRONMENTS.md           # 本机游戏/源码路径配置（本地私有，已被 Git 忽略）
├── build.ps1                 # 统一编译脚本
├── sdk/                      # 顶层共享 SourceMod SDK（唯一一份工具链）
│   ├── spcomp.exe            # SourcePawn 编译器
│   ├── compile.exe           # 批处理编译工具
│   └── include/              # SourceMod 官方头文件与公共第三方头文件（如 left4dhooks、multicolors）
└── <plugin-project>/         # 各个独立的插件子项目目录
```

### 顶层目录约束

1. **禁止重复存放 SDK**：任何子项目不得在自身目录内复制 `spcomp.exe`、`compile.exe` 或 SourceMod 官方 / 公共第三方 `.inc` 头文件；统一维护于顶层 `sdk/`。
2. **禁止提交编译产物与本机私有文件**：`.smx`、`plugins/`、`compiled/`、`compile.dat`、`bak/`、`tmp/`、`ENVIRONMENTS.md` 均不纳入版本控制。
3. **子项目目录命名**：新建子项目推荐使用全小写连字符（`kebab-case`），语义明确且简短，例如 `l4d2-route-control/`、`l4d2-nodraw-brush/`。

---

## 2. 新插件标准目录结构

每个独立插件子项目按职责分层组织，结构与部署目标路径对应如下：

```text
<plugin-project>/
├── README.md                     # 【必填】插件简介、依赖、编译与部署步骤
├── USAGE.md                      # 【必填】纯使用说明文档（仅展示命令、ConVar、配套脚本等使用方法，不写背景与原理）
├── CHANGELOG.md                  # 【推荐】版本变更记录（Keep a Changelog 风格）
├── docs/                         # 【按需】扩展文档目录（背景设计、实现原理、开发 API 说明等）
│   ├── architecture.md           #   原理与架构说明（按需）
│   └── ...
├── scripting/                    # 【必填】仅存放 SourcePawn 源码，禁止混放文档和 .nut 脚本
│   ├── <plugin_name>.sp          #   主插件入口文件（小写下划线命名，如 l4d2_route_control.sp）
│   ├── <module_dir>/             #   【按需】复杂插件内部拆分模块（*.inc，仅供本插件内部引用）
│   └── include/                  #   【按需】本插件对外暴露的公共接口头文件（*.inc，供其他插件软联动）
├── vscripts/                     # 【按需】插件配套的 L4D2 VScript（.nut）封装脚本
│   ├── <plugin>_commands.nut     #   正式分发的 VScript API 封装（部署至 left4dead2/scripts/vscripts/）
│   └── examples/                 #   【按需】地图演示/示例脚本（如 c5m3_cemetery.nut），不作为核心库分发
├── gamedata/                     # 【按需】签名与偏移配置（部署至 addons/sourcemod/gamedata/）
├── configs/                      # 【按需】插件配置文件（部署至 addons/sourcemod/configs/）
├── translations/                 # 【按需】多语言短语文件（部署至 addons/sourcemod/translations/）
├── cfg/                          # 【按需】默认 ConVar 预设配置（部署至 cfg/sourcemod/）
├── tools/                        # 【按需】插件专属辅助脚本（文档生成、数据提取、打包脚本等）
└── plugins/                      # 【自动生成】编译输出目录（*.smx，Git 忽略；部署至 addons/sourcemod/plugins/）
```

> 现有插件子项目（`l4d2-speedrun-tas-tools/`、`l4d2-route-control/`、`l4d2-nodraw-brush/`）的基础目录分层已对齐本规范；新建与后续维护的插件均须严格提供 `USAGE.md`。

---

## 3. 文档路径与编写要求

| 文档类型 | 规范路径 | 说明 |
|---|---|---|
| 项目总览 / 部署说明 | `<plugin-project>/README.md` | 每个插件子项目必须具备，列出插件简介、依赖、编译、部署路径及 `USAGE.md` 入口链接 |
| **使用说明文档** | `<plugin-project>/USAGE.md` | **【必填】**仅展示插件使用方法（控制台命令、ConVar、菜单、配套脚本用法等），不写插件背景与实现原理 |
| 版本更新记录 | `<plugin-project>/CHANGELOG.md` | 统一放子项目根目录，禁止在 `scripting/` 下建 `changelog.txt` |
| 扩展文档 / 原理 / API 文档 | `<plugin-project>/docs/*.md` | 按需存放背景介绍、设计原理、开发参考等，统一使用小写连字符命名（如 `architecture.md`、`api-reference.md`） |

### 使用说明文档（`USAGE.md`）编写规范

1. **每个插件必填**：任何插件子项目在创建时都必须提供 `<plugin-project>/USAGE.md`。
2. **只写使用方法相关内容**：聚焦于用户实际操作与调用方式，按插件具备的功能选择性包含：
   - **控制台命令**：命令名称、参数格式、权限要求与常用示例；
   - **ConVar 配置**：变量名、默认值、取值范围及效果说明；
   - **游戏内菜单 / 交互操作**：触发命令、菜单项含义与操作流程（如有）；
   - **配套脚本用法**：如 `vscripts/` 封装脚本的加载方式、可调用函数签名、参数说明与调用示例，以及 `tools/` 工具的执行命令（如有）；
   - **配置文件格式**：`configs/` 或 `cfg/` 下配置文件的结构与示例（如有）。
3. **禁止写入背景与原理**：**不得**在 `USAGE.md` 中编写插件背景、开发动机、底层实现原理、BSP/源码架构分析或历史演进等非使用类内容；如有必要说明这些内容，应放入 `README.md` 或 `docs/*.md`。
4. **与代码同步更新**：新增、变更或移除任何命令、ConVar、菜单项或配套脚本接口时，必须同步更新 `USAGE.md`。

### 通用文档约束

1. **严禁将文档放入 `scripting/`**：禁止再出现 `scripting/docs/` 或 `scripting/changelog.txt`。
2. **统一 Markdown（UTF-8）**：文档源文件统一使用 `.md` 维护；避免把可由 Markdown 导出的 `.pdf` 提交到 Git 仓库（如需分发 PDF，请在 Release 附件中提供）。
3. **函数级注释**：所有函数定义前必须附带中文 Doxygen 注释块（详见 [AGENTS.md](AGENTS.md)）。

---

## 4. 配套封装脚本（VScript 等）路径要求

许多 L4D2 插件会提供配套的 Squirrel（`.nut`）脚本，通过 `Convars.SetValue()` 等机制与 SourceMod 插件同步交互。

| 脚本类型 | 规范路径 | 游戏部署目标路径 |
|---|---|---|
| 正式 API 封装库 | `<plugin-project>/vscripts/<name>.nut` | `<L4D2>/left4dead2/scripts/vscripts/` |
| 子模块 VScript | `<plugin-project>/vscripts/<subdir>/<name>.nut` | `<L4D2>/left4dead2/scripts/vscripts/<subdir>/` |
| 地图/场景示例脚本 | `<plugin-project>/vscripts/examples/<map>.nut` | 仅作参考或按需拷贝至 `scripts/vscripts/` |
| 构建/文档等本地工具脚本 | `<plugin-project>/tools/` | 不部署至游戏目录 |

### 脚本约束

1. **源码与脚本分离**：严禁将 `.nut` 脚本直接混放在 `scripting/` 源码目录中。
2. **命名清晰**：对外封装脚本建议以插件前缀命名（如 `route_control.nut`、`str_commands.nut`），避免与游戏原生脚本或第三方 VPK 脚本重名冲突。
3. **与源码同步维护**：修改插件的 ConVar 触发协议或命令参数时，应同步更新对应 `vscripts/` 下的封装函数、`USAGE.md` 中的脚本用法说明（以及 `docs/` 中的详细 API 说明，如有）。

---

## 5. 头文件与跨插件依赖管理

Monorepo 中的 `.inc` 头文件按作用域分为三层，编译时按以下优先级搜索：

1. **当前插件对外接口头文件**：`<current-project>/scripting/include/*.inc`
2. **其他子项目对外接口头文件**：`<other-project>/scripting/include/*.inc`（用于跨插件软联动）
3. **顶层共享 SDK 头文件**：`sdk/include/*.inc`（SourceMod 官方 + 第三方公共库）
4. **当前插件内部模块头文件**：`<current-project>/scripting/<module_dir>/*.inc`（使用双引号相对路径 `#include "<module_dir>/Foo.inc"`）

### 跨插件可选联动规范（软依赖）

当插件 A 希望在插件 B 存在时提供联动入口（例如在主菜单展示入口），但双方又能独立运行时：

1. 插件 B 通过 `RegPluginLibrary("<lib_name>")` 注册库，并将对外 Native/Forward 声明写入 `<project-b>/scripting/include/<lib_name>.inc`（包含 `SharedPlugin __pl_<lib_name>` 与 `MarkNativeAsOptional`）。
2. 插件 A 使用 `#include <<lib_name>>`，运行时通过 `LibraryExists("<lib_name>")` 判断插件 B 是否加载，禁止反向硬耦合。
3. 所有 `.inc` 文件必须包含 Include Guard：
   ```sourcepawn
   #if defined MY_MODULE_INCLUDED
       #endinput
   #endif
   #define MY_MODULE_INCLUDED
   ```

---

## 6. 统一编译方式

所有编译均在 Monorepo 根目录 `SourceMod/` 下通过 [build.ps1](build.ps1) 执行：

```powershell
# 1. 编译 Monorepo 中所有子项目的插件
.\build.ps1

# 2. 仅编译指定子项目下的全部插件
.\build.ps1 -Project l4d2-speedrun-tas-tools

# 3. 仅编译单个指定的 .sp 源文件
.\build.ps1 -Target l4d2-speedrun-tas-tools\scripting\SpeedrunTastools.sp
```

### 编译行为说明

- **源文件发现**：自动扫描每个子项目 `<project>/scripting/*.sp`，并跳过 `sdk/` 目录及 `*_old.sp` 历史备份文件。
- **头文件装配**：自动向 `sdk/spcomp.exe` 传入当前项目 `scripting/include`、其他子项目 `scripting/include`、顶层 `sdk/include` 及当前 `scripting/` 目录。
- **产物输出**：自动创建 `<project>/plugins/` 并输出 `<project>/plugins/<basename>.smx`。

### 手动调用 `spcomp.exe`（仅排错或特殊场景）

```powershell
.\sdk\spcomp.exe <project>\scripting\<plugin>.sp `
    -i<project>\scripting\include `
    -isdk\include `
    -i<project>\scripting `
    -o<project>\plugins\<plugin>.smx
```

### IDE（VS Code）推荐配置

建议直接将 Monorepo 根目录 `C:\Users\Ausnty\Home\Code\SourceMod` 作为工作区打开，并在 SourcePawn 扩展配置中将 include 路径指向 `${workspaceFolder}/sdk/include`（以及需要跳转的子项目 `scripting/include`），即可在全部子项目中共享代码补全与定义跳转。

---

## 7. 编码与 Git 提交约定

### SourcePawn 代码基本约定

- 缩进统一使用 **4 空格**，禁止使用 Tab。
- 新建插件必须在文件顶部声明：
  ```sourcepawn
  #pragma semicolon 1
  #pragma newdecls required
  ```
- 临时或历史备份文件不要提交进 Git；历史参考依赖 Git 版本记录而非 `*_old.sp` / `bak/`。

### Git Commit 规范

采用 Conventional Commits 格式，并通过 Scope 标明所属子项目或顶层模块：

```text
<type>(<scope>): <简明中文摘要>
```

- 常用 `type`：`feat`、`fix`、`refactor`、`docs`、`chore`、`perf`
- 常用 `scope`：
  - 子项目缩写或目录名，如 `STR`、`route-control`、`nodraw-brush`
  - 顶层变更使用 `repo`、`sdk`、`build`
- 示例：
  - `feat(route-control): 新增随机路线控制独立插件`
  - `fix(STR): 修复录制切换回放时的视角插值跳变`
  - `chore(sdk): 升级 SourceMod 头文件至 1.12`
  - `docs(repo): 补充 Monorepo 目录与编译规范`
