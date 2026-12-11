//SourcePawn

/**
 * @file l4d2_speedrun_tas_tools.sp
 * @brief L4D2 Speedrun TAS Tools (v3.0.0) 主插件入口。
 *
 * 职责：
 * - 插件初始化（数据目录、命令、ConVar、全局 Forward、事件钩子与 SDKCall 注册）
 * - 完整 11 参数 OnPlayerRunCmd / OnPlayerRunCmdPost 录制与回放管线分发
 * - VScript 同步触发 ConVar 处理
 * - 事件钩子转发与通用工具函数（ST_Idle 等）
 */

#pragma semicolon 1
#pragma newdecls required

#include <sourcemod>
#include <sdktools>
#include <string>
#include <keyvalues>
#include <sdkhooks>
#include <multicolors>

// 可选联动：随机路线控制独立插件（未加载时自动隐藏主菜单入口）
#undef REQUIRE_PLUGIN
#include <l4d2_route_control>
#define REQUIRE_PLUGIN

//=============================================================================
// STR 基础头文件
//=============================================================================

#include "STR/Time.inc"
#include "STR/Menus.inc"
#include "STR/Formats.inc"
#include "STR/Vector.inc"
#include "STR/ReplayFrame.inc"
#include "STR/ItemList.inc"

//=============================================================================
// 阵营常量
//=============================================================================

#define L4D2_TEAM_NONE      0
#define L4D2_TEAM_SPECTATOR 1
#define L4D2_TEAM_SURVIVOR  2
#define L4D2_TEAM_INFECTED  3

//=============================================================================
// 全局变量（ConVar / SDKCall / Forward 句柄）
//=============================================================================

// 缓存的引擎 ConVar
ConVar g_ConVar_HostTimescale;
ConVar g_ConVar_PainPillsDecay;

// 插件 ConVar
ConVar g_ConVar_ShowFrame;
ConVar b_PlayingToRecord;
ConVar b_ReplayDebug;
ConVar b_PlayWhenIncapacitated;
ConVar g_ConVar_ReplayIdleAnytime;
ConVar g_ConVar_PosMap_x;
ConVar g_ConVar_PosMap_y;
ConVar g_ConVar_PosMap_z;
ConVar b_OnlySetVel;
ConVar g_ConVar_ExPlay;

// 生还者出生坐标输出参数
ConVar g_ConVar_SurvivorPosFirstDelay;
ConVar g_ConVar_SurvivorPosRetryDelay;
ConVar g_ConVar_SurvivorPosRetryMax;

// VScript 同步触发用 ConVar（回调执行后自动归零）
ConVar g_ConVar_STR_TriggerPlay;
ConVar g_ConVar_STR_TriggerRecord;
ConVar g_ConVar_STR_TriggerReset;
ConVar g_ConVar_STR_TriggerSave;
ConVar g_ConVar_STR_TriggerLoad;
ConVar g_ConVar_STR_TriggerPause;
ConVar g_ConVar_STR_TriggerUnPause;
ConVar g_ConVar_STR_TriggerSwitchSlot;
ConVar g_ConVar_STR_TriggerFreeAngle;

// 可选依赖库状态（l4d2_route_control 是否已加载）
bool g_bRouteControlLoaded = false;

// SDKCall 句柄
Handle g_hTakeOverBot;
Handle g_hGoAwayFromKeyboard;

// 全局 Forward 句柄
GlobalForward g_hOnPlayTick;
GlobalForward g_hOnRecordTick;
GlobalForward g_hOnPlayTickEnd;

//=============================================================================
// 玩家状态管理与功能模块
//=============================================================================

#include "STR/STAPlayer.inc"
#include "STR/ReplayRecording.inc"
#include "STR/ReplayPlayback.inc"
#include "STR/ReplayFileIO.inc"
#include "STR/ReplayCommands.inc"
#include "STR/SurvivorPositions.inc"

//=============================================================================
// 插件信息
//=============================================================================

public Plugin myinfo =
{
    name = "l4d2-speedrun-tas-tools",
    author = "DBGaming Team",
    description = "求生之路2速跑高精度TAS录制与回放工具.",
    version = "3.0.0",
    url = ""
};

//=============================================================================
// 插件生命周期
//=============================================================================

/**
 * @brief 插件启动入口：创建数据目录、注册控制台命令、ConVar、Forward、事件钩子与 SDKCall。
 */
