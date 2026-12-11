#if defined REPLAYCOMMANDS_INCLUDED
    #endinput
#endif
#define REPLAYCOMMANDS_INCLUDED

#include "STAPlayer.inc"
#include "ReplayFrame.inc"
#include "ReplayFileIO.inc"
#include "ReplayPlayback.inc"
#include "ReplayRecording.inc"

/**
 * @file STR/ReplayCommands.inc
 * @brief 控制台命令、游戏内菜单（主菜单 / Debug 菜单）、步进控制与轨迹绘制模块。
 */

//=============================================================================
// 工具函数
//=============================================================================

/**
 * @brief 轻量按键释放兜底回调（通过 RequestFrame 在下一帧执行）。
 *
 * v3 回放已彻底移除异步 ClientCommand("+duck/+forward/...") 下发，此处仅作为
 * 安全兜底，防止外部脚本经 SendToConsole 残留按住状态。
 *
 * @param[in] data  客户端索引（通过 RequestFrame 传递）。
 */
public void ResetButton(any data)
{
    int client = view_as<int>(data);
    if (client >= 1 && client <= MaxClients && IsClientInGame(client) && !IsFakeClient(client))
    {
        ClientCommand(client, "-attack");
        ClientCommand(client, "-attack2");
        ClientCommand(client, "-duck");
        ClientCommand(client, "-use");
    }
}

/**
 * @brief 将指定玩家移动类型设为 MOVETYPE_NONE（用于暂停时定身）。
 *
 * @param[in] data  客户端索引（通过 RequestFrame 传递）。
 */
public void SetPlayerMoveTypeNone(any data)
{
    int client = view_as<int>(data);
    if (client >= 1 && client <= MaxClients && IsClientInGame(client))
    {
        SetEntityMoveType(client, MOVETYPE_NONE);
    }
}

/**
 * @brief 重置单个玩家的 Replay 状态：先复位并恢复移动类型，若原处于回放中则触发 OnPlayTickEnd。
 *
 * @param[in] client  客户端索引。
 */
public void ResetPlayerReplaySegment(int client)
{
    if (client < 1 || client > MaxClients || !IsClientInGame(client))
    {
        return;
    }

    bool bWasPlaying = Player_GetIsPlayingReplay(client);
    char sFileName[PLATFORM_MAX_PATH];
    if (bWasPlaying)
    {
        Player_GetLoadedFileName(client, sFileName, sizeof(sFileName));
    }

    Player_ResetAllReplayState(client);
    ReplayPlayback_ResetClientState(client);

    if (IsPlayingOnTeam(client))
    {
        SetEntityMoveType(client, MOVETYPE_WALK);
    }

    RequestFrame(ResetButton, client);

    if (bWasPlaying)
    {
        STR_FireOnPlayTickEnd(client, sFileName);
    }
}

/**
 * @brief 判断玩家是否在生还者或感染者阵营且存活。
 *
 * @param[in] client  客户端索引。
 * @return            true 表示处于有效对战阵营且存活。
 */
public bool IsPlayingOnTeam(int client)
{
    int team = GetClientTeam(client);
    return (team != L4D2_TEAM_SPECTATOR && team != L4D2_TEAM_NONE && IsPlayerAlive(client));
}

/**
 * @brief 强制停止所有在线玩家的 Replay 录制与回放状态。
 */
public void ForceStopAllReplays()
{
    for (int i = 1; i <= MaxClients; i++)
    {
        if (IsClientInGame(i))
        {
            ResetPlayerReplaySegment(i);
        }
    }
}

/**
 * @brief 强制停止指定玩家的 Replay 录制与回放状态。
 *
 * @param[in] client  目标客户端索引。
 */
public void ForceStopPlayerReplay(int client)
{
    if (client >= 1 && client <= MaxClients && IsClientInGame(client))
    {
        ResetPlayerReplaySegment(client);
    }
}

//=============================================================================
// 主菜单
//=============================================================================

/**
 * @brief 打开 STR 主管理菜单（sm_str）。
 *
 * @param[in] client  客户端索引。
 */
public void STR_OpenSegmentReplayMenu(int client)
{
    bool onteam = IsPlayingOnTeam(client);
    Menu menu = new Menu(MenuHandler_SegmentReplay);
    menu.SetTitle("Speedrun TAS Tools (By 悠夏line)");

    if (!Player_GetIsSegmenting(client))
    {
        if (!Player_GetHasRun(client))
        {
            if (onteam)
            {
                Menu_AddEnumEntry(menu, SEG_Start, "开始Replay");
            }
            else
            {
                STR_PrintMessageToClient(client, "闲置期间无法录制Replay");
            }
            Menu_AddEnumEntry(menu, SEG_LoadFromFile, "加载Replay");
            Menu_AddEnumEntry(menu, Menu_Debug, "调试(Debug)");
            if (g_bRouteControlLoaded)
            {
                Menu_AddEnumEntry(menu, Menu_RelayRoute, "随机路线控制(Route)");
            }
        }
        else
        {
            if (Player_GetIsPlayingReplay(client))
            {
                if (Player_GetIsRewinding(client))
                {
                    Menu_AddEnumEntry(menu, MOV_Resume, "继续");
                    Menu_AddEnumEntry(menu, JumpToStart, "跳转至开头");
                    Menu_AddEnumEntry(menu, JumpToEnd, "跳转至结尾");
                    Menu_AddEnumEntry(menu, MOV_ContinueFrom, "从此处继续Replay");
                    Menu_AddEnumEntry(menu, MOV_NewFrom, "从此处开始新Replay");
                }
                else
                {
                    Menu_AddEnumEntry(menu, MOV_Pause, "暂停");
                    Menu_AddEnumEntry(menu, MOV_Replay2Record, "转为录制");
                }
                Menu_AddEnumEntry(menu, MOV_SaveToFile, "保存Replay");
            }
            else
            {
                Menu_AddEnumEntry(menu, SEG_Play, "播放Replay");
                Menu_AddEnumEntry(menu, SEG_Play_Trace, "绘制Replay轨迹");
                Menu_AddEnumEntry(menu, SEG_Play_Trace_PosMap, "绘制坐标映射轨迹(Def Trick.)");
                Menu_AddEnumEntry(menu, SEG_Play_Trace_Close, "关闭绘制轨迹");
                Menu_AddEnumEntry(menu, Menu_Debug, "调试(Debug)");
                if (g_bRouteControlLoaded)
                {
                    Menu_AddEnumEntry(menu, Menu_RelayRoute, "随机路线控制(Route)");
                }
            }
        }
    }
    else
    {
        if (Player_GetIsRewinding(client))
        {
            char speedstr[64];
            FormatEx(speedstr, sizeof(speedstr), "跳转帧数(x值): %d", Player_GetRewindSpeed(client));
            Menu_AddEnumEntry(menu, SEG_Resume, "继续(两秒后)");
            Menu_AddEnumEntry(menu, Step_Forward, "前进x帧");
            Menu_AddEnumEntry(menu, Step_Back, "后退x帧");
            Menu_AddEnumEntry(menu, RewindSpeed_All, speedstr);
            Menu_AddEnumEntry(menu, MOV_SaveToFile, "保存Replay");
            Menu_AddEnumEntry(menu, SEG_Resume_Now, "立即继续");
        }
        else
        {
            Menu_AddEnumEntry(menu, SEG_Pause, "暂停");
        }
    }

    Menu_AddEnumEntry(menu, SEG_EXIT, "退出菜单");
    menu.Display(client, MENU_TIME_FOREVER);
}

