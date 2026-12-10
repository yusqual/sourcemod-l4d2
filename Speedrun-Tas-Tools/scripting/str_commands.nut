//Squirrel
// STR VScript API 封装。完整文档见 scripting/docs/str-guide.md

// 清理上一轮遗留的 STR 回调，避免脚本移除函数后 mp_restartgame 仍保留旧定义
if ("OnPlayTick" in getroottable()) delete getroottable()["OnPlayTick"];
if ("OnPlayTickEnd" in getroottable()) delete getroottable()["OnPlayTickEnd"];
if ("OnRecordTick" in getroottable()) delete getroottable()["OnRecordTick"];

//====================================================================
// 基础操作（同步 — Convars.SetValue → HookConVarChange）
//====================================================================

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

//============================================================
//============================================================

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

//============================================================
//============================================================

::ST_STR_Save <- function(hPlayer = null)
{
    if (hPlayer == null) hPlayer = PlayerInstanceFromIndex(1);
    if (!IsPlayer(hPlayer)) return;
    Convars.SetValue("str_trigger_save", hPlayer.GetEntityIndex());
}

//============================================================
//============================================================

::ST_STR_Pause <- function(hPlayer = null)
{
    if (hPlayer == null) hPlayer = PlayerInstanceFromIndex(1);
    if (!IsPlayer(hPlayer)) return;
    Convars.SetValue("str_trigger_pause", hPlayer.GetEntityIndex());
}

//============================================================
//============================================================

::ST_STR_UnPause <- function(hPlayer = null)
{
    if (hPlayer == null) hPlayer = PlayerInstanceFromIndex(1);
    if (!IsPlayer(hPlayer)) return;
    Convars.SetValue("str_trigger_unpause", hPlayer.GetEntityIndex());
}

//============================================================
//============================================================

::ST_STR_SwitchSlot <- function(hPlayer = null, iSlot = 1)
{
    if (hPlayer == null) hPlayer = PlayerInstanceFromIndex(1);
    if (!IsPlayer(hPlayer) || iSlot < 1 || iSlot > 5) return;
    Convars.SetValue("str_trigger_switchslot", hPlayer.GetEntityIndex() + ";" + iSlot);
}

//============================================================
//============================================================

::ST_STR_LoadFile <- function(hPlayer, sFileName)
{
    if (hPlayer == null) hPlayer = PlayerInstanceFromIndex(1);
    if (!IsPlayer(hPlayer)) return;
    if (sFileName == null || sFileName == "") return;
    Convars.SetValue("str_trigger_load", hPlayer.GetEntityIndex() + ";" + sFileName);
}

//============================================================
//============================================================

/**
 * @brief 触发指定 targetname 的地图 logic_relay（同步执行）。
 *
 * @param sRelayName 目标 logic_relay 的 targetname。
 */
::ST_STR_Relay <- function(sRelayName)
{
    if (sRelayName == null || sRelayName == "") return;
    Convars.SetValue("str_trigger_relay", sRelayName);
}

/**
 * @brief 立即触发并固定当前地图指定的随机路线控制器分支（重开后同样自动生效）。
 *
 * @param sController 路线控制器 targetname（如 "case_maze_config"）或 1-based 序号。
 * @param xBranch     分支标识：1-based 序号、输出名（如 "Case02"/"OnLessThan"）、Case 值或标签子串。
 */
::ST_STR_Route <- function(sController, xBranch)
{
    if (sController == null || xBranch == null) return;
    Convars.SetValue("str_trigger_route", sController.tostring() + ";" + xBranch.tostring());
}

/**
 * @brief 仅固定当前地图指定的随机路线分支（不立即触发，下一次重开或到达判定点时自动生效）。
 *
 * @param sController 路线控制器 targetname 或 1-based 序号。
 * @param xBranch     分支标识（序号 / 输出名 / Case 值 / 标签子串）。
 */
::ST_STR_RoutePin <- function(sController, xBranch)
{
    if (sController == null || xBranch == null) return;
    Convars.SetValue("str_trigger_route", "pin;" + sController.tostring() + ";" + xBranch.tostring());
}

/**
 * @brief 仅立即触发指定随机路线分支（不设置开局固定）。
 *
 * @param sController 路线控制器 targetname 或 1-based 序号。
 * @param xBranch     分支标识（序号 / 输出名 / Case 值 / 标签子串）。
 */
::ST_STR_RouteFire <- function(sController, xBranch)
{
    if (sController == null || xBranch == null) return;
    Convars.SetValue("str_trigger_route", "fire;" + sController.tostring() + ";" + xBranch.tostring());
}

/**
 * @brief 清除指定路线控制器下所有 point_template 生成的路线阻挡实体（全开路线）。
 *
 * @param sController 路线控制器 targetname 或 1-based 序号。
 */
::ST_STR_RouteOpenAll <- function(sController)
{
    if (sController == null || sController == "") return;
    Convars.SetValue("str_trigger_route", "openall;" + sController.tostring());
}

/**
 * @brief 解除当前地图指定控制器或全部控制器的路线固定状态。
 *
 * @param sController 控制器 targetname 或序号；传 null 或空串表示解除全部固定。
 */
::ST_STR_RouteUnpin <- function(sController = null)
{
    if (sController == null || sController == "")
        Convars.SetValue("str_trigger_route", "unpin");
    else
        Convars.SetValue("str_trigger_route", "unpin;" + sController.tostring());
}

//====================================================================
// 设置 ConVars（同步）
//====================================================================

::ST_STR_SetPlayToRecord <- function(bEnable = true)
{
    Convars.SetValue("sm_replaytorecord", bEnable ? "1" : "0");
}

//============================================================

::ST_STR_SetOnlySetVel <- function(bEnable = true)
{
    Convars.SetValue("str_onlysetvel", bEnable ? "1" : "0");
}

//============================================================

::ST_STR_SetShowFrame <- function(bEnable = true)
{
    Convars.SetValue("sm_showframe", bEnable ? "1" : "0");
}

//============================================================

::ST_STR_SetReplayDebug <- function(bEnable = true)
{
    Convars.SetValue("sm_replaydebug", bEnable ? "1" : "0");
}

//============================================================

::ST_STR_SetPlayWhenIncapped <- function(bEnable = true)
{
    Convars.SetValue("sm_replay_incapacitated", bEnable ? "1" : "0");
}

//============================================================

::ST_STR_SetPosMap <- function(x, y, z)
{
    if (x == null) x = 0.0;
    if (y == null) y = 0.0;
    if (z == null) z = 0.0;
    Convars.SetValue("str_posmap_x", x.tostring());
    Convars.SetValue("str_posmap_y", y.tostring());
    Convars.SetValue("str_posmap_z", z.tostring());
}