public void OnPluginStart()
{
    // 创建数据目录
    char dirbuf[PLATFORM_MAX_PATH];
    BuildPath(Path_SM, dirbuf, sizeof(dirbuf), "%s", STR_RootPath);
    if (!DirExists(dirbuf))
    {
        CreateDirectory(dirbuf, 511);
    }

    BuildPath(Path_SM, dirbuf, sizeof(dirbuf), "%s/%s", STR_RootPath, STR_ReplayFolder);
    if (!DirExists(dirbuf))
    {
        CreateDirectory(dirbuf, 511);
    }

    BuildPath(Path_SM, dirbuf, sizeof(dirbuf), "%s/%s", STR_RootPath, STR_ZoneFolder);
    if (!DirExists(dirbuf))
    {
        CreateDirectory(dirbuf, 511);
    }

    // 注册控制台命令
    RegConsoleCmd("sm_str",                    Cmd_STR_Main);
    RegConsoleCmd("sm_loadfile",               Cmd_LoadFile);
    RegConsoleCmd("sm_replay_continue",        Cmd_ReplayContinue);
    RegConsoleCmd("sm_replayrecord",           Cmd_ReplayRecord);
    RegConsoleCmd("sm_replaysave",             Cmd_ReplaySave);
    RegConsoleCmd("sm_resetreplay",            Cmd_ResetReplay);
    RegConsoleCmd("sm_smoothreplay",           Cmd_SmoothReplay);
    RegConsoleCmd("sm_replaydrawtrace",        Cmd_ReplayDrawTrace);
    RegConsoleCmd("sm_replaydrawtrace_posmap", Cmd_ReplayDrawTracePosMap);
    RegConsoleCmd("sm_replaydrawtraceclose",   Cmd_ReplayCloseDrawTrace);
    RegConsoleCmd("sm_startframe",             Cmd_SetFrameParam);
    RegConsoleCmd("sm_endframe",               Cmd_SetFrameParam);
    RegConsoleCmd("sm_stopframe",              Cmd_SetFrameParam);
    RegConsoleCmd("sm_removeslot",             Cmd_RemoveSlot);
    RegConsoleCmd("sm_replay_pause",           Cmd_ReplayPause);
    RegConsoleCmd("sm_replay_unpause",         Cmd_ReplayUnPause);
    RegConsoleCmd("sm_replay_split",           Cmd_ReplaySplit);
    RegConsoleCmd("sm_test",                   Cmd_Test);
    RegConsoleCmd("sm_printspawn",             Cmd_PrintSpawn);

    // 缓存引擎 ConVar
    g_ConVar_HostTimescale  = FindConVar("host_timescale");
    g_ConVar_PainPillsDecay = FindConVar("pain_pills_decay_rate");

    // 注册插件 ConVar
    g_ConVar_ShowFrame         = CreateConVar("sm_showframe", "0", "是否在屏幕中间显示Replay细节.", FCVAR_NONE);
    b_PlayingToRecord          = CreateConVar("sm_replaytorecord", "0", "从Playing转换为Record的开关.", FCVAR_NOTIFY);
    b_ReplayDebug              = CreateConVar("sm_replaydebug", "0", "Replay的Debug开关(Trace是否全局透视).", FCVAR_NOTIFY);
    b_PlayWhenIncapacitated    = CreateConVar("sm_replay_incapacitated", "0", "是否在倒地状态播放replay.", FCVAR_NOTIFY);
    g_ConVar_ReplayIdleAnytime = CreateConVar("sm_replay_idle_anytime", "0", "Allow idle even if no human players in game(via PCI).", FCVAR_NONE);
    g_ConVar_PosMap_x          = CreateConVar("str_posmap_x", "0.0", "坐标映射x分量.", FCVAR_NOTIFY);
    g_ConVar_PosMap_y          = CreateConVar("str_posmap_y", "0.0", "坐标映射y分量.", FCVAR_NOTIFY);
    g_ConVar_PosMap_z          = CreateConVar("str_posmap_z", "0.0", "坐标映射z分量.", FCVAR_NOTIFY);
    b_OnlySetVel               = CreateConVar("str_onlysetvel", "0", "仅设置速度,不设置坐标和视角.", FCVAR_NOTIFY);
    g_ConVar_ExPlay            = CreateConVar("str_explay", "1", "是否每帧同步坐标与速度纠偏（1=ExPlay模式, 0=仅首帧定位的纯输入模式）.", FCVAR_NOTIFY, true, 0.0, true, 1.0);

    // 生还者坐标输出参数
    g_ConVar_SurvivorPosFirstDelay = CreateConVar("str_survivorpos_first_delay", "0.033", "OnMapStart后首次输出生还者坐标的延迟（秒）.", FCVAR_NONE, true, 0.001);
    g_ConVar_SurvivorPosRetryDelay = CreateConVar("str_survivorpos_retry_delay", "0.033", "生还者尚未生成时的重试间隔（秒）.", FCVAR_NONE, true, 0.001);
    g_ConVar_SurvivorPosRetryMax   = CreateConVar("str_survivorpos_retry_max", "50", "生还者坐标输出的最大重试次数,超过后放弃等待.", FCVAR_NONE, true, 0.0);

    // VScript 同步触发 ConVar（自动归零）
    g_ConVar_STR_TriggerPlay       = CreateConVar("str_trigger_play", "0", "VScript trigger: start playback for client. Auto-resets to 0.");
    g_ConVar_STR_TriggerRecord     = CreateConVar("str_trigger_record", "0", "VScript trigger: start recording for client. Auto-resets to 0.");
    g_ConVar_STR_TriggerReset      = CreateConVar("str_trigger_reset", "0", "VScript trigger: reset/stop replay for client. Auto-resets to 0.");
    g_ConVar_STR_TriggerSave       = CreateConVar("str_trigger_save", "0", "VScript trigger: save replay for client. Auto-resets to 0.");
    g_ConVar_STR_TriggerLoad       = CreateConVar("str_trigger_load", "0", "VScript trigger: load replay file. Format 'client;filename'. Auto-resets to 0.");
    g_ConVar_STR_TriggerPause      = CreateConVar("str_trigger_pause", "0", "VScript trigger: pause replay for client. Auto-resets to 0.");
    g_ConVar_STR_TriggerUnPause    = CreateConVar("str_trigger_unpause", "0", "VScript trigger: unpause replay for client. Auto-resets to 0.");
    g_ConVar_STR_TriggerSwitchSlot = CreateConVar("str_trigger_switchslot", "0", "VScript trigger: switch weapon slot. Format 'client;slot' (slot: 1-5). Auto-resets to 0.");
    g_ConVar_STR_TriggerFreeAngle  = CreateConVar("str_trigger_freeangle", "0", "VScript trigger: toggle script free-angle override. Format 'client;0|1'. Auto-resets to 0.");

    g_ConVar_STR_TriggerPlay.AddChangeHook(ConVarChanged_STR_Trigger);
    g_ConVar_STR_TriggerRecord.AddChangeHook(ConVarChanged_STR_Trigger);
    g_ConVar_STR_TriggerReset.AddChangeHook(ConVarChanged_STR_Trigger);
    g_ConVar_STR_TriggerSave.AddChangeHook(ConVarChanged_STR_Trigger);
    g_ConVar_STR_TriggerLoad.AddChangeHook(ConVarChanged_STR_Trigger);
    g_ConVar_STR_TriggerPause.AddChangeHook(ConVarChanged_STR_Trigger);
    g_ConVar_STR_TriggerUnPause.AddChangeHook(ConVarChanged_STR_Trigger);
    g_ConVar_STR_TriggerSwitchSlot.AddChangeHook(ConVarChanged_STR_TriggerSwitchSlot);
    g_ConVar_STR_TriggerFreeAngle.AddChangeHook(ConVarChanged_STR_TriggerFreeAngle);

    // 全局 Forward
    g_hOnPlayTick    = new GlobalForward("OnPlayTick", ET_Ignore, Param_Cell, Param_Cell, Param_String);
    g_hOnRecordTick  = new GlobalForward("OnRecordTick", ET_Ignore, Param_Cell, Param_Cell);
    g_hOnPlayTickEnd = new GlobalForward("OnPlayTickEnd", ET_Ignore, Param_Cell, Param_String);

    // 事件钩子
    HookEvent("player_disconnect", OnPlayerDisconnect, EventHookMode_Pre);
    HookEvent("map_transition", OnGameEvent);
    HookEvent("player_bot_replace", Event_PlayerBotReplace);
    HookEvent("bot_player_replace", Event_PlayerBotReplace);
    HookEvent("player_use", Event_PlayerUse);
    HookEvent("door_open", Event_DoorStateChanged);
    HookEvent("door_close", Event_DoorStateChanged);
    HookEvent("round_start", Event_RoundStart);
    HookEvent("weapon_fire", Event_STR_WeaponFire);

    // SDKCall 初始化：TakeOverBot / GoAwayFromKeyboard
    char sFilePath[PLATFORM_MAX_PATH];
    BuildPath(Path_SM, sFilePath, sizeof(sFilePath), "gamedata/st_signs.txt");
    if (FileExists(sFilePath))
    {
        GameData hConfig = new GameData("st_signs");
        if (hConfig != null)
        {
            StartPrepSDKCall(SDKCall_Player);
            PrepSDKCall_SetFromConf(hConfig, SDKConf_Signature, "TakeOverBot");
            g_hTakeOverBot = EndPrepSDKCall();

            StartPrepSDKCall(SDKCall_Player);
            PrepSDKCall_SetFromConf(hConfig, SDKConf_Signature, "GoAwayFromKeyboard");
            g_hGoAwayFromKeyboard = EndPrepSDKCall();

            delete hConfig;
        }
    }

    // 生成并执行 cfg/sourcemod/l4d2_speedrun_tas_tools.cfg
    AutoExecConfig(true, "l4d2_speedrun_tas_tools");
}