//=============================================================================
// 菜单处理器
//=============================================================================

/**
 * @brief Replay 文件选择菜单处理器。
 *
 * @param[in] menu    菜单句柄。
 * @param[in] action  菜单动作类型。
 * @param[in] param1  客户端索引。
 * @param[in] param2  选中项索引或取消原因。
 * @return            始终返回 0。
 */
public int MenuHandler_ReplaySelect(Menu menu, MenuAction action, int param1, int param2)
{
    int client = param1;

    if (action == MenuAction_Select)
    {
        char info[512];
        if (!menu.GetItem(param2, info, sizeof(info)))
        {
            return 0;
        }

        char mapbuf[MAX_NAME_LENGTH];
        GetCurrentMap(mapbuf, sizeof(mapbuf));

        char filepath[PLATFORM_MAX_PATH];
        BuildReplayFilePath(mapbuf, info, filepath, sizeof(filepath));

        if (!LoadReplayFromFile(client, filepath))
        {
            STR_PrintMessageToClient(client, "\"%s\" 无法打开或格式不兼容", info);
            return 0;
        }

        if (Player_GetStopFrame(client) == 99999)
        {
            STR_PrintMessageToClient(client, "%N的StopFrame参数已自动设置为99999", client);
        }

        STR_PrintMessageToClient(client, "已加载Replay \"%s\"", info);
        Player_SetHasRun(client, true);
        STR_OpenSegmentReplayMenu(client);
    }
    else if (action == MenuAction_End)
    {
        delete menu;
    }

    return 0;
}

/**
 * @brief 主功能菜单处理器，处理录制/播放/暂停/保存/Debug/路线控制等菜单交互。
 *
 * @param[in] menu    菜单句柄。
 * @param[in] action  菜单动作类型。
 * @param[in] param1  客户端索引。
 * @param[in] param2  选中项索引或取消原因。
 * @return            始终返回 0。
 */
