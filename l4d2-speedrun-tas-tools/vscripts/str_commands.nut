//Squirrel
// STR VScript API 封装。使用方法见 l4d2-speedrun-tas-tools/USAGE.md

// 清理上一轮遗留的 STR 回调，避免脚本移除函数后 mp_restartgame 仍保留旧定义
if ("OnPlayTick" in getroottable()) delete getroottable()["OnPlayTick"];
if ("OnPlayTickEnd" in getroottable()) delete getroottable()["OnPlayTickEnd"];
if ("OnRecordTick" in getroottable()) delete getroottable()["OnRecordTick"];

//====================================================================
// 基础操作（同步 — Convars.SetValue -> HookConVarChange）
//====================================================================

/**
 * @brief 同步控制指定玩家的录制、回放或重置状态。
 *
 * @param[in] hPlayer  目标玩家实体句柄；为 null 时默认取主机（PlayerInstanceFromIndex(1)）。
 * @param[in] eMode    操作模式：0 = 开始录制，1 = 开始播放，2 = 重置/停止。
 */
::ST_STR <- function(hPlayer = null, eMode = 0)
{
    if (hPlayer == null) hPlayer = PlayerInstanceFromIndex(1);
    if (!IsPlayer(hPlayer)) return;

    if (eMode == 0)           // 录制
        Convars.SetValue("str_trigger_record", hPlayer.GetEntityIndex());
    else if (eMode == 1)      // 播放
        Convars.SetValue("str_trigger_play", hPlayer.GetEntityIndex());
    else if (eMode == 2)      // 重置/停止
        Convars.SetValue("str_trigger_reset", hPlayer.GetEntityIndex());
    else
        printl("[ST_STR] Unknown mode: " + eMode + " (0=Record, 1=Play, 2=Reset)");
}

/**
 * @brief 停止并重置指定玩家（或全部玩家）的 Replay 状态。
 *
 * @param[in] hPlayer  目标玩家实体句柄；为 null 时停止当前地图内所有玩家。
 */
::ST_STRStop <- function(hPlayer = null)
{
    if (IsPlayer(hPlayer))
        return Convars.SetValue("str_trigger_reset", hPlayer.GetEntityIndex());
    hPlayer = null;
    while ((hPlayer = Entities.FindByClassname(hPlayer, "player")) != null)
    {
        Convars.SetValue("str_trigger_reset", hPlayer.GetEntityIndex());
    }
}

/**
 * @brief 将指定玩家当前录制的动作保存为 .STR v2 文件。
 *
 * @param[in] hPlayer  目标玩家实体句柄；为 null 时默认取主机。
 */
::ST_STR_Save <- function(hPlayer = null)
{
    if (hPlayer == null) hPlayer = PlayerInstanceFromIndex(1);
    if (!IsPlayer(hPlayer)) return;
    Convars.SetValue("str_trigger_save", hPlayer.GetEntityIndex());
}

/**
 * @brief 暂停指定玩家的回放。
 *
 * @param[in] hPlayer  目标玩家实体句柄；为 null 时默认取主机。
 */
::ST_STR_Pause <- function(hPlayer = null)
{
    if (hPlayer == null) hPlayer = PlayerInstanceFromIndex(1);
    if (!IsPlayer(hPlayer)) return;
    Convars.SetValue("str_trigger_pause", hPlayer.GetEntityIndex());
}

/**
 * @brief 取消指定玩家的暂停状态并恢复回放。
 *
 * @param[in] hPlayer  目标玩家实体句柄；为 null 时默认取主机。
 */
::ST_STR_UnPause <- function(hPlayer = null)
{
    if (hPlayer == null) hPlayer = PlayerInstanceFromIndex(1);
    if (!IsPlayer(hPlayer)) return;
    Convars.SetValue("str_trigger_unpause", hPlayer.GetEntityIndex());
}

/**
 * @brief 切换指定玩家的武器槽位。
 *
 * @param[in] hPlayer  目标玩家实体句柄；为 null 时默认取主机。
 * @param[in] iSlot    武器槽位编号（1~5：主武器/副武器/投掷物/医疗包/药丸）。
 */
::ST_STR_SwitchSlot <- function(hPlayer = null, iSlot = 1)
{
    if (hPlayer == null) hPlayer = PlayerInstanceFromIndex(1);
    if (!IsPlayer(hPlayer) || iSlot < 1 || iSlot > 5) return;
    Convars.SetValue("str_trigger_switchslot", hPlayer.GetEntityIndex() + ";" + iSlot);
}