//=============================================================================
// VScript 同步触发 ConVar 回调
//=============================================================================

/**
 * @brief 处理 VScript 同步触发的录制/播放/加载/保存/暂停/重置 ConVar 变更。
 *
 * VScript 调用 Convars.SetValue 后在本帧同步触发，执行完毕后自动将 ConVar 归零。
 *
 * @param[in] convar    发生变更的 ConVar 句柄。
 * @param[in] oldValue  变更前的字符串值。
 * @param[in] newValue  变更后的字符串值。
 */
public void ConVarChanged_STR_Trigger(ConVar convar, const char[] oldValue, const char[] newValue)
{
    if (StrEqual(newValue, "0"))
    {
        return;
    }

    if (convar == g_ConVar_STR_TriggerLoad)
    {
        char sParts[2][PLATFORM_MAX_PATH];
        if (ExplodeString(newValue, ";", sParts, 2, PLATFORM_MAX_PATH) == 2)
        {
            int client = StringToInt(sParts[0]);
            if (client >= 1 && client <= MaxClients && IsClientInGame(client))
            {
                char mapbuf[64];
                GetCurrentMap(mapbuf, sizeof(mapbuf));
                char filepath[PLATFORM_MAX_PATH];
                BuildReplayFilePath(mapbuf, sParts[1], filepath, sizeof(filepath));
                if (LoadReplayFromFile(client, filepath))
                {
                    Player_SetHasRun(client, true);
                    Player_SetLoadedFileName(client, sParts[1]);
                    STR_PrintMessageToAllClients("%N 已加载Replay(Trigger).", client);
                }
            }
        }
        convar.SetString("0");
        return;
    }

    int client = StringToInt(newValue);
    if (client < 1 || client > MaxClients || !IsClientInGame(client))
    {
        convar.SetString("0");
        return;
    }

    if (convar == g_ConVar_STR_TriggerRecord)
    {
        Player_SetIsSegmenting(client, true);
        Player_SetIsRewinding(client, false);
        Player_SetHasRun(client, false);
        Player_SetPlayingReplay(client, false);
        Player_CreateFrameArray(client);
        Player_SetRewindFrame(client, 0);
        STR_PrintMessageToAllClients("开始记录%N的Replay(Trigger)...", client);
    }
    else if (convar == g_ConVar_STR_TriggerPlay)
    {
        if (Player_GetIsFileLoaded(client))
        {
            int startFrame = Player_ClampRecordFrame(client, Player_GetStartFrame(client));
            Player_SetHasRun(client, true);
            Player_SetPlayingReplay(client, true);
            Player_SetRewindFrame(client, startFrame);
            Player_SetIsRewinding(client, false);
            Player_SetPlaybackNeedsStateSync(client, true);

            int lineSmooth = Player_GetEndFrame(client) - startFrame;
            if (lineSmooth < 1)
            {
                lineSmooth = 1;
            }
            Player_SetSmoothLineTickCount(client, lineSmooth);
            Player_SetSmoothLineDecrement(client, lineSmooth);

            g_bReplaySyncArmed[client] = true;
            if (g_iReplaySyncStartTick == -1)
            {
                g_iReplaySyncStartTick = GetGameTickCount() + 3;
            }

            STR_PrintMessageToAllClients("%N 开始播放Replay(Trigger).", client);
        }
    }
    else if (convar == g_ConVar_STR_TriggerReset)
    {
        ResetPlayerReplaySegment(client);
        STR_PrintMessageToAllClients("%N 的Replay已重置(Trigger).", client);
    }
    else if (convar == g_ConVar_STR_TriggerSave)
    {
        Player_SetIsRewinding(client, false);
        if (Player_GetIsSegmenting(client) || GetClientTeam(client) == L4D2_TEAM_INFECTED)
        {
            char mapbuf[64];
            GetCurrentMap(mapbuf, sizeof(mapbuf));

            char newdirbuf[PLATFORM_MAX_PATH];
            BuildReplayDirPath(mapbuf, newdirbuf, sizeof(newdirbuf));
            if (!DirExists(newdirbuf))
            {
                CreateDirectory(newdirbuf, 511);
            }

            char timebuf[128];
            FormatTime(timebuf, sizeof(timebuf), "%Y %m %d, %H %M %S");

            char namebuf[256];
            FormatEx(namebuf, sizeof(namebuf), "%s (%s)", mapbuf, timebuf);

            char filename[PLATFORM_MAX_PATH];
            FormatEx(filename, sizeof(filename), "%s/%s.STR", newdirbuf, namebuf);

            if (SaveReplayToFile(client, filename))
            {
                STR_PrintMessageToAllClients("已保存%N的Replay(Trigger).", client);
            }
        }
    }
    else if (convar == g_ConVar_STR_TriggerPause)
    {
        Player_SetIsPauseWhilePlaying(client, true);
        Player_SetIsRewinding(client, true);
        Player_SetPlaybackNeedsStateSync(client, true);
        RequestFrame(SetPlayerMoveTypeNone, client);
        STR_PrintMessageToAllClients("%N 的Replay已暂停(Trigger).", client);
    }
    else if (convar == g_ConVar_STR_TriggerUnPause)
    {
        Player_SetIsPauseWhilePlaying(client, false);
        Player_SetIsRewinding(client, false);
        Player_SetPlaybackNeedsStateSync(client, true);
        STR_PrintMessageToAllClients("%N 的Replay已取消暂停(Trigger).", client);
    }

    convar.SetString("0");
}