public int MenuHandler_SegmentReplay(Menu menu, MenuAction action, int param1, int param2)
{
    int client = param1;

    if (action == MenuAction_Select)
    {
        char info[16];
        if (!menu.GetItem(param2, info, sizeof(info)))
        {
            return 0;
        }

        int itemid = StringToInt(info);

        switch (itemid)
        {
            case SEG_Start:
            {
                STR_PrintMessageToClient(client, "开始记录Replay...");
                Player_SetIsSegmenting(client, true);
                Player_SetIsRewinding(client, false);
                Player_SetHasRun(client, false);
                Player_SetPlayingReplay(client, false);
                Player_CreateFrameArray(client);
                Player_SetRewindFrame(client, 0);
                STR_OpenSegmentReplayMenu(client);
            }

            case SEG_LoadFromFile:
            {
                char mapbuf[MAX_NAME_LENGTH];
                GetCurrentMap(mapbuf, sizeof(mapbuf));

                char mapreplaybuf[PLATFORM_MAX_PATH];
                BuildReplayDirPath(mapbuf, mapreplaybuf, sizeof(mapreplaybuf));

                if (!DirExists(mapreplaybuf))
                {
                    STR_PrintMessageToClient(client, "无可用文件(\"%s\")", mapbuf);
                    return 0;
                }

                DirectoryListing dirlist = OpenDirectory(mapreplaybuf);
                if (dirlist == null)
                {
                    STR_PrintMessageToClient(client, "无法打开文件夹");
                    return 0;
                }

                FileType curtype;
                char curname[512];
                int index = 0;

                Menu selectmenu = new Menu(MenuHandler_ReplaySelect);
                selectmenu.SetTitle("选择Replay文件");

                while (dirlist.GetNext(curname, sizeof(curname), curtype))
                {
                    if (curtype != FileType_File)
                    {
                        continue;
                    }
                    selectmenu.AddItem(curname, curname);
                    index++;
                }
                delete dirlist;

                if (index == 0)
                {
                    delete selectmenu;
                    STR_PrintMessageToClient(client, "No replays available");
                    return 0;
                }

                selectmenu.Display(client, MENU_TIME_FOREVER);
            }

            case MOV_SaveToFile:
            {
                char mapbuf[MAX_NAME_LENGTH];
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
                FormatEx(namebuf, sizeof(namebuf), "[%s] (%s)", mapbuf, timebuf);

                char filename[PLATFORM_MAX_PATH];
                FormatEx(filename, sizeof(filename), "%s/%s.STR", newdirbuf, namebuf);

                if (!SaveReplayToFile(client, filename))
                {
                    STR_PrintMessageToClient(client, "无法保存Replay");
                    return 0;
                }

                STR_PrintMessageToClient(client, "保存Replay文件： \"%s\"", namebuf);
                STR_OpenSegmentReplayMenu(client);
            }

            case SEG_Resume:
            {
                float tScale = (g_ConVar_HostTimescale != null) ? g_ConVar_HostTimescale.FloatValue : 1.0;
                float delay = 2.0 * tScale;
                if (delay < 0.1)
                {
                    delay = 0.1;
                }
                CreateTimer(delay, Timer_ResumeRecord, client);
            }

            case SEG_Resume_Now:
            {
                Player_SetIsRewinding(client, false);
                SetEntityMoveType(client, MOVETYPE_WALK);
                Player_SetLastPausedTick(client, Player_GetRewindFrame(client));
                Player_ResizeRecordFrameList(client, Player_GetRewindFrame(client));
                STR_OpenSegmentReplayMenu(client);
            }

            case SEG_EXIT:
            {
                ResetPlayerReplaySegment(client);
            }

            case SEG_Pause:
            {
                Player_SetIsRewinding(client, true);
                Player_SetIsSegmenting(client, true);
                Player_SetHasRun(client, false);
                Player_SetPlayingReplay(client, false);
                SetEntityMoveType(client, MOVETYPE_NONE);
                STR_OpenSegmentReplayMenu(client);
            }

            case SEG_GoBack:
            {
                int newframe = Player_ClampRecordFrame(client, Player_GetLastPausedTick(client));
                Player_SetRewindFrame(client, newframe);
                Player_SetIsRewinding(client, true);
                SetEntityMoveType(client, MOVETYPE_NONE);
                STR_OpenSegmentReplayMenu(client);
            }

            case SEG_Play:
            {
                Player_SetPlayingReplay(client, true);
                Player_SetRewindFrame(client, 0);
                Player_SetIsRewinding(client, true);
                Player_SetPlaybackNeedsStateSync(client, true);
                STR_PrintMessageToClient(client, "开始播放Replay.");
                STR_OpenSegmentReplayMenu(client);
            }

            case SEG_Play_Trace:
            {
                char tracebuf[128];
                FormatEx(tracebuf, sizeof(tracebuf), "sm_replaydrawtrace %d", client);
                ClientCommand(client, tracebuf);
                STR_OpenSegmentReplayMenu(client);
            }

            case SEG_Play_Trace_PosMap:
            {
                char tracebuf[128];
                FormatEx(tracebuf, sizeof(tracebuf), "sm_replaydrawtrace_posmap %d", client);
                ClientCommand(client, tracebuf);
                STR_OpenSegmentReplayMenu(client);
            }

            case SEG_Play_Trace_Close:
            {
                char traceclosebuf[128];
                FormatEx(traceclosebuf, sizeof(traceclosebuf), "sm_replaydrawtraceclose %d", client);
                ClientCommand(client, traceclosebuf);
                STR_OpenSegmentReplayMenu(client);
            }

            case SEG_Stop:
            {
                Player_SetHasRun(client, true);
                Player_SetIsSegmenting(client, false);
                Player_SetIsRewinding(client, false);
                Player_SetPlayingReplay(client, false);
                SetEntityMoveType(client, MOVETYPE_WALK);
                STR_OpenSegmentReplayMenu(client);
            }

            case Step_Back:
            {
                STR_StepBack(client, Player_GetRewindSpeed(client));
                STR_OpenSegmentReplayMenu(client);
            }

            case Step_Forward:
            {
                STR_StepForward(client, Player_GetRewindSpeed(client));
                STR_OpenSegmentReplayMenu(client);
            }

            case Rewind:
            {
                STR_RewindDown(client, 1);
                STR_OpenSegmentReplayMenu(client);
            }

            case Fastforward:
            {
                STR_FastForwardDown(client, 1);
                STR_OpenSegmentReplayMenu(client);
            }

            case MOV_Resume:
            {
                Player_SetIsRewinding(client, false);
                Player_SetPlaybackNeedsStateSync(client, true);
                SetEntityMoveType(client, MOVETYPE_WALK);
                STR_OpenSegmentReplayMenu(client);
            }

            case MOV_Resume_Close:
            {
                CreateTimer(1.5, Timer_ResumePlayClose, client);
            }

            case MOV_NewFrom:
            {
                any frameinfo[FRAME_Length];
                int frame = Player_ClampRecordFrame(client, Player_GetRewindFrame(client));
                Player_GetFrame(client, frame, frameinfo);

                ResetPlayerReplaySegment(client);
                Player_SetIsSegmenting(client, true);
                Player_SetIsRewinding(client, true);
                Player_SetHasRun(client, true);
                Player_SetPlayingReplay(client, true);
                Player_CreateFrameArray(client);
                Player_SetRewindFrame(client, 0);
                Player_PushFrame(client, frameinfo);
                Player_SetPlaybackNeedsStateSync(client, true);

                SetEntityMoveType(client, MOVETYPE_NONE);
                STR_OpenSegmentReplayMenu(client);
            }

            case MOV_Stop:
            {
                Player_SetHasRun(client, true);
                Player_SetIsSegmenting(client, false);
                Player_SetIsRewinding(client, false);
                Player_SetPlayingReplay(client, false);
                STR_OpenSegmentReplayMenu(client);
            }

            case MOV_Pause:
            {
                Player_SetIsRewinding(client, true);
                Player_SetPlaybackNeedsStateSync(client, true);
                STR_OpenSegmentReplayMenu(client);
            }

            case MOV_Replay2Record:
            {
                int endframe = Player_GetRewindFrame(client) + 1;
                int framecount = Player_GetRecordedFramesCount(client);
                if (endframe > framecount)
                {
                    endframe = framecount;
                }
                if (endframe < 1)
                {
                    endframe = 1;
                }

                Player_ResizeRecordFrameList(client, endframe);
                Player_SetIsSegmenting(client, true);
                Player_SetIsRewinding(client, false);
                Player_SetHasRun(client, false);
                Player_SetPlayingReplay(client, false);
                SetEntityMoveType(client, MOVETYPE_WALK);
                Player_SetRewindFrame(client, endframe - 1);

                Player_SetIsLinearTransition(client, false);
                Player_SetAngleSmooth(client, 0);
                Player_SetSmoothLineTickCount(client, 0);
                Player_SetSmoothLineDecrement(client, 0);

                RequestFrame(ResetButton, client);
                STR_OpenSegmentReplayMenu(client);
            }

            case MOV_ContinueFrom:
            {
                int endframe = Player_GetRewindFrame(client) + 1;
                int framecount = Player_GetRecordedFramesCount(client);
                if (endframe > framecount)
                {
                    endframe = framecount;
                }
                if (endframe < 1)
                {
                    endframe = 1;
                }

                Player_ResizeRecordFrameList(client, endframe);
                Player_SetIsSegmenting(client, true);
                Player_SetIsRewinding(client, true);
                Player_SetHasRun(client, false);
                Player_SetPlayingReplay(client, false);
                SetEntityMoveType(client, MOVETYPE_NONE);
                Player_SetRewindFrame(client, endframe - 1);
                RequestFrame(ResetButton, client);
                STR_OpenSegmentReplayMenu(client);
            }

            case RewindSpeed_All:
            {
                int curspeed = Player_GetRewindSpeed(client) * 4;
                if (curspeed > 64)
                {
                    curspeed = 1;
                }
                Player_SetRewindSpeed(client, curspeed);
                STR_OpenSegmentReplayMenu(client);
            }

            case JumpToStart:
            {
                Player_SetRewindFrame(client, 0);
                Player_SetPlaybackNeedsStateSync(client, true);
                SetPlayerReplayFrame(client, client, 0);
                STR_OpenSegmentReplayMenu(client);
            }

            case JumpToEnd:
            {
                int endFrame = Player_ClampRecordFrame(client, Player_GetRecordedFramesCount(client) - 1);
                Player_SetRewindFrame(client, endFrame);
                Player_SetPlaybackNeedsStateSync(client, true);
                SetPlayerReplayFrame(client, client, endFrame);
                STR_OpenSegmentReplayMenu(client);
            }

            case Menu_Debug:
            {
                STR_OpenDebugMenu(client);
            }

            case Menu_RelayRoute:
            {
                if (g_bRouteControlLoaded)
                {
                    RouteControl_OpenMenu(client);
                }
                else
                {
                    STR_PrintMessageToClient(client, "未加载 l4d2_route_control 随机路线控制插件");
                }
            }
        }
    }
    else if (action == MenuAction_Cancel)
    {
        ResetPlayerReplaySegment(client);
    }
    else if (action == MenuAction_End)
    {
        delete menu;
    }

    return 0;
}

