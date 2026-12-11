#if defined REPLAYRECORDING_INCLUDED
    #endinput
#endif
#define REPLAYRECORDING_INCLUDED

#include "STAPlayer.inc"
#include "ReplayFrame.inc"
#include "ItemList.inc"

/**
 * @file STR/ReplayRecording.inc
 * @brief .STR v2 逐帧录制管线（含精确当帧 wishangles、物理与蹲伏状态机快照及 Post 阶段闲置/接管补正）。
 */

/**
 * @brief 将武器实体类名映射为 g_Items 中的整数索引。
 *
 * @param[in] weapon  武器实体索引，若 <= 0 或无效实体则返回 0。
 * @return            映射后的 g_Items 索引（0 表示空或未收录）。
 */
static int WeaponToItemIndex(int weapon)
{
    if (weapon <= 0 || !IsValidEntity(weapon))
    {
        return 0;
    }

    char sClass[64];
    GetEntityClassname(weapon, sClass, sizeof(sClass));

    for (int i = 1; i < ITEMS_COUNT; i++)
    {
        if (StrEqual(sClass, g_Items[i]))
        {
            return i;
        }
    }

    return 0;
}

/**
 * @brief 处理录制模式的 OnPlayerRunCmd 回调。
 *
 * 直接采集 OnPlayerRunCmd 传入的 wishangles[0..1]（即引擎当帧 ucmd->viewangles，消除
 * GetClientEyeAngles 滞后 1 tick 的缺陷），并同步采集绝对速度、wishvel、impulse、seed、
 * L4D2 蹲伏状态机（m_bDucked / m_bDucking / m_duckUntilOnGround / m_nDuckTimeMsecs）与武器信息。
 *
 * @param[in] client         客户端索引。
 * @param[in] buttons        当帧原始按键掩码。
 * @param[in] impulse        当帧脉冲指令值。
 * @param[in] wishvel        当帧期望移动速度向量（forward/side/up）。
 * @param[in] wishangles     当帧期望视角（ucmd->viewangles）。
 * @param[in] weapon         当帧请求切换的武器实体索引（ucmd->weaponselect）。
 * @param[in] seed           当帧随机种子（ucmd->random_seed，影响弹道散布）。
 * @param[in] hOnRecordTick  OnRecordTick 全局转发句柄。
 * @return                   始终返回 Plugin_Continue，不篡改录制中的玩家输入。
 */
public Action HandleReplayRecording(int client, int buttons, int impulse, const float wishvel[3],
    const float wishangles[3], int weapon, int seed, Handle hOnRecordTick)
{
    float pos[3];
    GetClientAbsOrigin(client, pos);

    float frameangles[2];
    int idleFlags = Player_GetIdleFlags(client);
    if ((idleFlags & STR_BTN_TAKEOVER) != 0)
    {
        float eyeAngles[3];
        GetClientEyeAngles(client, eyeAngles);
        CopyVector3ToVector2(eyeAngles, frameangles);
    }
    else
    {
        CopyVector3ToVector2(wishangles, frameangles);
    }

    float velocity[3];
    GetEntPropVector(client, Prop_Data, "m_vecAbsVelocity", velocity);

    int duckState = 0;
    if (GetEntProp(client, Prop_Send, "m_bDucked") != 0)
    {
        duckState |= STR_DUCK_DUCKED;
    }
    if (GetEntProp(client, Prop_Send, "m_bDucking") != 0)
    {
        duckState |= STR_DUCK_DUCKING;
    }
    if (GetEntProp(client, Prop_Send, "m_duckUntilOnGround") != 0)
    {
        duckState |= STR_DUCK_UNTIL_ONGROUND;
    }

    int duckTimeMsecs = GetEntProp(client, Prop_Send, "m_nDuckTimeMsecs");

    any frameinfo[FRAME_Length];
    frameinfo[FRAME_Buttons] = (buttons & ~STR_BTN_CUSTOM_MASK) | idleFlags;
    frameinfo[FRAME_Impulse] = impulse;
    CopyVector3ToArray(pos, frameinfo, FRAME_PosX);
    CopyVector2ToArray(frameangles, frameinfo, FRAME_AngX);
    CopyVector3ToArray(velocity, frameinfo, FRAME_VelX);
    CopyVector3ToArray(wishvel, frameinfo, FRAME_WishVelX);
    frameinfo[FRAME_Seed] = seed;
    frameinfo[FRAME_Flags] = GetEntityFlags(client);
    frameinfo[FRAME_DuckState] = duckState;
    frameinfo[FRAME_DuckTimeMsecs] = duckTimeMsecs;
    frameinfo[FRAME_MoveType] = view_as<int>(GetEntityMoveType(client));
    frameinfo[FRAME_ActiveSlot] = GetActiveSlot(client);
    frameinfo[FRAME_Weapon] = WeaponToItemIndex(weapon);

    if (idleFlags != 0)
    {
        Player_ClearIdleFlags(client);
    }

    Player_PushFrame(client, frameinfo);

    int curframe = Player_GetRecordedFramesCount(client) - 1;
    Player_SetRewindFrame(client, curframe);

    // 触发 OnRecordTick 全局转发
    if (hOnRecordTick != null)
    {
        Call_StartForward(hOnRecordTick);
        Call_PushCell(client);
        Call_PushCell(curframe);
        Call_Finish();
    }

    // 触发 VScript 回调
    char sKeyValue[128];
    FormatEx(sKeyValue, sizeof(sKeyValue), "if (\"OnRecordTick\" in getroottable()) OnRecordTick(self, %d)", curframe);
    SetVariantString(sKeyValue);
    AcceptEntityInput(client, "RunScriptCode");

    return Plugin_Continue;
}