/**
 * @brief 处理 VScript 同步触发切换武器槽位（格式："client;slot"，slot 范围 1~5）。
 *
 * @param[in] convar    str_trigger_switchslot ConVar 句柄。
 * @param[in] oldValue  变更前的值。
 * @param[in] newValue  变更后的值。
 */
public void ConVarChanged_STR_TriggerSwitchSlot(ConVar convar, const char[] oldValue, const char[] newValue)
{
    if (StrEqual(newValue, "0"))
    {
        return;
    }

    char sParts[2][8];
    if (ExplodeString(newValue, ";", sParts, 2, sizeof(sParts[])) == 2)
    {
        int client = StringToInt(sParts[0]);
        int slot = StringToInt(sParts[1]);
        if (client >= 1 && client <= MaxClients && IsClientInGame(client) && slot >= 1 && slot <= 5)
        {
            int weaponEnt = GetPlayerWeaponSlot(client, slot - 1);
            if (weaponEnt != -1 && IsValidEntity(weaponEnt))
            {
                char sClassName[64];
                GetEntityClassname(weaponEnt, sClassName, sizeof(sClassName));
                FakeClientCommand(client, "use %s", sClassName);
            }
        }
    }
    convar.SetString("0");
}

/**
 * @brief 处理 VScript 同步触发外部自由视角覆盖开关（格式："client;0|1"）。
 *
 * 开启后回放期不再覆盖该玩家的 pl.v_angle（允许外部 Think 脚本控制瞄准），同时保持
 * wishangles 按录像方向移动，不偏离原定运动轨迹。
 *
 * @param[in] convar    str_trigger_freeangle ConVar 句柄。
 * @param[in] oldValue  变更前的值。
 * @param[in] newValue  变更后的值。
 */