//=============================================================================
// Debug 菜单
//=============================================================================

/**
 * @brief 打开 Debug 子菜单，列出自身与所有在线存活 Bot 的 HUD 开关。
 *
 * @param[in] client  客户端索引。
 */
public void STR_OpenDebugMenu(int client)
{
    Menu menu = new Menu(MenuHandler_Debug);
    menu.SetTitle("STR Debug");

    char display[64];
    FormatEx(display, sizeof(display), "%s 自身信息",
        (g_bDebugEnabled[client] && ((g_iDebugTargetMask[client] & (1 << client)) != 0)) ? "[★]" : "[ ]");
    menu.AddItem("self", display);

    for (int i = 1; i <= MaxClients; i++)
    {
        if (IsClientInGame(i) && IsFakeClient(i) && IsPlayerAlive(i))
        {
            char info[8];
            IntToString(i, info, sizeof(info));
            FormatEx(display, sizeof(display), "%s Bot: %N",
                (g_bDebugEnabled[client] && ((g_iDebugTargetMask[client] & (1 << i)) != 0)) ? "[★]" : "[ ]", i);
            menu.AddItem(info, display);
        }
    }

    menu.AddItem("close", "< 返回");
    menu.Display(client, MENU_TIME_FOREVER);
}

/**
 * @brief Debug 子菜单处理器，切换目标调试显示或返回主菜单。
 *
 * @param[in] menu    菜单句柄。
 * @param[in] action  菜单动作类型。
 * @param[in] param1  客户端索引。
 * @param[in] param2  选中项索引或取消原因。
 * @return            始终返回 0。
 */
public int MenuHandler_Debug(Menu menu, MenuAction action, int param1, int param2)
{
    int client = param1;

    if (action == MenuAction_Select)
    {
        char info[16];
        if (!menu.GetItem(param2, info, sizeof(info)))
        {
            return 0;
        }

        if (StrEqual(info, "close"))
        {
            STR_OpenSegmentReplayMenu(client);
        }
        else
        {
            int target = StringToInt(info);
            int bitTarget = (target == 0) ? client : target;

            g_iDebugTargetMask[client] ^= (1 << bitTarget);
            if ((g_iDebugTargetMask[client] & (1 << bitTarget)) != 0)
            {
                g_bDebugEnabled[client] = true;
                if (IsClientInGame(client))
                {
                    STR_InitDebugHUD();
                    Player_SetDebugHudNeedsClear(client, true);
                }
            }
            else if (g_iDebugTargetMask[client] == 0)
            {
                g_bDebugEnabled[client] = false;
            }

            STR_OpenDebugMenu(client);
        }
    }
    else if (action == MenuAction_End)
    {
        delete menu;
    }

    return 0;
}

//=============================================================================
// 控制台命令处理器
//=============================================================================

/**
 * @brief sm_str 命令处理器：打开主菜单。
 *
 * @param[in] client  命令发起者客户端索引。
 * @param[in] args    命令参数数量。
 * @return            始终返回 Plugin_Handled。
 */
public Action Cmd_STR_Main(int client, int args)
{
    if (client == 0)
    {
        ReplyToCommand(client, "[STR] - This command can only be used in-game.");
        return Plugin_Handled;
    }

    STR_OpenSegmentReplayMenu(client);
    return Plugin_Handled;
}

/**
 * @brief sm_loadfile 命令处理器：为指定客户端加载 .STR v2 文件。
 *
 * 用法：sm_loadfile <客户端索引> <文件名>
 *
 * @param[in] client  命令发起者客户端索引。
 * @param[in] args    命令参数数量。
 * @return            始终返回 Plugin_Handled。
 */
public Action Cmd_LoadFile(int client, int args)
{
    if (args == 2)
    {
        char sArg[128];
        GetCmdArg(1, sArg, sizeof(sArg));
        int target = StringToInt(sArg);

        if (target >= 1 && target <= MaxClients && IsClientInGame(target))
        {
            char info[PLATFORM_MAX_PATH];
            GetCmdArg(2, info, sizeof(info));

            char mapbuf[MAX_NAME_LENGTH];
            GetCurrentMap(mapbuf, sizeof(mapbuf));

            char filepath[PLATFORM_MAX_PATH];
            BuildReplayFilePath(mapbuf, info, filepath, sizeof(filepath));

            if (!LoadReplayFromFile(target, filepath))
            {
                STR_PrintMessageToClient(target, "\"%s\" 无法打开或格式不兼容", info);
                return Plugin_Handled;
            }

            Player_SetHasRun(target, true);
            STR_PrintMessageToAllClients("%N 已加载Replay(Cmd) \"%s\"", target, info);
        }
    }
    return Plugin_Handled;
}

/**
 * @brief sm_replay_continue 命令处理器：从 StartFrame 开始或继续同步回放。
 *
 * 用法：sm_replay_continue <客户端索引>
 *
 * @param[in] client  命令发起者客户端索引。
 * @param[in] args    命令参数数量。
 * @return            始终返回 Plugin_Handled。
 */
public Action Cmd_ReplayContinue(int client, int args)
{
    if (args == 1)
    {
        char sArg[128];
        GetCmdArg(1, sArg, sizeof(sArg));
        int target = StringToInt(sArg);

        if (target < 1 || target > MaxClients || !IsClientInGame(target))
        {
            return Plugin_Handled;
        }

        if (Player_GetIsFileLoaded(target))
        {
            int startFrame = Player_ClampRecordFrame(target, Player_GetStartFrame(target));
            Player_SetHasRun(target, true);
            Player_SetPlayingReplay(target, true);
            Player_SetRewindFrame(target, startFrame);
            Player_SetIsRewinding(target, false);
            Player_SetPlaybackNeedsStateSync(target, true);

            int lineSmooth = Player_GetEndFrame(target) - startFrame;
            if (lineSmooth < 1)
            {
                lineSmooth = 1;
            }
            Player_SetSmoothLineTickCount(target, lineSmooth);
            Player_SetSmoothLineDecrement(target, lineSmooth);

            g_bReplaySyncArmed[target] = true;
            if (g_iReplaySyncStartTick == -1)
            {
                g_iReplaySyncStartTick = GetGameTickCount() + 3;
            }
        }
        else
        {
            STR_PrintMessageToAllClients("%N的Replay文件没有加载.", target);
        }
    }
    return Plugin_Handled;
}

/**
 * @brief sm_replayrecord 命令处理器：开始录制指定客户端的动作帧。
 *
 * 用法：sm_replayrecord <客户端索引>
 *
 * @param[in] client  命令发起者客户端索引。
 * @param[in] args    命令参数数量。
 * @return            始终返回 Plugin_Handled。
 */
