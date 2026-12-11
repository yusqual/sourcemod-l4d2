#if defined STAPLAYER_INCLUDED
    #endinput
#endif
#define STAPLAYER_INCLUDED

#include "Formats.inc"
#include "Vector.inc"
#include "ReplayFrame.inc"

/**
 * @file STR/STAPlayer.inc
 * @brief 集中管理每个客户端的录制/回放/平滑/同步/调试状态。
 */

//=============================================================================
// 播放暂停状态
//=============================================================================

bool PauseWhilePlaying[MAXPLAYERS + 1];

/**
 * @brief 获取玩家回放中的强制暂停状态。
 *
 * @param[in] client  客户端索引。
 * @return            true 表示处于暂停状态。
 */
public bool Player_GetIsPauseWhilePlaying(int client)
{
    return PauseWhilePlaying[client];
}

/**
 * @brief 设置玩家回放中的强制暂停状态。
 *
 * @param[in] client  客户端索引。
 * @param[in] value   暂停开关。
 */
public void Player_SetIsPauseWhilePlaying(int client, bool value)
{
    PauseWhilePlaying[client] = value;
}

//=============================================================================
// 帧范围参数（StartFrame / EndFrame / PauseFrame / StopFrame）
//=============================================================================

int Frame_Start[MAXPLAYERS + 1];
int Frame_End[MAXPLAYERS + 1];
int Frame_Stop[MAXPLAYERS + 1];
int Pause_Stop[MAXPLAYERS + 1];

/**
 * @brief 设置玩家回放起始帧索引。
 *
 * @param[in] client  客户端索引。
 * @param[in] value   起始帧索引（0 起算）。
 */
public void Player_SetStartFrame(int client, int value)
{
    Frame_Start[client] = (value >= 0) ? value : 0;
}

/**
 * @brief 获取玩家回放起始帧索引。
 *
 * @param[in] client  客户端索引。
 * @return            起始帧索引。
 */
public int Player_GetStartFrame(int client)
{
    return Frame_Start[client];
}

/**
 * @brief 设置玩家线性平滑结束帧索引。
 *
 * @param[in] client  客户端索引。
 * @param[in] value   结束帧索引。
 */
public void Player_SetEndFrame(int client, int value)
{
    Frame_End[client] = (value >= 0) ? value : 0;
}

/**
 * @brief 获取玩家线性平滑结束帧索引。
 *
 * @param[in] client  客户端索引。
 * @return            结束帧索引。
 */
public int Player_GetEndFrame(int client)
{
    return Frame_End[client];
}

/**
 * @brief 设置玩家录制/回放暂停帧标记。
 *
 * @param[in] client  客户端索引。
 * @param[in] value   暂停帧索引。
 */
public void Player_SetPauseFrame(int client, int value)
{
    Frame_Stop[client] = (value >= 0) ? value : 0;
}

/**
 * @brief 获取玩家录制/回放暂停帧标记。
 *
 * @param[in] client  客户端索引。
 * @return            暂停帧索引。
 */
public int Player_GetPauseFrame(int client)
{
    return Frame_Stop[client];
}

/**
 * @brief 设置玩家回放自动停止帧索引（到达后停止或转入录制）。
 *
 * @param[in] client  客户端索引。
 * @param[in] value   停止帧索引。
 */
public void Player_SetStopFrame(int client, int value)
{
    Pause_Stop[client] = (value >= 0) ? value : 0;
}

/**
 * @brief 获取玩家回放自动停止帧索引。
 *
 * @param[in] client  客户端索引。
 * @return            停止帧索引。
 */
public int Player_GetStopFrame(int client)
{
    return Pause_Stop[client];
}

//=============================================================================
// 录制 / 倒带 / 播放核心状态
//=============================================================================

bool IsSegmenting[MAXPLAYERS + 1];
int LastPausedTick[MAXPLAYERS + 1];
bool IsRewinding[MAXPLAYERS + 1];
bool HasRun[MAXPLAYERS + 1];
bool IsPlayingReplay[MAXPLAYERS + 1];
int RewindSpeed[MAXPLAYERS + 1] = { 1, ... };

/**
 * @brief 获取玩家是否处于录制状态。
 *
 * @param[in] client  客户端索引。
 * @return            true 表示正在录制。
 */
public bool Player_GetIsSegmenting(int client)
{
    return IsSegmenting[client];
}

/**
 * @brief 设置玩家录制状态。
 *
 * @param[in] client  客户端索引。
 * @param[in] value   是否处于录制状态。
 */
public void Player_SetIsSegmenting(int client, bool value)
{
    IsSegmenting[client] = value;
}