public void ConVarChanged_STR_TriggerFreeAngle(ConVar convar, const char[] oldValue, const char[] newValue)
{
    if (StrEqual(newValue, "0"))
    {
        return;
    }

    char sParts[2][8];
    if (ExplodeString(newValue, ";", sParts, 2, sizeof(sParts[])) == 2)
    {
        int client = StringToInt(sParts[0]);
        int enable = StringToInt(sParts[1]);
        if (client >= 1 && client <= MaxClients && IsClientInGame(client))
        {
            Player_SetScriptFreeAngle(client, enable != 0);
        }
    }
    convar.SetString("0");
}

//=============================================================================
// 可选依赖库检测（随机路线控制插件 l4d2_route_control）
//=============================================================================

/**
 * @brief 所有插件加载完成后检测可选依赖库 l4d2_route_control 是否已就绪。
 */
public void OnAllPluginsLoaded()
{
    g_bRouteControlLoaded = LibraryExists("l4d2_route_control");
}

/**
 * @brief 监听新插件库注册，动态启用可选菜单入口。
 *
 * @param[in] name  新注册的插件库名称。
 */
public void OnLibraryAdded(const char[] name)
{
    if (StrEqual(name, "l4d2_route_control"))
    {
        g_bRouteControlLoaded = true;
    }
}