public Action Cmd_ReplayRecord(int client, int args)
{
    if (args == 1)
    {
        char sArg[128];
        GetCmdArg(1, sArg, sizeof(sArg));
        int target = StringToInt(sArg);

        if (target >= 1 && target <= MaxClients && IsClientInGame(target))
        {
            Player_SetIsSegmenting(target, true);
            Player_SetIsRewinding(target, false);
            Player_SetHasRun(target, false);
            Player_SetPlayingReplay(target, false);
            Player_CreateFrameArray(target);
            Player_SetRewindFrame(target, 0);

            STR_PrintMessageToAllClients("开始记录%N的Replay(Cmd)...", target);
            if (!IsFakeClient(target))
            {
                STR_OpenSegmentReplayMenu(target);
            }
        }
    }
    return Plugin_Handled;
}

/**
 * @brief sm_replaysave 命令处理器：保存指定客户端当前录制的 Replay 为 .STR v2 文件。
 *
 * 用法：sm_replaysave <客户端索引>
 *
 * @param[in] client  命令发起者客户端索引。
 * @param[in] args    命令参数数量。
 * @return            始终返回 Plugin_Handled。
 */
public Action Cmd_ReplaySave(int client, int args)
{
    if (args == 1)
    {
        char sArg[128];
        GetCmdArg(1, sArg, sizeof(sArg));
        int target = StringToInt(sArg);

        if (target < 1 || target > MaxClients || !IsClientInGame(target))
        {
            return Plugin_Handled;
        }

        Player_SetIsRewinding(target, false);

        if (Player_GetIsSegmenting(target) || GetClientTeam(target) == L4D2_TEAM_INFECTED)
        {
            char mapbuf[MAX_NAME_LENGTH];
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

            if (!SaveReplayToFile(target, filename))
            {
                STR_PrintMessageToAllClients("无法保存%N的Replay", target);
                return Plugin_Handled;
            }

            STR_PrintMessageToAllClients("已保存%N的Replay文件(Cmd)： \"%s\"", target, namebuf);
        }
        else
        {
            STR_PrintMessageToAllClients("%N没有在记录Replay.", target);
        }
    }
    else
    {
        STR_PrintMessageToClient(client, "Save参数有误.");
    }
    return Plugin_Handled;
}

/**
 * @brief sm_resetreplay 命令处理器：重置指定客户端的 Replay 状态。
 *
 * 用法：sm_resetreplay <客户端索引>
 *
 * @param[in] client  命令发起者客户端索引。
 * @param[in] args    命令参数数量。
 * @return            始终返回 Plugin_Handled。
 */
public Action Cmd_ResetReplay(int client, int args)
{
    if (args == 1)
    {
        char sArg[128];
        GetCmdArg(1, sArg, sizeof(sArg));
        int target = StringToInt(sArg);

        if (target >= 1 && target <= MaxClients && IsClientInGame(target))
        {
            ResetPlayerReplaySegment(target);
            STR_PrintMessageToClient(target, "Replay Reseted");
        }
    }
    return Plugin_Handled;
}

/**
 * @brief sm_smoothreplay 命令处理器：启动线性平滑过渡并监控进入范围自动续播。
 *
 * 用法：sm_smoothreplay <客户端索引>
 *
 * @param[in] client  命令发起者客户端索引。
 * @param[in] args    命令参数数量。
 * @return            始终返回 Plugin_Handled。
 */
public Action Cmd_SmoothReplay(int client, int args)
{
    if (args == 1)
    {
        char sArg[128];
        GetCmdArg(1, sArg, sizeof(sArg));
        int target = StringToInt(sArg);

        if (target < 1 || target > MaxClients || !IsClientInGame(target))
        {
            return Plugin_Handled;
        }

        if (Player_GetIsFileLoaded(target))
        {
            any frameinfo[FRAME_Length];
            int startIdx = Player_ClampRecordFrame(target, Player_GetStartFrame(target));
            int endIdx = Player_ClampRecordFrame(target, Player_GetEndFrame(target));

            Player_GetFrame(target, startIdx, frameinfo);
            float startPos[3];
            GetArrayVector3(frameinfo, FRAME_PosX, startPos);
            Player_SetSmoothStartPos(target, startPos);

            Player_GetFrame(target, endIdx, frameinfo);
            float endPos[3];
            GetArrayVector3(frameinfo, FRAME_PosX, endPos);
            Player_SetSmoothEndPos(target, endPos);

            Player_SetIsLinearTransition(target, true);
            CreateTimer(0.01, Timer_SmoothReplay, target, TIMER_REPEAT);

            STR_PrintMessageToAllClients("%N的Smooth设置成功", target);
        }
        else
        {
            STR_PrintMessageToAllClients("%N的Replay文件没有加载.", target);
        }
    }
    return Plugin_Handled;
}

/**
 * @brief 平滑续播检测定时器回调：当玩家落地且进入目标过渡距离时自动触发续播。
 *
 * @param[in] timer  定时器句柄。
 * @param[in] data   目标客户端索引。
 * @return           触发续播或玩家失效时返回 Plugin_Stop，否则 Plugin_Continue。
 */
public Action Timer_SmoothReplay(Handle timer, any data)
{
    int client = view_as<int>(data);
    if (client < 1 || client > MaxClients || !IsClientInGame(client) || !Player_GetIsLinearTransition(client))
    {
        return Plugin_Stop;
    }

    float fOrigin[3];
    GetClientAbsOrigin(client, fOrigin);

    float startPos[3], endPos[3];
    Player_GetSmoothStartPos(client, startPos);
    Player_GetSmoothEndPos(client, endPos);

    if (GetVectorDistance(endPos, fOrigin, false) < GetVectorDistance(startPos, endPos, false)
        && ((GetEntityFlags(client) & FL_ONGROUND) != 0))
    {
        ClientCommand(client, "sm_replay_continue %d", client);
        return Plugin_Stop;
    }
    return Plugin_Continue;
}

/**
 * @brief 延迟恢复录制定时器回调（菜单"继续(两秒后)"）。
 *
 * @param[in] timer  定时器句柄。
 * @param[in] data   目标客户端索引。
 * @return           始终返回 Plugin_Stop。
 */
public Action Timer_ResumeRecord(Handle timer, any data)
{
    int client = view_as<int>(data);
    if (client < 1 || client > MaxClients || !IsClientInGame(client))
    {
        return Plugin_Stop;
    }

    Player_SetIsRewinding(client, false);
    SetEntityMoveType(client, MOVETYPE_WALK);
    Player_SetLastPausedTick(client, Player_GetRewindFrame(client));
    Player_ResizeRecordFrameList(client, Player_GetRewindFrame(client));
    STR_OpenSegmentReplayMenu(client);
    return Plugin_Stop;
}

/**
 * @brief 延迟恢复回放并关闭菜单定时器回调。
 *
 * @param[in] timer  定时器句柄。
 * @param[in] data   目标客户端索引。
 * @return           始终返回 Plugin_Stop。
 */