/**
 * @brief 批量设置所有存活生还者的录制状态。
 *
 * @param[in] value  是否处于录制状态。
 */
public void Player_SetIsSegmentingAll(bool value)
{
    for (int i = 1; i <= MaxClients; i++)
    {
        if (IsClientInGame(i) && IsPlayerAlive(i) && GetClientTeam(i) == 2)
        {
            IsSegmenting[i] = value;
        }
    }
}

/**
 * @brief 获取玩家上次暂停录制时的帧索引。
 *
 * @param[in] client  客户端索引。
 * @return            上次暂停帧索引。
 */
public int Player_GetLastPausedTick(int client)
{
    return LastPausedTick[client];
}

/**
 * @brief 设置玩家上次暂停录制时的帧索引。
 *
 * @param[in] client  客户端索引。
 * @param[in] value   暂停帧索引。
 */
public void Player_SetLastPausedTick(int client, int value)
{
    LastPausedTick[client] = value;
}

/**
 * @brief 批量设置所有存活生还者的上次暂停帧索引。
 *
 * @param[in] value  暂停帧索引。
 */
public void Player_SetLastPausedTickAll(int value)
{
    for (int i = 1; i <= MaxClients; i++)
    {
        if (IsClientInGame(i) && IsPlayerAlive(i) && GetClientTeam(i) == 2)
        {
            LastPausedTick[i] = value;
        }
    }
}

/**
 * @brief 获取玩家是否处于倒带/暂停寻帧状态。
 *
 * @param[in] client  客户端索引。
 * @return            true 表示处于倒带/寻帧状态。
 */
public bool Player_GetIsRewinding(int client)
{
    return IsRewinding[client];
}

/**
 * @brief 设置玩家倒带/寻帧状态。
 *
 * @param[in] client  客户端索引。
 * @param[in] value   是否处于倒带/寻帧状态。
 */
public void Player_SetIsRewinding(int client, bool value)
{
    IsRewinding[client] = value;
}

/**
 * @brief 批量设置所有存活生还者的倒带状态。
 *
 * @param[in] value  是否处于倒带状态。
 */
public void Player_SetIsRewindingAll(bool value)
{
    for (int i = 1; i <= MaxClients; i++)
    {
        if (IsClientInGame(i) && IsPlayerAlive(i) && GetClientTeam(i) == 2)
        {
            IsRewinding[i] = value;
        }
    }
}

/**
 * @brief 获取玩家是否拥有已就绪的录制/加载片段。
 *
 * @param[in] client  客户端索引。
 * @return            true 表示已有可操作片段。
 */
public bool Player_GetHasRun(int client)
{
    return HasRun[client];
}

/**
 * @brief 设置玩家是否拥有已就绪的录制/加载片段。
 *
 * @param[in] client  客户端索引。
 * @param[in] value   状态值。
 */
public void Player_SetHasRun(int client, bool value)
{
    HasRun[client] = value;
}

/**
 * @brief 批量设置所有存活生还者的 HasRun 状态。
 *
 * @param[in] value  状态值。
 */
public void Player_SetHasRunAll(bool value)
{
    for (int i = 1; i <= MaxClients; i++)
    {
        if (IsClientInGame(i) && IsPlayerAlive(i) && GetClientTeam(i) == 2)
        {
            HasRun[i] = value;
        }
    }
}

/**
 * @brief 获取玩家是否正在播放 Replay。
 *
 * @param[in] client  客户端索引。
 * @return            true 表示正在播放 Replay。
 */
public bool Player_GetIsPlayingReplay(int client)
{
    return IsPlayingReplay[client];
}

/**
 * @brief 设置玩家 Replay 播放状态。
 *
 * @param[in] client  客户端索引。
 * @param[in] value   是否正在播放。
 */
public void Player_SetPlayingReplay(int client, bool value)
{
    IsPlayingReplay[client] = value;
}

/**
 * @brief 批量设置所有存活生还者的 Replay 播放状态。
 *
 * @param[in] value  是否正在播放。
 */
public void Player_SetPlayingReplayAll(bool value)
{
    for (int i = 1; i <= MaxClients; i++)
    {
        if (IsClientInGame(i) && IsPlayerAlive(i) && GetClientTeam(i) == 2)
        {
            IsPlayingReplay[i] = value;
        }
    }
}

/**
 * @brief 设置玩家步进/倒带倍率。
 *
 * @param[in] client  客户端索引。
 * @param[in] value   每次跳转的帧数。
 */