/**
 * @brief 监听插件库卸载，动态隐藏可选菜单入口。
 *
 * @param[in] name  被卸载的插件库名称。
 */
public void OnLibraryRemoved(const char[] name)
{
    if (StrEqual(name, "l4d2_route_control"))
    {
        g_bRouteControlLoaded = false;
    }
}

//=============================================================================
// 地图与客户端生命周期
//=============================================================================

/**
 * @brief 地图加载完成后重置所有客户端 Replay/辅助状态并触发出生坐标输出。
 */
public void OnMapStart()
{
    SurvivorPositions_OnMapStart();

    for (int i = 1; i <= MAXPLAYERS; i++)
    {
        Player_ResetAllReplayState(i);
        ReplayPlayback_ResetClientState(i);
        g_bDebugHudNeedsClear[i] = false;
    }
}

/**
 * @brief 地图结束时强制停止并清理所有玩家的 Replay 状态。
 */
public void OnMapEnd()
{
    ForceStopAllReplays();
}

/**
 * @brief 客户端断开连接时清理其 Replay 状态。
 *
 * @param[in] client  断开连接的客户端索引。
 */
public void OnClientDisconnect(int client)
{
    ResetPlayerReplaySegment(client);
}

//=============================================================================
// OnPlayerRunCmd / OnPlayerRunCmdPost — 主分发管线（11 参数完整签名）
//=============================================================================

/**
 * @brief 完整 11 参数 OnPlayerRunCmd 主分发回调：按状态调度录制、倒带或高精度回放管线。
 *
 * @param[in]     client     客户端索引。
 * @param[in,out] buttons    按键位掩码引用。
 * @param[in,out] impulse    脉冲指令引用。
 * @param[in,out] wishvel    期望移动速度向量（forward/side/up）。
 * @param[in,out] wishangles 期望视角向量（ucmd->viewangles）。
 * @param[in,out] weapon     请求切换的武器实体索引引用（ucmd->weaponselect）。
 * @param[in,out] subtype    武器子类型引用。
 * @param[in,out] cmdnum     命令序号引用。
 * @param[in,out] tickcount  客户端预测 tick 计数引用。
 * @param[in,out] seed       随机种子引用（ucmd->random_seed）。
 * @param[in,out] mouse      鼠标位移增量数组（x, y）。
 * @return                   Action 值（录制为 Plugin_Continue，回放修改输入后为 Plugin_Changed）。
 */
public Action OnPlayerRunCmd(int client, int &buttons, int &impulse, float wishvel[3], float wishangles[3],
    int &weapon, int &subtype, int &cmdnum, int &tickcount, int &seed, int mouse[2])
{
    Action result = Plugin_Continue;

    if (Player_GetIsSegmenting(client))
    {
        if (Player_GetIsRewinding(client))
        {
            result = HandleReplayRecordingRewind(client);
        }
        else
        {
            result = HandleReplayRecording(client, buttons, impulse, wishvel, wishangles, weapon, seed, g_hOnRecordTick);
        }
    }
    else if (Player_GetIsPlayingReplay(client))
    {
        bool bPlayWhenInc = b_PlayWhenIncapacitated.BoolValue;
        bool bPlayToRec   = b_PlayingToRecord.BoolValue;
        bool bOnlySetVel  = b_OnlySetVel.BoolValue;
        bool bExPlay      = g_ConVar_ExPlay.BoolValue;
        float fTimeScale  = (g_ConVar_HostTimescale != null) ? g_ConVar_HostTimescale.FloatValue : 1.0;

        result = HandleReplayPlayback(client, buttons, impulse, wishvel, wishangles, weapon, seed,
            g_hOnPlayTick, bPlayWhenInc, bPlayToRec, bOnlySetVel, bExPlay, fTimeScale);
    }

    STR_UpdateDebugDisplay(client);
    return result;
}

