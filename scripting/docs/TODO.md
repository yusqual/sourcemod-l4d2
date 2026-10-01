# STR 已知问题与修复计划

记录 STR 回放功能已知问题的调查结论与修复方案。已完成的问题与变更见 `CHANGELOG.md`。

---

## 1. 播放开火无弹道/弹痕（待修复）

**状态**：已调查，推荐方案已定，待实现
**关联**：与"播放开火无声"（已修复，见 CHANGELOG 2026-10）同源，属同一机制缺失的两面：声音已补播，特效未补。

### 1.1 现象

STR 播放中，播放玩家（真人客户端）使用枪械开火时：

- 有枪口焰（`m_bMuzzleFlash` 为网络同步属性，直接可见）；
- 有伤害（`FireBullets` 的伤害判定在服务端，权威生效）；
- 有补播枪声（4cb5993 之后）；
- **没有弹道（tracer）、没有弹痕（decal）、没有弹着烟尘/火花特效**；
- 其他玩家/旁观者看回放者开火时弹道弹痕正常。

### 1.2 根因

与枪声问题同源。服务端 `FireBullets` 对每发子弹完成伤害判定后，将弹道、弹痕贴花、弹着特效以临时实体（TE）广播给客户端，但接收者过滤器带**预测规则**（`UsePredictionRules`）：引擎假设开火者本人的客户端会通过**本地预测**渲染自己的开火特效（正常开火时客户端预测的 `FireBullets` 在本地完整跑一遍特效），因此把开火者本人从接收者中剔除。

掩码注入的开火，客户端没有预测这次射击：本地什么都不画，服务端 TE 又不含本人，于是本人看不到任何弹道/弹痕。其他客户端在接收者列表内，所以旁观者视角正常。

### 1.3 调查证据

1. **MR 的官方记录**：MR 更新日志 1.3.12（`tmp/Speedrunner Tools5.5.18/unlisted/sm_amovement_reader.sp` 第 35 行）完整原文：
   `03/06/2020 Version 1.3.12 – Fixed missing client-side fire sounds during playback. @TODO: Add bullet effects and other sounds?`
   ——MR 只修了声音，"bullet effects"（弹道/弹痕/弹着特效）是明确留下的 TODO。MR 的 `Event_WeaponFire`（第 820 行起）仅有 `playgamesound` 补播，无任何特效处理。
2. **武器脚本无 per-weapon 弹道特效**：提取基础包全部 `scripts/weapon_*.txt`，仅有 `MuzzleFlashEffect_1stPerson` / `MuzzleFlashEffect_3rdPerson` 枪口焰粒子定义，没有 TracerEffect 字段——弹道是引擎层处理的（`DispatchEffect "Tracer"` 一族），不走武器脚本。
3. **弹痕贴花按命中表面材质选择**：基础包 `materials/decals/` 下共 328 个贴花，concrete/metal/wood/tile/glass/plaster/sheetrock/asphalt 等表面各一套（如 `concrete1`、`metal01`、`wood1`、`glass/shot1`）。服务端发贴花 TE 时已按 trace 结果选好贴花索引，客户端只负责画。
4. **伤害与特效路径分离**：伤害判定纯服务端；特效（弹道/贴花/烟尘/弹着音效）走 TE/`EmitSound` 广播且带预测规则——这解释了"有伤害但没弹道弹痕"。

### 1.4 修复方案

#### 方案 A：TE 钩子重发（推荐）

**原理**：服务端本来就在向外广播正确的特效 TE（只是不含本人）。用 sdktools 的 `AddTempEntHook` 挂钩子弹相关 TE，在回调里用 `TE_ReadNum` / `TE_ReadFloat` / `TE_ReadVector` 读出该 TE 的完整数据，`TE_Start` + `TE_Write*` 原样重建，再用 `TE_SendToClient` 补发给开火者本人。服务端算什么就补什么，零信息损失。

- **候选 TE 名单**（进游戏验证后收敛）：`World Decal`（弹痕贴花）、`EffectDispatch`（弹道/弹着烟尘，效果名 `Tracer` / `Impact`）、`Metal Sparks`、`Sparks`、`Armor Ricochet`、`Smoke`、`Dust`。
- **归属判定**：`HandleReplayPlayback`（RunCmd 阶段）发现本帧掩码含 IN_ATTACK 且当前武器为枪械时，记录"本 tick 特效归属者 = client"。该次射击的 TE 在同一 tick 内发出（ItemPostFrame 晚于 RunCmd），按时钟窗匹配。可复用/并列于现有的 `g_bReplayOwnFireInput` 采集点。
- **优点**：
  - 与服务端实际弹道**逐发一致**：每颗弹丸的散布落点、按表面选好的贴花索引全部精确；
  - 霰弹枪多弹丸自动正确（MR 的声音方案跳过了霰弹枪，此方案无需跳过）；
  - 弹着音效（见 2.2）如需顺带修复，同属 TE 重建范畴可一并评估。