public void Player_SetRewindSpeed(int client, int value)
{
    RewindSpeed[client] = (value > 0) ? value : 1;
}

/**
 * @brief 获取玩家步进/倒带倍率。
 *
 * @param[in] client  客户端索引。
 * @return            每次跳转的帧数。
 */
public int Player_GetRewindSpeed(int client)
{
    return RewindSpeed[client];
}

//=============================================================================
// 帧数据动态数组管理
//=============================================================================

ArrayList RecordFramesList[MAXPLAYERS + 1];

/**
 * @brief 为玩家创建新的帧数据数组（自动释放旧数组以防止句柄泄漏）。
 *
 * @param[in] client  客户端索引。
 */
public void Player_CreateFrameArray(int client)
{
    if (RecordFramesList[client] != null)
    {
        delete RecordFramesList[client];
    }
    RecordFramesList[client] = new ArrayList(FRAME_Length);
}

/**
 * @brief 获取玩家的帧数据 ArrayList 句柄。
 *
 * @param[in] client  客户端索引。
 * @return            ArrayList 句柄，未初始化时为 null。
 */
public ArrayList Player_GetRecordFramesList(int client)
{
    return RecordFramesList[client];
}

/**
 * @brief 向玩家帧数组尾部追加一帧数据。
 *
 * @param[in] client     客户端索引。
 * @param[in] frameinfo  待写入的单帧数据数组（长度为 FRAME_Length）。
 */
public void Player_PushFrame(int client, const any frameinfo[FRAME_Length])
{
    if (RecordFramesList[client] != null)
    {
        RecordFramesList[client].PushArray(frameinfo, FRAME_Length);
    }
}

/**
 * @brief 读取玩家帧数组中指定索引处的帧数据。
 *
 * @param[in]  client     客户端索引。
 * @param[in]  index      帧索引（0 起算）。
 * @param[out] frameinfo  接收帧数据的输出数组。
 */
public void Player_GetFrame(int client, int index, any frameinfo[FRAME_Length])
{
    if (RecordFramesList[client] != null && index >= 0 && index < RecordFramesList[client].Length)
    {
        RecordFramesList[client].GetArray(index, frameinfo, FRAME_Length);
    }
}

/**
 * @brief 覆写玩家帧数组中指定索引处的帧数据。
 *
 * 用于在 OnPlayerRunCmdPost 中向当帧补记 IN_IDLE / IN_TAKEOVER 及接管视角。
 *
 * @param[in] client     客户端索引。
 * @param[in] index      帧索引（0 起算）。
 * @param[in] frameinfo  要写回的单帧数据数组。
 */
public void Player_SetFrame(int client, int index, const any frameinfo[FRAME_Length])
{
    if (RecordFramesList[client] != null && index >= 0 && index < RecordFramesList[client].Length)
    {
        RecordFramesList[client].SetArray(index, frameinfo, FRAME_Length);
    }
}

/**
 * @brief 获取玩家当前已录制或已加载的总帧数。
 *
 * @param[in] client  客户端索引。
 * @return            总帧数，未初始化时返回 0。
 */
public int Player_GetRecordedFramesCount(int client)
{
    if (RecordFramesList[client] == null)
    {
        return 0;
    }
    return RecordFramesList[client].Length;
}

/**
 * @brief 调整玩家帧数组长度（常用于截断后续帧继续录制）。
 *
 * @param[in] client   客户端索引。
 * @param[in] newsize  新的数组长度（须 >= 0）。
 */
public void Player_ResizeRecordFrameList(int client, int newsize)
{
    if (RecordFramesList[client] != null && newsize >= 0)
    {
        RecordFramesList[client].Resize(newsize);
    }
}

/**
 * @brief 清空并释放玩家的帧数据数组句柄。
 *
 * @param[in] client  客户端索引。
 */
public void Player_DeleteRecordFrames(int client)
{
    if (RecordFramesList[client] != null)
    {
        RecordFramesList[client].Clear();
        delete RecordFramesList[client];
    }
}

//=============================================================================
// 播放/寻帧指针与步进按键状态
//=============================================================================

int CurrentRewindFrame[MAXPLAYERS + 1];
int PreRewindFrame[MAXPLAYERS + 1];
int StartTimeReplayTick[MAXPLAYERS + 1];
bool HasFastForwardKeyDown[MAXPLAYERS + 1];
bool HasRewindKeyDown[MAXPLAYERS + 1];

/**
 * @brief 获取玩家当前播放/倒带帧索引。
 *
 * @param[in] client  客户端索引。
 * @return            当前帧索引。
 */
public int Player_GetRewindFrame(int client)
{
    return CurrentRewindFrame[client];
}