/**
 * @brief 完整 11 参数 OnPlayerRunCmdPost 后置回调：补记同帧发生的 IDLE/TakeOver 及接管视角。
 *
 * @param[in] client     客户端索引。
 * @param[in] buttons    本 tick 最终按键位掩码。
 * @param[in] impulse    本 tick 脉冲值。
 * @param[in] wishvel    本 tick 期望移动速度向量。
 * @param[in] wishangles 本 tick 期望视角向量。
 * @param[in] weapon     本 tick 切枪实体索引。
 * @param[in] subtype    武器子类型。
 * @param[in] cmdnum     命令序号。
 * @param[in] tickcount  预测 tick 计数。
 * @param[in] seed       随机种子。
 * @param[in] mouse      鼠标位移增量。
 */
public void OnPlayerRunCmdPost(int client, int buttons, int impulse, const float wishvel[3], const float wishangles[3],
    int weapon, int subtype, int cmdnum, int tickcount, int seed, const int mouse[2])
{
    HandleReplayRecordingPost(client);
}

//=============================================================================
// 游戏事件钩子
//=============================================================================

/**
 * @brief player_disconnect 事件回调：提前清理断开玩家的 Replay 状态。
 *
 * @param[in] event          事件句柄。
 * @param[in] name           事件名称。
 * @param[in] dontBroadcast  是否禁止广播。
 * @return                   始终返回 Plugin_Continue。
 */
public Action OnPlayerDisconnect(Event event, const char[] name, bool dontBroadcast)
{
    int client = GetClientOfUserId(event.GetInt("userid"));
    if (client >= 1 && client <= MaxClients)
    {
        ResetPlayerReplaySegment(client);
    }
    return Plugin_Continue;
}

/**
 * @brief map_transition 过关事件回调：记录过关生还者人数并自动保存正在录制的 Replay。
 *
 * @param[in] event          事件句柄。
 * @param[in] name           事件名称。
 * @param[in] dontBroadcast  是否禁止广播。
 */
public void OnGameEvent(Event event, const char[] name, bool dontBroadcast)
{
    if (StrEqual(name, "map_transition"))
    {
        SurvivorPositions_OnMapTransition();

        char cmdbuf[64];
        for (int i = 1; i <= MaxClients; i++)
        {
            if (IsClientInGame(i) && IsPlayerAlive(i) && Player_GetIsSegmenting(i))
            {
                FormatEx(cmdbuf, sizeof(cmdbuf), "sm_replaysave %d", i);
                ClientCommand(i, cmdbuf);
            }
        }
    }
}

/**
 * @brief player_bot_replace / bot_player_replace 事件回调：记录同帧闲置或接管标记。
 *
 * @param[in] event          事件句柄。
 * @param[in] name           事件名称。
 * @param[in] dontBroadcast  是否禁止广播。
 */
public void Event_PlayerBotReplace(Event event, const char[] name, bool dontBroadcast)
{
    int client = GetClientOfUserId(event.GetInt("player"));
    if (client >= 1 && client <= MaxClients)
    {
        Player_AddIdleFlags(client, StrEqual(name, "player_bot_replace") ? STR_BTN_IDLE : STR_BTN_TAKEOVER);
    }
}

/**
 * @brief player_use 事件回调：回放期间引擎射线命中旋转门但尚未触发开关时补做一次切换。
 *
 * 若同帧 choose_opendoor/choose_closedoor 或门原生交互已触发 door_open/door_close，
 * g_bUseFallbackHandled 已为 true，直接跳过防止二次开关门。
 *
 * @param[in] event          事件句柄。
 * @param[in] name           事件名称。
 * @param[in] dontBroadcast  是否禁止广播。
 */
public void Event_PlayerUse(Event event, const char[] name, bool dontBroadcast)
{
    int client = GetClientOfUserId(event.GetInt("userid"));
    if (client < 1 || client > MaxClients || !Player_GetIsPlayingReplay(client))
    {
        return;
    }

    int entity = event.GetInt("targetid");
    if (entity <= 0 || !IsValidEntity(entity))
    {
        return;
    }

    char sName[64];
    GetEntityClassname(entity, sName, sizeof(sName));
    if (StrContains(sName, "prop_door_rotating") != -1)
    {
        if (!g_bUseFallbackHandled[client])
        {
            g_bUseFallbackHandled[client] = true;
            STR_ToggleRotatingDoor(entity, client);
        }
    }
}