public Action Timer_ResumePlayClose(Handle timer, any data)
{
    int client = view_as<int>(data);
    if (client < 1 || client > MaxClients || !IsClientInGame(client))
    {
        return Plugin_Stop;
    }

    Player_SetIsRewinding(client, false);
    Player_SetPlaybackNeedsStateSync(client, true);
    SetEntityMoveType(client, MOVETYPE_WALK);
    return Plugin_Stop;
}

/**
 * @brief sm_replay_pause 命令处理器：暂停指定客户端回放并锁定位置。
 *
 * 用法：sm_replay_pause <客户端索引>
 *
 * @param[in] client  命令发起者客户端索引。
 * @param[in] args    命令参数数量。
 * @return            始终返回 Plugin_Handled。
 */
public Action Cmd_ReplayPause(int client, int args)
{
    if (args == 1)
    {
        char sArg[128];
        GetCmdArg(1, sArg, sizeof(sArg));
        int target = StringToInt(sArg);

        if (target >= 1 && target <= MaxClients && IsClientInGame(target))
        {
            Player_SetIsPauseWhilePlaying(target, true);
            Player_SetIsRewinding(target, true);
            Player_SetPlaybackNeedsStateSync(target, true);
            RequestFrame(SetPlayerMoveTypeNone, target);
            STR_PrintMessageToAllClients("%N 的Replay已暂停.", target);
        }
    }
    else
    {
        STR_PrintMessageToClient(client, "输入参数错误");
    }
    return Plugin_Handled;
}

/**
 * @brief sm_replay_unpause 命令处理器：取消指定客户端暂停并在下一帧同步状态机恢复回放。
 *
 * 用法：sm_replay_unpause <客户端索引>
 *
 * @param[in] client  命令发起者客户端索引。
 * @param[in] args    命令参数数量。
 * @return            始终返回 Plugin_Handled。
 */
public Action Cmd_ReplayUnPause(int client, int args)
{
    if (args == 1)
    {
        char sArg[128];
        GetCmdArg(1, sArg, sizeof(sArg));
        int target = StringToInt(sArg);

        if (target >= 1 && target <= MaxClients && IsClientInGame(target))
        {
            Player_SetIsPauseWhilePlaying(target, false);
            Player_SetIsRewinding(target, false);
            Player_SetPlaybackNeedsStateSync(target, true);
            STR_PrintMessageToAllClients("%N 的Replay已取消暂停.", target);
        }
    }
    else
    {
        STR_PrintMessageToClient(client, "输入参数错误");
    }
    return Plugin_Handled;
}

/**
 * @brief sm_startframe / sm_endframe / sm_stopframe 命令组处理器。
 *
 * 用法：sm_startframe|sm_endframe|sm_stopframe <客户端索引> <帧号>
 *
 * @param[in] client  命令发起者客户端索引。
 * @param[in] args    命令参数数量。
 * @return            始终返回 Plugin_Handled。
 */
public Action Cmd_SetFrameParam(int client, int args)
{
    if (args == 2)
    {
        char sArgCmd[32], sArgVal[128];
        GetCmdArg(0, sArgCmd, sizeof(sArgCmd));
        GetCmdArg(1, sArgVal, sizeof(sArgVal));
        int target = StringToInt(sArgVal);

        if (target >= 1 && target <= MaxClients && IsClientInGame(target))
        {
            GetCmdArg(2, sArgVal, sizeof(sArgVal));
            int value = StringToInt(sArgVal);

            if (StrEqual(sArgCmd, "sm_startframe"))
            {
                Player_SetStartFrame(target, value);
                STR_PrintMessageToAllClients("%N 的StartFrame参数已设置为%d", target, value);
            }
            else if (StrEqual(sArgCmd, "sm_endframe"))
            {
                Player_SetEndFrame(target, value);
                STR_PrintMessageToAllClients("%N 的EndFrame参数已设置为%d", target, value);
            }
            else if (StrEqual(sArgCmd, "sm_stopframe"))
            {
                Player_SetStopFrame(target, value);
                STR_PrintMessageToAllClients("%N 的StopFrame参数已设置为%d", target, value);
            }
        }
    }
    else
    {
        STR_PrintMessageToClient(client, "输入参数错误");
    }
    return Plugin_Handled;
}

/**
 * @brief sm_replay_split 命令处理器：截取已加载 Replay 的闭区间 [起始帧, 结束帧] 保存为新文件。
 *
 * 用法：sm_replay_split <客户端索引> <起始帧> <结束帧>
 *
 * @param[in] client  命令发起者客户端索引。
 * @param[in] args    命令参数数量。
 * @return            始终返回 Plugin_Handled。
 */
public Action Cmd_ReplaySplit(int client, int args)
{
    if (args == 3)
    {
        char sArg[128];
        GetCmdArg(1, sArg, sizeof(sArg));
        int target = StringToInt(sArg);

        if (target >= 1 && target <= MaxClients && IsClientInGame(target) && Player_GetIsFileLoaded(target))
        {
            int framecount = Player_GetRecordedFramesCount(target);

            GetCmdArg(2, sArg, sizeof(sArg));
            int frame_start = StringToInt(sArg);
            GetCmdArg(3, sArg, sizeof(sArg));
            int frame_end = StringToInt(sArg);

            if (frame_start >= 0 && frame_start <= frame_end && frame_end < framecount)
            {
                char mapbuf[MAX_NAME_LENGTH];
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
                FormatEx(namebuf, sizeof(namebuf), "[%s] (%s)", mapbuf, timebuf);

                char filename[PLATFORM_MAX_PATH];
                FormatEx(filename, sizeof(filename), "%s/%s_Splited.STR", newdirbuf, namebuf);

                if (SplitReplayToFile(target, filename, frame_start, frame_end))
                {
                    STR_PrintMessageToClient(target, "保存Replay文件： \"%s_Splited\"", namebuf);
                }
                else
                {
                    STR_PrintMessageToAllClients("%N 分离Replay参数设置错误，请检查.", target);
                }
            }
            else
            {
                STR_PrintMessageToAllClients("%N 分离Replay参数设置错误，请检查（有效帧范围 0..%d）.", target, framecount - 1);
            }
        }
        else if (target >= 1 && target <= MaxClients && IsClientInGame(target))
        {
            STR_PrintMessageToAllClients("请先为玩家%N加载Replay.", target);
        }
    }
    else
    {
        STR_PrintMessageToClient(client, "输入参数错误");
    }
    return Plugin_Handled;
}

/**
 * @brief sm_removeslot 命令处理器：安全移除指定玩家对应武器槽位（1~5）的实体。
 *
 * 用法：sm_removeslot <客户端索引> <槽位编号1-5>
 *
 * @param[in] client  命令发起者客户端索引。
 * @param[in] args    命令参数数量。
 * @return            始终返回 Plugin_Handled。
 */