/**
 * @brief 设置玩家当前播放/倒带帧索引。
 *
 * @param[in] client  客户端索引。
 * @param[in] value   目标帧索引。
 */
public void Player_SetRewindFrame(int client, int value)
{
    CurrentRewindFrame[client] = value;
}

/**
 * @brief 将玩家当前帧索引加 1。
 *
 * @param[in] client  客户端索引。
 */
public void Player_IncrementRewindFrame(int client)
{
    ++CurrentRewindFrame[client];
}

/**
 * @brief 将玩家当前帧索引减 1。
 *
 * @param[in] client  客户端索引。
 */
public void Player_DecrementRewindFrame(int client)
{
    --CurrentRewindFrame[client];
}

/**
 * @brief 计算并返回偏移指定帧数后的预读帧索引。
 *
 * @param[in] client  客户端索引。
 * @param[in] pre     相对当前帧的偏移量。
 * @return            偏移后的帧索引。
 */
public int Player_PreRewindFrame(int client, int pre)
{
    PreRewindFrame[client] = CurrentRewindFrame[client] + pre;
    return PreRewindFrame[client];
}

/**
 * @brief 获取计时起点帧索引。
 *
 * @param[in] client  客户端索引。
 * @return            计时起点帧索引。
 */
public int Player_GetStartTimeReplayTick(int client)
{
    return StartTimeReplayTick[client];
}

/**
 * @brief 设置计时起点帧索引。
 *
 * @param[in] client  客户端索引。
 * @param[in] value   计时起点帧索引。
 */
public void Player_SetStartTimeReplayTick(int client, int value)
{
    StartTimeReplayTick[client] = value;
}

/**
 * @brief 获取玩家是否按住快进键。
 *
 * @param[in] client  客户端索引。
 * @return            true 表示处于快进状态。
 */
public bool Player_GetHasFastForwardKeyDown(int client)
{
    return HasFastForwardKeyDown[client];
}

/**
 * @brief 设置玩家快进键状态。
 *
 * @param[in] client  客户端索引。
 * @param[in] value   是否按住快进。
 */
public void Player_SetHasFastForwardKeyDown(int client, bool value)
{
    HasFastForwardKeyDown[client] = value;
}

/**
 * @brief 获取玩家是否按住倒带键。
 *
 * @param[in] client  客户端索引。
 * @return            true 表示处于倒带状态。
 */
public bool Player_GetHasRewindKeyDown(int client)
{
    return HasRewindKeyDown[client];
}

/**
 * @brief 设置玩家倒带键状态。
 *
 * @param[in] client  客户端索引。
 * @param[in] value   是否按住倒带。
 */
public void Player_SetHasRewindKeyDown(int client, bool value)
{
    HasRewindKeyDown[client] = value;
}

/**
 * @brief 将帧索引钳制在玩家有效帧范围 [0, count - 1] 内。
 *
 * @param[in] client  客户端索引。
 * @param[in] frame   原始帧索引。
 * @return            合法帧索引（若无帧数据则返回 0）。
 */
public int Player_ClampRecordFrame(int client, int frame)
{
    int count = Player_GetRecordedFramesCount(client);
    if (count <= 0 || frame < 0)
    {
        return 0;
    }

    if (frame >= count)
    {
        return count - 1;
    }

    return frame;
}

/**
 * @brief 向指定玩家聊天框输出当前录制/回放状态摘要（调试用）。
 *
 * @param[in] client  客户端索引。
 */
public void Player_PrintInfo(int client)
{
    PrintToChat(client, "============= Player_PrintInfo");
    PrintToChat(client, "IsSegmenting = %d", IsSegmenting[client]);
    PrintToChat(client, "IsRewinding = %d", IsRewinding[client]);
    PrintToChat(client, "HasRun = %d", HasRun[client]);
    PrintToChat(client, "PlayingReplay = %d", IsPlayingReplay[client]);
    PrintToChat(client, "CurrentRewindFrame = %d", CurrentRewindFrame[client]);
}

//=============================================================================
// 聊天消息输出
//=============================================================================

/**
 * @brief 附加 STR 彩色前缀后向全体玩家广播格式化聊天消息。
 *
 * @param[in] format  格式化模板字符串。
 * @param[in] ...     可变格式化参数。
 */
public void STR_PrintMessageToAllClients(const char[] format, any ...)
{
    char message[255];
    message[0] = '\0';

    char outmessage[255];

    if (IsSource2009())
    {
        StrCat(message, sizeof(message), STR_MessagePrefix);
    }
    else
    {
        StrCat(message, sizeof(message), STR_CSGOMessagePrefix);
    }

    StrCat(message, sizeof(message), format);
    VFormat(outmessage, sizeof(outmessage), message, 2);

    CPrintToChatAll("%s", outmessage);
}