/**
 * @brief 为指定玩家同步加载当前地图目录下的 .STR v2 文件。
 *
 * @param[in] hPlayer    目标玩家实体句柄；为 null 时默认取主机。
 * @param[in] sFileName  .STR 文件名（不含目录路径，例如 "B2.STR"）。
 */
::ST_STR_LoadFile <- function(hPlayer, sFileName)
{
    if (hPlayer == null) hPlayer = PlayerInstanceFromIndex(1);
    if (!IsPlayer(hPlayer)) return;
    if (sFileName == null || sFileName == "") return;
    Convars.SetValue("str_trigger_load", hPlayer.GetEntityIndex() + ";" + sFileName);
}

/**
 * @brief 开启或关闭指定玩家的外部脚本自由视角覆盖。
 *
 * 开启后插件不再覆盖该玩家的 pl.v_angle（允许外部 Think 脚本控制瞄准），同时保持
 * wishangles 按录像方向注入以维持原运动路线。
 *
 * @param[in] hPlayer  目标玩家实体句柄；为 null 时默认取主机。
 * @param[in] bEnable  true 开启自由视角覆盖，false 恢复录像视角锁定。
 */
::ST_STR_SetFreeAngle <- function(hPlayer = null, bEnable = true)
{
    if (hPlayer == null) hPlayer = PlayerInstanceFromIndex(1);
    if (!IsPlayer(hPlayer)) return;
    Convars.SetValue("str_trigger_freeangle", hPlayer.GetEntityIndex() + ";" + (bEnable ? "1" : "0"));
}

// 随机路线控制（ST_STR_Route* / ST_STR_Relay）已独立拆分至
// l4d2-route-control/vscripts/route_control.nut，如需使用请 IncludeScript("route_control");

//====================================================================
// ConVar 开关设置（同步）
//====================================================================

/**
 * @brief 设置是否启用逐帧坐标/速度纠偏模式（str_explay）。
 *
 * @param[in] bEnable  true（1）= ExPlay 模式，false（0）= 仅首帧定位的纯输入模式。
 */
::ST_STR_SetExPlay <- function(bEnable = true)
{
    Convars.SetValue("str_explay", bEnable ? "1" : "0");
}

/**
 * @brief 设置到达 StopFrame 时是否自动由回放转为录制（sm_replaytorecord）。
 *
 * @param[in] bEnable  true 开启，false 关闭。
 */
::ST_STR_SetPlayToRecord <- function(bEnable = true)
{
    Convars.SetValue("sm_replaytorecord", bEnable ? "1" : "0");
}

/**
 * @brief 设置仅速度回放模式（str_onlysetvel），不覆写坐标与视角。
 *
 * @param[in] bEnable  true 开启，false 关闭。
 */
::ST_STR_SetOnlySetVel <- function(bEnable = true)
{
    Convars.SetValue("str_onlysetvel", bEnable ? "1" : "0");
}

/**
 * @brief 设置是否在屏幕中央显示回放帧数与计时（sm_showframe）。
 *
 * @param[in] bEnable  true 显示，false 隐藏。
 */
::ST_STR_SetShowFrame <- function(bEnable = true)
{
    Convars.SetValue("sm_showframe", bEnable ? "1" : "0");
}

/**
 * @brief 设置轨迹绘制全局透视开关（sm_replaydebug）。
 *
 * @param[in] bEnable  true 开启透视，false 遵守深度遮挡。
 */
::ST_STR_SetReplayDebug <- function(bEnable = true)
{
    Convars.SetValue("sm_replaydebug", bEnable ? "1" : "0");
}

/**
 * @brief 设置玩家倒地状态下是否继续回放（sm_replay_incapacitated）。
 *
 * @param[in] bEnable  true 允许倒地继续回放，false 倒地时暂停。
 */
::ST_STR_SetPlayWhenIncapped <- function(bEnable = true)
{
    Convars.SetValue("sm_replay_incapacitated", bEnable ? "1" : "0");
}

/**
 * @brief 设置坐标映射轨迹绘制的偏移向量（str_posmap_x/y/z）。
 *
 * @param[in] x  X 轴坐标偏移量（null 按 0.0 处理）。
 * @param[in] y  Y 轴坐标偏移量（null 按 0.0 处理）。
 * @param[in] z  Z 轴坐标偏移量（null 按 0.0 处理）。
 */
::ST_STR_SetPosMap <- function(x, y, z)
{
    if (x == null) x = 0.0;
    if (y == null) y = 0.0;
    if (z == null) z = 0.0;
    Convars.SetValue("str_posmap_x", x.tostring());
    Convars.SetValue("str_posmap_y", y.tostring());
    Convars.SetValue("str_posmap_z", z.tostring());
}