/**
 * @brief door_open / door_close 事件回调：标记本 tick 门状态已成功变更，跳过下一 tick 兜底扫描。
 *
 * @param[in] event          事件句柄。
 * @param[in] name           事件名称。
 * @param[in] dontBroadcast  是否禁止广播。
 */
public void Event_DoorStateChanged(Event event, const char[] name, bool dontBroadcast)
{
    int client = GetClientOfUserId(event.GetInt("userid"));
    if (client >= 1 && client <= MaxClients && Player_GetIsPlayingReplay(client))
    {
        g_bUseFallbackHandled[client] = true;
    }
}

/**
 * @brief round_start 回合开始事件回调：在 !restart 后重建开启中的 Debug HUD。
 *
 * @param[in] event          事件句柄。
 * @param[in] name           事件名称。
 * @param[in] dontBroadcast  是否禁止广播。
 */
public void Event_RoundStart(Event event, const char[] name, bool dontBroadcast)
{
    for (int i = 1; i <= MaxClients; i++)
    {
        if (g_bDebugEnabled[i])
        {
            STR_InitDebugHUD();
            break;
        }
    }
}

//=============================================================================
// 通用工具函数
//=============================================================================

/**
 * @brief 执行玩家闲置（GoAwayFromKeyboard）或接管 Bot（TakeOverBot）SDKCall。
 *
 * @param[in] client  客户端索引。
 * @param[in] bType   true 表示接管 Bot（TakeOver），false 表示闲置（Idle）。
 * @return            true 表示成功触发对应 SDKCall，false 表示条件不满足或签名未加载。
 */
stock bool ST_Idle(int client, bool bType = false)
{
    if (client < 1 || client > MaxClients || !IsClientInGame(client) || IsPlayerABot(client))
    {
        return false;
    }

    if (bType)
    {
        if (GetClientTeam(client) == L4D2_TEAM_SPECTATOR && g_hTakeOverBot != null)
        {
            SDKCall(g_hTakeOverBot, client);
            return true;
        }
    }
    else
    {
        if (GetClientTeam(client) == L4D2_TEAM_SURVIVOR && IsPlayerAlive(client) && g_hGoAwayFromKeyboard != null)
        {
            if (g_ConVar_ReplayIdleAnytime.BoolValue)
            {
                SDKCall(g_hGoAwayFromKeyboard, client);
                PrintToChatAll("[ST_Idle] %N is now idle.", client);
                return true;
            }

            for (int i = 1; i <= MaxClients; i++)
            {
                if (IsClientInGame(i) && !IsPlayerABot(i) && IsPlayerAlive(i) && client != i && GetClientTeam(i) == L4D2_TEAM_SURVIVOR)
                {
                    SDKCall(g_hGoAwayFromKeyboard, client);
                    PrintToChatAll("%N is now idle.", client);
                    return true;
                }
            }
        }
    }

    return false;
}

/**
 * @brief 检查客户端索引是否指向当前在线的有效玩家。
 *
 * @param[in] client  客户端索引。
 * @return            true 表示索引合法且已在游戏中。
 */
stock bool IsPlayer(int client)
{
    return (client > 0 && client <= MaxClients && IsClientInGame(client));
}

/**
 * @brief 检查客户端是否为 Bot（带 FL_FAKECLIENT 标志）。
 *
 * @param[in] client  客户端索引。
 * @return            true 表示为 Bot。
 */
stock bool IsPlayerABot(int client)
{
    return ((GetEntityFlags(client) & FL_FAKECLIENT) != 0);
}

/**
 * @brief 计算玩家当前的虚血（临时生命值缓冲）。
 *
 * @param[in] client  客户端索引。
 * @return            当前剩余虚血值（>= 0.0）。
 */
stock float GetHealthBuffer(int client)
{
    float decayRate = (g_ConVar_PainPillsDecay != null) ? g_ConVar_PainPillsDecay.FloatValue : 0.27;
    float fHealthTemp = GetEntPropFloat(client, Prop_Send, "m_healthBuffer")
        - ((GetGameTime() - GetEntPropFloat(client, Prop_Send, "m_healthBufferTime")) * decayRate);
    return (fHealthTemp > 0.0) ? fHealthTemp : 0.0;
}