/**
 * @brief 附加 STR 彩色前缀后向单个客户端发送格式化聊天消息。
 *
 * @param[in] client  目标客户端索引。
 * @param[in] format  格式化模板字符串。
 * @param[in] ...     可变格式化参数。
 */
public void STR_PrintMessageToClient(int client, const char[] format, any ...)
{
    if (client < 1 || client > MaxClients || !IsClientInGame(client))
    {
        return;
    }

    char message[255];
    message[0] = '\0';

    char outmessage[255];

    if (IsSource2009())
    {
        StrCat(message, sizeof(message), STR_MessagePrefix);
    }
    else
    {
        StrCat(message, sizeof(message), STR_CSGOMessagePrefix);
    }

    StrCat(message, sizeof(message), format);
    VFormat(outmessage, sizeof(outmessage), message, 3);

    CPrintToChat(client, "%s", outmessage);
}

//=============================================================================
// 自由视角平滑缓冲（每客户端独立，避免多人同时按 IN_ZOOM 互踩）
//=============================================================================

int g_iAngleSmooth[MAXPLAYERS + 1];
bool g_bZoomSlowdownActive[MAXPLAYERS + 1];
float g_fSmoothRefFrameAngles[MAXPLAYERS + 1][2];
float g_fSmoothCurrentAngles[MAXPLAYERS + 1][3];
float g_fSmoothPrevFrameAngles[MAXPLAYERS + 1][2];

/**
 * @brief 获取玩家自由视角平滑过渡剩余 tick 数。
 *
 * @param[in] client  客户端索引。
 * @return            剩余平滑 tick 数。
 */
public int Player_GetAngleSmooth(int client)
{
    return g_iAngleSmooth[client];
}

/**
 * @brief 设置玩家自由视角平滑过渡剩余 tick 数。
 *
 * @param[in] client  客户端索引。
 * @param[in] value   平滑 tick 数。
 */
public void Player_SetAngleSmooth(int client, int value)
{
    g_iAngleSmooth[client] = value;
}

/**
 * @brief 获取玩家是否正因按住 IN_ZOOM 触发了慢动作倍速。
 *
 * @param[in] client  客户端索引。
 * @return            true 表示处于 IN_ZOOM 降速状态。
 */
public bool Player_GetZoomSlowdownActive(int client)
{
    return g_bZoomSlowdownActive[client];
}

/**
 * @brief 设置玩家 IN_ZOOM 慢动作倍速状态标记。
 *
 * @param[in] client  客户端索引。
 * @param[in] value   是否处于降速状态。
 */
public void Player_SetZoomSlowdownActive(int client, bool value)
{
    g_bZoomSlowdownActive[client] = value;
}

//=============================================================================
// 线性平滑过渡状态（sm_smoothreplay）
//=============================================================================

bool g_bIsLinearTransition[MAXPLAYERS + 1];
float g_fSmoothStartPos[MAXPLAYERS + 1][3];
float g_fSmoothEndPos[MAXPLAYERS + 1][3];
float g_fSmoothStartAngles[MAXPLAYERS + 1][3];
float g_fSmoothEndFrameAngles[MAXPLAYERS + 1][2];
int g_iSmoothLineTickCount[MAXPLAYERS + 1];
int g_iSmoothLineDecrement[MAXPLAYERS + 1];

/**
 * @brief 获取玩家是否处于线性位置/视角平滑过渡状态。
 *
 * @param[in] client  客户端索引。
 * @return            true 表示处于线性平滑过渡中。
 */
public bool Player_GetIsLinearTransition(int client)
{
    return g_bIsLinearTransition[client];
}

/**
 * @brief 设置玩家线性位置/视角平滑过渡状态。
 *
 * @param[in] client  客户端索引。
 * @param[in] value   开关状态。
 */
public void Player_SetIsLinearTransition(int client, bool value)
{
    g_bIsLinearTransition[client] = value;
}

/**
 * @brief 获取线性平滑起始位置。
 *
 * @param[in]  client  客户端索引。
 * @param[out] out     输出三维坐标。
 */
public void Player_GetSmoothStartPos(int client, float out[3])
{
    CopyVector3ToVector3(g_fSmoothStartPos[client], out);
}

/**
 * @brief 设置线性平滑起始位置。
 *
 * @param[in] client  客户端索引。
 * @param[in] value   起始三维坐标。
 */