public Action Cmd_RemoveSlot(int client, int args)
{
    if (args == 2)
    {
        char sArg[128];
        GetCmdArg(1, sArg, sizeof(sArg));
        int target = StringToInt(sArg);

        if (target >= 1 && target <= MaxClients && IsClientInGame(target))
        {
            GetCmdArg(2, sArg, sizeof(sArg));
            int slotIndex = StringToInt(sArg);
            if (slotIndex < 1 || slotIndex > 5)
            {
                STR_PrintMessageToClient(client, "槽位编号无效（应为 1-5）");
                return Plugin_Handled;
            }

            int weaponEnt = GetPlayerWeaponSlot(target, slotIndex - 1);
            if (weaponEnt == -1 || !IsValidEntity(weaponEnt))
            {
                STR_PrintMessageToClient(client, "%N 的栏位 %d 为空，无需移除", target, slotIndex);
                return Plugin_Handled;
            }

            AcceptEntityInput(weaponEnt, "Kill");

            switch (slotIndex)
            {
                case 1: STR_PrintMessageToAllClients("%N 的主武器已移除", target);
                case 2: STR_PrintMessageToAllClients("%N 的副武器已移除", target);
                case 3: STR_PrintMessageToAllClients("%N 的投掷品已移除", target);
                case 4: STR_PrintMessageToAllClients("%N 的栏位4物品已移除", target);
                case 5: STR_PrintMessageToAllClients("%N 的栏位5物品已移除", target);
            }
        }
    }
    else
    {
        STR_PrintMessageToClient(client, "输入参数错误");
    }
    return Plugin_Handled;
}

/**
 * @brief sm_test 调试命令：在两个客户端当前坐标间绘制蓝色调试连线。
 *
 * 用法：sm_test <客户端1索引> <客户端2索引>
 *
 * @param[in] client  命令发起者客户端索引。
 * @param[in] args    命令参数数量。
 * @return            始终返回 Plugin_Handled。
 */
public Action Cmd_Test(int client, int args)
{
    if (args == 2)
    {
        char sArg[128];
        GetCmdArg(1, sArg, sizeof(sArg));
        int client1 = StringToInt(sArg);
        GetCmdArg(2, sArg, sizeof(sArg));
        int client2 = StringToInt(sArg);

        if (client1 >= 1 && client1 <= MaxClients && IsClientInGame(client1)
            && client2 >= 1 && client2 <= MaxClients && IsClientInGame(client2))
        {
            char sTrace[512];
            float pos[2][3];
            GetClientAbsOrigin(client1, pos[0]);
            GetClientAbsOrigin(client2, pos[1]);

            FormatEx(sTrace, sizeof(sTrace),
                "DebugDrawLine(Vector(%f, %f, %f), Vector(%f, %f, %f), 0, 0, 255, true, 86400);",
                pos[0][0], pos[0][1], pos[0][2], pos[1][0], pos[1][1], pos[1][2]);
            SetVariantString(sTrace);
            AcceptEntityInput(client1, "RunScriptCode");
        }
    }
    else
    {
        STR_PrintMessageToAllClients("参数错误(需要两个参数).");
    }
    return Plugin_Handled;
}

//=============================================================================
// 步进 / 倒带 / 快进控制
//=============================================================================

/**
 * @brief 在暂停/倒带状态下将当前帧向前推进指定帧数。
 *
 * @param[in] client  客户端索引。
 * @param[in] step    前进的帧数。
 * @return            始终返回 Plugin_Handled。
 */
public Action STR_StepForward(int client, int step)
{
    if (!Player_GetIsRewinding(client))
    {
        return Plugin_Handled;
    }

    int oldfactor = Player_GetRewindSpeed(client);
    Player_SetRewindSpeed(client, step);
    Player_SetHasFastForwardKeyDown(client, true);
    HandleReplayRewind(client);
    Player_SetRewindSpeed(client, oldfactor);
    Player_SetHasFastForwardKeyDown(client, false);
    Player_SetPlaybackNeedsStateSync(client, true);

    return Plugin_Handled;
}

/**
 * @brief 在暂停/倒带状态下将当前帧向后回退指定帧数。
 *
 * @param[in] client  客户端索引。
 * @param[in] step    后退的帧数。
 * @return            始终返回 Plugin_Handled。
 */
public Action STR_StepBack(int client, int step)
{
    if (!Player_GetIsRewinding(client))
    {
        return Plugin_Handled;
    }

    int oldfactor = Player_GetRewindSpeed(client);
    Player_SetRewindSpeed(client, step);
    Player_SetHasRewindKeyDown(client, true);
    HandleReplayRewind(client);
    Player_SetRewindSpeed(client, oldfactor);
    Player_SetHasRewindKeyDown(client, false);
    Player_SetPlaybackNeedsStateSync(client, true);

    return Plugin_Handled;
}

/**
 * @brief 按下持续倒带状态。
 *
 * @param[in] client  客户端索引。
 * @param[in] args    保留参数。
 * @return            始终返回 Plugin_Handled。
 */
public Action STR_RewindDown(int client, int args)
{
    if (!Player_GetIsRewinding(client))
    {
        return Plugin_Handled;
    }
    Player_SetHasRewindKeyDown(client, true);
    return Plugin_Handled;
}

/**
 * @brief 释放持续倒带状态。
 *
 * @param[in] client  客户端索引。
 * @param[in] args    保留参数。
 * @return            始终返回 Plugin_Handled。
 */
public Action STR_RewindUp(int client, int args)
{
    if (!Player_GetIsRewinding(client))
    {
        return Plugin_Handled;
    }
    Player_SetHasRewindKeyDown(client, false);
    return Plugin_Handled;
}

/**
 * @brief 按下持续快进状态。
 *
 * @param[in] client  客户端索引。
 * @param[in] args    保留参数。
 * @return            始终返回 Plugin_Handled。
 */
public Action STR_FastForwardDown(int client, int args)
{
    if (!Player_GetIsRewinding(client))
    {
        return Plugin_Handled;
    }
    Player_SetHasFastForwardKeyDown(client, true);
    return Plugin_Handled;
}

//=============================================================================
// 轨迹绘制
//=============================================================================

/**
 * @brief 用光束线绘制连续 20 个轨迹点（发送给全体客户端）。
 *
 * @param[in] sprite    光束精灵模型索引。
 * @param[in] points    连续 20 个三维轨迹点数组。
 * @param[in] lifetime  光束显示持续时间（秒）。
 * @param[in] color     RGBA 颜色数组。
 */
public void STR_DisplayTraceToAll(int sprite, const float points[20][3], float lifetime, const int color[4])
{
    for (int i = 0; i < 19; i++)
    {
        TE_SetupBeamPoints(points[i], points[i + 1], sprite, 0, 0, 0, lifetime, 1.0, 1.0, 5, 0.0, color, 0);
        TE_SendToAll();
    }
}