- **风险/实施注意**：
  - L4D2 实际使用的 TE 名需进游戏验证一轮：先挂候选名单并打日志（可挂 Debug HUD 或临时命令），确认各武器开火时实际发出哪些 TE，再收敛名单。`AddTempEntHook` 对不存在的 TE 名会报错，需逐个容错。
  - 多人同一 tick 开火时存在归属误判的理论边缘，可用"TE 位置与归属者枪口距离"校验缓解。
  - `EffectDispatch` 字段较多（`m_vStart` / `m_vOrigin` / EffectName 等），重建时逐一核对属性名。

#### 方案 B：手动重绘制（备选，自包含）

**原理**：`weapon_fire` 事件（掩码注入、真人客户端）时，从 `GetClientEyePosition` 沿 `GetClientEyeAngles` 重新 `TR_TraceRayFilter`，将弹道 + 贴花手动补发给本人。

- **缺点**：
  - 无散布：重绘射线落在弹锥中心，移动射击/霰弹枪场景下与实际弹着点偏差明显；
  - 贴花需自建 表面名（`TR_GetSurfaceName`）→ 贴花索引 的映射表（对应 1.3 证据 3 的贴花清单）；
  - 弹道起点只能近似（精确枪口附件位置需 gamedata SDKCall `GetAttachment`）。
- **适用场景**：仅当方案 A 的进游戏验证成本不可接受时作为降级选择。

### 1.5 游戏文件核实方法备忘

本次调查依赖从本机游戏文件提取数据，方法记录如下（后续验证 TE 名/贴花/音效可复用）：

- 游戏根目录：`D:\SteamLibrary\steamapps\common\Left 4 Dead 2`，内容在 `left4dead2/pak01_dir.vpk`（基础）与 `left4dead2_dlc1/2/3/pak01_dir.vpk`（DLC）中；
- `bin\vpk.exe x` 直接提取会输出全零文件（数据在 pak01_XXX 分块归档中），需自行解析 VPK 目录树（signature `0x55aa1234`，v1 格式）定位分块后读取；
- 武器脚本：`scripts/weapon_*.txt`（M60 在 dlc3）；音效脚本：`scripts/game_sounds_weapons.txt`（基础，含 CSS 武器的 `Weapon_MP5Navy.Single` 等）与 dlc2 的 `scripts/game_sounds_weapons_dlc2.txt`（含 `M60.Fire`）。

---

## 2. 其他已知限制（低优先级）

### 2.1 播放结束最后一发枪声可能漏补

`HandleReplayPlayback` 的结束检测在 `weapon_fire` 事件到达前就重置了回放状态（`Player_ResetAllReplayState`），事件回调中 `Player_GetIsPlayingReplay` 已为 false，导致播放结束那一 tick 的最后一发不补播枪声。单发边缘情况，与 MR 行为一致，已在 `Event_STR_WeaponFire` 注释中记录。若实现方案 A，TE 钩子的归属判定同样受此影响，可顺带评估（如结束检测前延迟一 tick 重置）。

### 2.2 弹着音效缺失

子弹击中表面的音效（"whack" 声）与弹道/弹痕同走 `EmitSound` + 预测规则路径，本人同样听不到。若按方案 A 修复弹道/弹痕，可评估是否顺带补播；若方案 B 则需按命中表面手选音效，成本较高。

### 2.3 连跳播放时门交互概率性失败（已调查，待定方案）

**现象**（实测）：fake client 正常走路播放开门没问题；带入连跳后概率性开不了门（测两扇门，第一扇开了第二扇没开）。

**分析**：fake client 的 use 触发沿来自全掩码赋值（`buttons = frameinfo[FRAME_Buttons]`，同帧、因果与录制一致），`ClientCommand "+use"`（ibuttonsEx）只是把脉冲延展 1 tick，不改变触发沿位置——触发时刻是对的。但判定瞬间的**物理位置**存在重现误差：播放时的移动由 TeleportEntity 速度 + wishvel 注入经引擎物理积分重现，与录制时的真实物理并不逐 tick 相等。走路（220u/s、全程地面）误差趋近 0；连跳速度更高、跳跃帧受重力/跳跃冲量影响积分误差放大，判定瞬间偏离录像按 E 的位置数个单位——恰好在门可用范围边缘或落地帧边界时 `FindUseEntity` 落空，表现为概率性失败。真人客户端掩码路径同帧化后（见 CHANGELOG 2026-10）残留同样的物理重现误差，只是触发因果已对齐。

**待定修复方向**：让门交互不依赖物理重现精度——播放中检测 use 触发沿（本帧含 IN_USE 且上一帧不含）时，主动做一次服务端 use 扫描（从眼睛位置沿视角 trace + 粗 hull），命中 `prop_door_rotating` 时直接 `PlayerOpen`/`PlayerClose`，即把现有 `Event_PlayerUse` 的门 workaround 从"事件后补救"扩展为"触发沿主动扫描"，fake/真人客户端统一生效。副作用范围（误开其他可用品）需要评估。