public void Player_SetSmoothStartPos(int client, const float value[3])
{
    CopyVector3ToVector3(value, g_fSmoothStartPos[client]);
}

/**
 * @brief 获取线性平滑目标结束位置。
 *
 * @param[in]  client  客户端索引。
 * @param[out] out     输出三维坐标。
 */
public void Player_GetSmoothEndPos(int client, float out[3])
{
    CopyVector3ToVector3(g_fSmoothEndPos[client], out);
}

/**
 * @brief 设置线性平滑目标结束位置。
 *
 * @param[in] client  客户端索引。
 * @param[in] value   目标三维坐标。
 */
public void Player_SetSmoothEndPos(int client, const float value[3])
{
    CopyVector3ToVector3(value, g_fSmoothEndPos[client]);
}

/**
 * @brief 获取线性平滑起始视角。
 *
 * @param[in]  client  客户端索引。
 * @param[out] out     输出三维视角向量。
 */
public void Player_GetSmoothStartAngles(int client, float out[3])
{
    CopyVector3ToVector3(g_fSmoothStartAngles[client], out);
}

/**
 * @brief 设置线性平滑起始视角。
 *
 * @param[in] client  客户端索引。
 * @param[in] value   起始三维视角向量。
 */
public void Player_SetSmoothStartAngles(int client, const float value[3])
{
    CopyVector3ToVector3(value, g_fSmoothStartAngles[client]);
}

/**
 * @brief 获取线性平滑结束帧视角（俯仰/偏航）。
 *
 * @param[in]  client  客户端索引。
 * @param[out] out     输出二维视角。
 */
public void Player_GetSmoothEndFrameAngles(int client, float out[2])
{
    out[0] = g_fSmoothEndFrameAngles[client][0];
    out[1] = g_fSmoothEndFrameAngles[client][1];
}

/**
 * @brief 设置线性平滑结束帧视角（俯仰/偏航）。
 *
 * @param[in] client  客户端索引。
 * @param[in] value   目标二维视角。
 */
public void Player_SetSmoothEndFrameAngles(int client, const float value[2])
{
    g_fSmoothEndFrameAngles[client][0] = value[0];
    g_fSmoothEndFrameAngles[client][1] = value[1];
}

/**
 * @brief 获取线性平滑总 tick 数。
 *
 * @param[in] client  客户端索引。
 * @return            总 tick 数。
 */
public int Player_GetSmoothLineTickCount(int client)
{
    return g_iSmoothLineTickCount[client];
}

/**
 * @brief 设置线性平滑总 tick 数。
 *
 * @param[in] client  客户端索引。
 * @param[in] value   总 tick 数。
 */
public void Player_SetSmoothLineTickCount(int client, int value)
{
    g_iSmoothLineTickCount[client] = value;
}

/**
 * @brief 获取线性平滑剩余递减 tick 数。
 *
 * @param[in] client  客户端索引。
 * @return            剩余 tick 数。
 */
public int Player_GetSmoothLineDecrement(int client)
{
    return g_iSmoothLineDecrement[client];
}

/**
 * @brief 设置线性平滑剩余递减 tick 数。
 *
 * @param[in] client  客户端索引。
 * @param[in] value   剩余 tick 数。
 */
public void Player_SetSmoothLineDecrement(int client, int value)
{
    g_iSmoothLineDecrement[client] = value;
}

//=============================================================================
// 轨迹绘制、已加载文件、闲置标记、倍速快照
//=============================================================================

int g_iTraceLine[MAXPLAYERS + 1];
bool g_bIsFileLoaded[MAXPLAYERS + 1];
char g_sLoadedFileName[MAXPLAYERS + 1][PLATFORM_MAX_PATH];
int g_iIdleFlags[MAXPLAYERS + 1];
float g_fPlaybackTimeScale[MAXPLAYERS + 1] = { 1.0, ... };

/**
 * @brief 获取玩家轨迹绘制当前行索引。
 *
 * @param[in] client  客户端索引。
 * @return            行索引。
 */
public int Player_GetTraceLine(int client)
{
    return g_iTraceLine[client];
}

/**
 * @brief 设置玩家轨迹绘制当前行索引。
 *
 * @param[in] client  客户端索引。
 * @param[in] value   行索引。
 */
public void Player_SetTraceLine(int client, int value)
{
    g_iTraceLine[client] = value;
}

/**
 * @brief 获取玩家是否已加载 Replay 文件。
 *
 * @param[in] client  客户端索引。
 * @return            true 表示已加载。
 */
