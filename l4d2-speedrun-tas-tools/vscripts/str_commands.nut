//Squirrel
// STR VScript API 封装。完整文档见 l4d2-speedrun-tas-tools/docs/str-guide.md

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

// 随机路线控制（ST_STR_Route* / ST_STR_Relay）已独立拆分至
// l4d2-route-control/vscripts/route_control.nut，如需使用请 IncludeScript("route_control");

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