/**
 * @brief 处理录制模式的 OnPlayerRunCmdPost 后置补正。
 *
 * 若本 tick 引擎处理期间触发了 player_bot_replace（IDLE）或 bot_player_replace（TAKEOVER），
 * 将标志合并写回最后一帧；若包含 STR_BTN_TAKEOVER，同步以 GetClientEyeAngles 修正该帧视角
 * （接管瞬间引擎会将玩家视角对齐至原 Bot 视角，与 MR 1.4.14 行为一致）。
 *
 * @param[in] client  客户端索引。
 */
public void HandleReplayRecordingPost(int client)
{
    if (!Player_GetIsSegmenting(client) || Player_GetIsRewinding(client))
    {
        return;
    }

    int idleFlags = Player_GetIdleFlags(client);
    if (idleFlags == 0)
    {
        return;
    }

    int count = Player_GetRecordedFramesCount(client);
    if (count <= 0)
    {
        return;
    }

    int lastIdx = count - 1;
    any frameinfo[FRAME_Length];
    Player_GetFrame(client, lastIdx, frameinfo);

    frameinfo[FRAME_Buttons] = view_as<int>(frameinfo[FRAME_Buttons]) | idleFlags;
    if ((idleFlags & STR_BTN_TAKEOVER) != 0)
    {
        float eyeAngles[3];
        GetClientEyeAngles(client, eyeAngles);
        frameinfo[FRAME_AngX] = eyeAngles[0];
        frameinfo[FRAME_AngY] = eyeAngles[1];
    }

    Player_SetFrame(client, lastIdx, frameinfo);
    Player_ClearIdleFlags(client);
}

/**
 * @brief 处理录制暂停/倒带模式的 OnPlayerRunCmd 回调。
 *
 * 允许玩家在暂停录制期间前后步进预览已录制的帧并定位于目标帧。
 *
 * @param[in] client  客户端索引。
 * @return            返回 Plugin_Handled 阻止引擎推进玩家物理移动。
 */
public Action HandleReplayRecordingRewind(int client)
{
    HandleReplayRewind(client);
    SetPlayerReplayFrame(client, client, Player_GetRewindFrame(client));
    return Plugin_Handled;
}

/**
 * @brief 获取玩家当前激活的武器槽位编号（1~5）。
 *
 * @param[in] client  客户端索引。
 * @return            槽位编号：1~5 对应引擎 slot 0~4，-1 表示当前无激活武器或不在标准槽位中。
 */
public int GetActiveSlot(int client)
{
    int aWeapon = GetEntPropEnt(client, Prop_Send, "m_hActiveWeapon");
    if (aWeapon == -1)
    {
        return -1;
    }

    for (int slot = 0; slot < 5; slot++)
    {
        if (GetPlayerWeaponSlot(client, slot) == aWeapon)
        {
            return slot + 1;
        }
    }

    return -1;
}