public bool Player_GetIsFileLoaded(int client)
{
    return g_bIsFileLoaded[client];
}

/**
 * @brief 设置玩家 Replay 文件加载标记。
 *
 * @param[in] client  客户端索引。
 * @param[in] value   加载标记。
 */
public void Player_SetIsFileLoaded(int client, bool value)
{
    g_bIsFileLoaded[client] = value;
}

/**
 * @brief 获取玩家已加载的 Replay 文件名（不含路径）。
 *
 * @param[in]  client  客户端索引。
 * @param[out] buffer  输出缓冲区。
 * @param[in]  maxlen  缓冲区大小。
 */
public void Player_GetLoadedFileName(int client, char[] buffer, int maxlen)
{
    strcopy(buffer, maxlen, g_sLoadedFileName[client]);
}

/**
 * @brief 设置玩家已加载的 Replay 文件名。
 *
 * @param[in] client    客户端索引。
 * @param[in] filename  文件名（不含路径）。
 */
public void Player_SetLoadedFileName(int client, const char[] filename)
{
    strcopy(g_sLoadedFileName[client], PLATFORM_MAX_PATH, filename);
}

/**
 * @brief 获取玩家待写入录制帧的闲置/接管标志位。
 *
 * @param[in] client  客户端索引。
 * @return            按位组合的 STR_BTN_IDLE / STR_BTN_TAKEOVER 标志。
 */
public int Player_GetIdleFlags(int client)
{
    return g_iIdleFlags[client];
}

/**
 * @brief 直接设置玩家的闲置/接管标志位。
 *
 * @param[in] client  客户端索引。
 * @param[in] value   标志位值。
 */
public void Player_SetIdleFlags(int client, int value)
{
    g_iIdleFlags[client] = value;
}

/**
 * @brief 按位追加玩家的闲置/接管标志位。
 *
 * @param[in] client  客户端索引。
 * @param[in] value   要追加的标志位（STR_BTN_IDLE 或 STR_BTN_TAKEOVER）。
 */
public void Player_AddIdleFlags(int client, int value)
{
    g_iIdleFlags[client] |= value;
}

/**
 * @brief 清空玩家的闲置/接管标志位。
 *
 * @param[in] client  客户端索引。
 */
public void Player_ClearIdleFlags(int client)
{
    g_iIdleFlags[client] = 0;
}

/**
 * @brief 获取播放起始时记录的 host_timescale 倍速快照。
 *
 * @param[in] client  客户端索引。
 * @return            倍速值。
 */
public float Player_GetPlaybackTimeScale(int client)
{
    return g_fPlaybackTimeScale[client];
}

/**
 * @brief 记录播放起始时的 host_timescale 倍速快照。
 *
 * @param[in] client  客户端索引。
 * @param[in] value   倍速值。
 */
public void Player_SetPlaybackTimeScale(int client, float value)
{
    g_fPlaybackTimeScale[client] = (value > 0.0) ? value : 1.0;
}

//=============================================================================
// 精确回放同步、脚本自由视角覆盖、多人同步与 Debug HUD 状态
//=============================================================================

int g_iReplaySyncStartTick = -1;
bool g_bReplaySyncArmed[MAXPLAYERS + 1];
bool g_bPlaybackNeedsStateSync[MAXPLAYERS + 1];
bool g_bScriptFreeAngle[MAXPLAYERS + 1];
bool g_bDebugEnabled[MAXPLAYERS + 1];
int g_iDebugTargetMask[MAXPLAYERS + 1];
bool g_bDebugHudNeedsClear[MAXPLAYERS + 1];

/**
 * @brief 获取玩家是否已进入多人同步播放武装等待状态。
 *
 * @param[in] client  客户端索引。
 * @return            true 表示正在等待全局同步 tick。
 */
public bool Player_GetIsReplaySyncArmed(int client)
{
    return g_bReplaySyncArmed[client];
}

/**
 * @brief 设置玩家的多人同步播放武装等待状态。
 *
 * @param[in] client  客户端索引。
 * @param[in] value   武装状态。
 */
public void Player_SetReplaySyncArmed(int client, bool value)
{
    g_bReplaySyncArmed[client] = value;
}

/**
 * @brief 仅当当前没有任何客户端处于武装等待时，复位全局同步起始 tick。
 */
public void Player_TryResetGlobalSyncTick()
{
    for (int i = 1; i <= MAXPLAYERS; i++)
    {
        if (g_bReplaySyncArmed[i])
        {
            return;
        }
    }
    g_iReplaySyncStartTick = -1;
}