/**
 * @brief sm_replaydrawtrace 命令处理器：使用 VScript DebugDrawLine 绘制绿色 Replay 轨迹。
 *
 * 用法：sm_replaydrawtrace <客户端索引>
 *
 * @param[in] client  命令发起者客户端索引。
 * @param[in] args    命令参数数量。
 * @return            始终返回 Plugin_Handled。
 */
public Action Cmd_ReplayDrawTrace(int client, int args)
{
    if (args == 1)
    {
        char sArg[128];
        GetCmdArg(1, sArg, sizeof(sArg));
        int target = StringToInt(sArg);

        if (target < 1 || target > MaxClients || !IsClientInGame(target))
        {
            return Plugin_Handled;
        }

        if (Player_GetIsFileLoaded(target))
        {
            int length = Player_GetRecordedFramesCount(target);
            float pos[2][3];
            char sTrace[512];
            char sPerspective[8];
            strcopy(sPerspective, sizeof(sPerspective), b_ReplayDebug.BoolValue ? "true" : "false");

            any frameinfo[2][FRAME_Length];
            for (int i = 0; i < length - 1; i++)
            {
                Player_GetFrame(target, i, frameinfo[0]);
                GetArrayVector3(frameinfo[0], FRAME_PosX, pos[0]);
                Player_GetFrame(target, i + 1, frameinfo[1]);
                GetArrayVector3(frameinfo[1], FRAME_PosX, pos[1]);

                FormatEx(sTrace, sizeof(sTrace),
                    "DebugDrawLine(Vector(%f, %f, %f), Vector(%f, %f, %f), 0, 255, 0, %s, 86400);",
                    pos[0][0], pos[0][1], pos[0][2], pos[1][0], pos[1][1], pos[1][2], sPerspective);
                SetVariantString(sTrace);
                AcceptEntityInput(target, "RunScriptCode");
            }
            STR_PrintMessageToAllClients("绘制%N的Replay轨迹.", target);
        }
        else
        {
            SetVariantString("DebugDrawClear()");
            AcceptEntityInput(target, "RunScriptCode");
            STR_PrintMessageToAllClients("请先为玩家%N加载Replay.", target);
        }
    }
    else
    {
        STR_PrintMessageToClient(client, "参数错误(输入一个参数).");
    }
    return Plugin_Handled;
}

/**
 * @brief sm_replaydrawtrace_posmap 命令处理器：按 str_posmap_x/y/z 偏移绘制红色轨迹（电击器 Trick 调试）。
 *
 * 用法：sm_replaydrawtrace_posmap <客户端索引>
 *
 * @param[in] client  命令发起者客户端索引。
 * @param[in] args    命令参数数量。
 * @return            始终返回 Plugin_Handled。
 */
public Action Cmd_ReplayDrawTracePosMap(int client, int args)
{
    if (args == 1)
    {
        char sArg[128];
        GetCmdArg(1, sArg, sizeof(sArg));
        int target = StringToInt(sArg);

        if (target < 1 || target > MaxClients || !IsClientInGame(target))
        {
            return Plugin_Handled;
        }

        if (Player_GetIsFileLoaded(target))
        {
            float fPosMap[3];
            fPosMap[0] = g_ConVar_PosMap_x.FloatValue;
            fPosMap[1] = g_ConVar_PosMap_y.FloatValue;
            fPosMap[2] = g_ConVar_PosMap_z.FloatValue;

            int length = Player_GetRecordedFramesCount(target);
            float pos[2][3];
            char sTrace[512];
            char sPerspective[8];
            strcopy(sPerspective, sizeof(sPerspective), b_ReplayDebug.BoolValue ? "true" : "false");

            any frameinfo[2][FRAME_Length];
            for (int i = 0; i < length - 1; i++)
            {
                Player_GetFrame(target, i, frameinfo[0]);
                GetArrayVector3(frameinfo[0], FRAME_PosX, pos[0]);
                Player_GetFrame(target, i + 1, frameinfo[1]);
                GetArrayVector3(frameinfo[1], FRAME_PosX, pos[1]);

                FormatEx(sTrace, sizeof(sTrace),
                    "DebugDrawLine(Vector(%f, %f, %f), Vector(%f, %f, %f), 255, 0, 0, %s, 86400);",
                    pos[0][0] + fPosMap[0], pos[0][1] + fPosMap[1], pos[0][2] + fPosMap[2],
                    pos[1][0] + fPosMap[0], pos[1][1] + fPosMap[1], pos[1][2] + fPosMap[2],
                    sPerspective);
                SetVariantString(sTrace);
                AcceptEntityInput(target, "RunScriptCode");
            }
            STR_PrintMessageToAllClients("绘制%N的Replay轨迹(PosMap).", target);
        }
        else
        {
            SetVariantString("DebugDrawClear()");
            AcceptEntityInput(target, "RunScriptCode");
            STR_PrintMessageToAllClients("请先为玩家%N加载Replay.", target);
        }
    }
    else
    {
        STR_PrintMessageToClient(client, "参数错误(输入一个参数).");
    }
    return Plugin_Handled;
}

/**
 * @brief sm_replaydrawtraceclose 命令处理器：清除所有 DebugDrawLine 绘制的轨迹。
 *
 * 用法：sm_replaydrawtraceclose <客户端索引>
 *
 * @param[in] client  命令发起者客户端索引。
 * @param[in] args    命令参数数量。
 * @return            始终返回 Plugin_Handled。
 */
public Action Cmd_ReplayCloseDrawTrace(int client, int args)
{
    if (args == 1)
    {
        char sArg[128];
        GetCmdArg(1, sArg, sizeof(sArg));
        int target = StringToInt(sArg);

        if (target < 1 || target > MaxClients || !IsClientInGame(target))
        {
            return Plugin_Handled;
        }

        SetVariantString("DebugDrawClear()");
        AcceptEntityInput(target, "RunScriptCode");
        STR_PrintMessageToAllClients("轨迹绘制已关闭.");
    }
    return Plugin_Handled;
}

/**
 * @brief 在指定位置创建并发送调试光环（向目标客户端显示，保留兼容接口）。
 *
 * @param[in] client    接收光环的客户端索引。
 * @param[in] sprite    精灵模型索引。
 * @param[in] points    圆心世界坐标。
 * @param[in] radius    初始半径。
 * @param[in] lifetime  持续时长（秒）。
 */
public void STR_DisplayRingToClient(int client, int sprite, const float points[3], float radius, float lifetime)
{
    int color[4] = { 255, 0, 255, 255 };
    TE_SetupBeamRingPoint(points, radius, radius + 5.0, sprite, 0, 0, 0, lifetime, 2.0, 0.0, color, 0, 0);
    if (client >= 1 && client <= MaxClients && IsClientInGame(client))
    {
        TE_SendToClient(client);
    }
}