/**
 * @brief 获取玩家下一回放帧是否需要执行边沿按钮与蹲伏状态机同步。
 *
 * @param[in] client  客户端索引。
 * @return            true 表示需要执行一次状态同步。
 */
public bool Player_GetPlaybackNeedsStateSync(int client)
{
    return g_bPlaybackNeedsStateSync[client];
}

/**
 * @brief 设置玩家下一回放帧是否需要执行状态同步。
 *
 * @param[in] client  客户端索引。
 * @param[in] value   true 表示起播/寻帧/恢复后的首帧需同步物理状态机。
 */
public void Player_SetPlaybackNeedsStateSync(int client, bool value)
{
    g_bPlaybackNeedsStateSync[client] = value;
}

/**
 * @brief 获取外部 VScript 自由视角覆盖开关状态。
 *
 * 开启时回放不锁定 pl.v_angle（交由外部脚本控制瞄准），但保持 wishangles 按录像方向移动。
 *
 * @param[in] client  客户端索引。
 * @return            true 表示已启用外部自由视角覆盖。
 */
public bool Player_GetScriptFreeAngle(int client)
{
    return g_bScriptFreeAngle[client];
}

/**
 * @brief 设置外部 VScript 自由视角覆盖开关状态。
 *
 * @param[in] client  客户端索引。
 * @param[in] value   开关状态。
 */
public void Player_SetScriptFreeAngle(int client, bool value)
{
    g_bScriptFreeAngle[client] = value;
}

/**
 * @brief 获取客户端的 Debug HUD 是否需要在关闭后执行一次清屏。
 *
 * @param[in] client  客户端索引。
 * @return            true 表示上次绘制过 HUD，关闭后需清屏一次。
 */
public bool Player_GetDebugHudNeedsClear(int client)
{
    return g_bDebugHudNeedsClear[client];
}

/**
 * @brief 设置客户端的 Debug HUD 清屏标记。
 *
 * @param[in] client  客户端索引。
 * @param[in] value   清屏标记。
 */
public void Player_SetDebugHudNeedsClear(int client, bool value)
{
    g_bDebugHudNeedsClear[client] = value;
}

//=============================================================================
// 状态总复位
//=============================================================================

/**
 * @brief 重置指定客户端所有与录制/回放相关的状态。
 *
 * 在停止播放、播放结束、连接断开或地图切换时调用。若该客户端正因 IN_ZOOM
 * 降速则自动恢复倍速，并仅在无其他武装玩家时复位全局同步 tick。
 *
 * @param[in] client  客户端索引（1 到 MAXPLAYERS）。
 */
public void Player_ResetAllReplayState(int client)
{
    if (client < 1 || client > MAXPLAYERS)
    {
        return;
    }

    if (g_bZoomSlowdownActive[client])
    {
        g_bZoomSlowdownActive[client] = false;
        if (g_ConVar_HostTimescale != null)
        {
            g_ConVar_HostTimescale.SetFloat(g_fPlaybackTimeScale[client], true, true);
        }
    }

    Player_SetIsSegmenting(client, false);
    Player_SetIsRewinding(client, false);
    Player_SetHasRun(client, false);
    Player_SetPlayingReplay(client, false);
    Player_SetRewindFrame(client, 0);
    Player_SetStartFrame(client, 0);
    Player_SetEndFrame(client, 0);
    Player_SetPauseFrame(client, 0);
    Player_SetStopFrame(client, 0);
    Player_DeleteRecordFrames(client);
    Player_SetIsPauseWhilePlaying(client, false);
    Player_SetIsLinearTransition(client, false);
    Player_SetAngleSmooth(client, 0);
    Player_SetSmoothLineTickCount(client, 0);
    Player_SetSmoothLineDecrement(client, 0);
    Player_SetIsFileLoaded(client, false);
    g_sLoadedFileName[client][0] = '\0';
    Player_SetTraceLine(client, 0);
    Player_ClearIdleFlags(client);
    Player_SetPlaybackNeedsStateSync(client, false);
    Player_SetScriptFreeAngle(client, false);
    Player_SetHasFastForwardKeyDown(client, false);
    Player_SetHasRewindKeyDown(client, false);

    g_fSmoothRefFrameAngles[client][0] = 0.0;
    g_fSmoothRefFrameAngles[client][1] = 0.0;
    ZeroVector3(g_fSmoothCurrentAngles[client]);
    g_fSmoothPrevFrameAngles[client][0] = 0.0;
    g_fSmoothPrevFrameAngles[client][1] = 0.0;

    g_bReplaySyncArmed[client] = false;
    Player_TryResetGlobalSyncTick();
}
