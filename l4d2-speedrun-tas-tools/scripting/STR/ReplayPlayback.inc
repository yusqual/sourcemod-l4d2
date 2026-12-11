#if defined REPLAYPLAYBACK_INCLUDED
    #endinput
#endif
#define REPLAYPLAYBACK_INCLUDED

#include "STAPlayer.inc"
#include "ReplayFrame.inc"
#include "ItemList.inc"

/**
 * @file STR/ReplayPlayback.inc
 * @brief 高精度逐帧回放注入管线、旋转门兜底扫描、开火枪声补偿与 Debug HUD。
 */

/**
 * @brief 自由视角松开后平滑回到录制视角的过渡 tick 数。
 */
static const int g_iAngleSmoothTickCount = 10;

/**
 * @brief 零速度静态常量（替代旧语法 Float:{0.0, 0.0, 0.0}）。
 */
static const float g_fZeroVec[3] = { 0.0, 0.0, 0.0 };

//=============================================================================
// 开火声音补偿（同 MR 1.3.12 方案）
//=============================================================================

static bool g_bReplayOwnFireInput[MAXPLAYERS + 1];
static int g_iReplayEndFireTick[MAXPLAYERS + 1];

/**
 * @brief 根据 weapon_fire 事件的武器名获取需要补播的开火音效脚本名。
 *
 * 霰弹枪的服务端枪声本身可达本人客户端，补播会产生双声，故跳过（同 MR 1.3.13）；
 * CSS 系列武器（MP5/SG552/AWP/Scout）音效取自各武器脚本 SoundData 的 single_shot 字段。
 *
 * @param[in]  sWeapon  weapon_fire 事件的 weapon 字段（不含 weapon_ 前缀）。
 * @param[in]  client   开火客户端索引（用于双持手枪的弹匣奇偶判定）。
 * @param[out] sSound   输出音效脚本名缓冲区。
 * @param[in]  maxlen   输出缓冲区大小。
 * @return              true 表示需要补播且 sSound 有效，false 表示跳过。
 */
static bool Replay_GetFireSoundName(const char[] sWeapon, int client, char[] sSound, int maxlen)
{
    sSound[0] = '\0';

    if (StrEqual(sWeapon, "pumpshotgun") || StrEqual(sWeapon, "shotgun_chrome")
        || StrEqual(sWeapon, "shotgun_spas") || StrEqual(sWeapon, "autoshotgun"))
    {
        return false;
    }

    if (StrEqual(sWeapon, "pistol"))
    {
        int activeWeapon = GetEntPropEnt(client, Prop_Send, "m_hActiveWeapon");
        if (activeWeapon != -1 && GetEntProp(activeWeapon, Prop_Send, "m_hasDualWeapons") != 0)
        {
            strcopy(sSound, maxlen, (GetEntProp(activeWeapon, Prop_Send, "m_iClip1") % 2 != 0)
                ? "Pistol_Silver.Fire" : "Pistol.DualFire");
        }
        else
        {
            strcopy(sSound, maxlen, "Pistol.Fire");
        }
    }
    else if (StrEqual(sWeapon, "pistol_magnum")) strcopy(sSound, maxlen, "Magnum.Fire");
    else if (StrEqual(sWeapon, "grenade_launcher")) strcopy(sSound, maxlen, "GrenadeLauncher.Fire");
    else if (StrEqual(sWeapon, "smg")) strcopy(sSound, maxlen, "SMG.Fire");
    else if (StrEqual(sWeapon, "smg_silenced")) strcopy(sSound, maxlen, "SMG_Silenced.Fire");
    else if (StrEqual(sWeapon, "rifle")) strcopy(sSound, maxlen, "Rifle.Fire");
    else if (StrEqual(sWeapon, "rifle_ak47")) strcopy(sSound, maxlen, "AK47.Fire");
    else if (StrEqual(sWeapon, "rifle_desert")) strcopy(sSound, maxlen, "Rifle_Desert.Fire");
    else if (StrEqual(sWeapon, "rifle_m60")) strcopy(sSound, maxlen, "M60.Fire");
    else if (StrEqual(sWeapon, "hunting_rifle")) strcopy(sSound, maxlen, "HuntingRifle.Fire");
    else if (StrEqual(sWeapon, "sniper_military")) strcopy(sSound, maxlen, "Sniper_Military.Fire");
    else if (StrEqual(sWeapon, "smg_mp5")) strcopy(sSound, maxlen, "Weapon_MP5Navy.Single");
    else if (StrEqual(sWeapon, "rifle_sg552")) strcopy(sSound, maxlen, "Weapon_SG552.Single");
    else if (StrEqual(sWeapon, "sniper_awp")) strcopy(sSound, maxlen, "Weapon_AWP.Single");
    else if (StrEqual(sWeapon, "sniper_scout")) strcopy(sSound, maxlen, "Weapon_Scout.Single");
    else if (StrEqual(sWeapon, "melee")) strcopy(sSound, maxlen, "Melee.Miss");
    else return false;

    return true;
}

/**
 * @brief weapon_fire 事件回调：为回放期服务端掩码注入的开火在本人客户端补播枪声。
 *
 * @param[in] event          事件句柄。
 * @param[in] name           事件名称。
 * @param[in] dontBroadcast  是否禁止广播。
 */
public void Event_STR_WeaponFire(Event event, const char[] name, bool dontBroadcast)
{
    int client = GetClientOfUserId(event.GetInt("userid"));
    if (client < 1 || client > MaxClients || !IsClientInGame(client) || IsFakeClient(client))
    {
        return;
    }

    bool bInPlayback = Player_GetIsPlayingReplay(client) || (g_iReplayEndFireTick[client] == GetGameTickCount());
    if (!bInPlayback)
    {
        return;
    }

    if (g_bReplayOwnFireInput[client])
    {
        return;
    }

    char sWeapon[32];
    event.GetString("weapon", sWeapon, sizeof(sWeapon));

    char sSound[64];
    if (!Replay_GetFireSoundName(sWeapon, client, sSound, sizeof(sSound)))
    {
        return;
    }

    ClientCommand(client, "playgamesound %s", sSound);
}

//=============================================================================
// 旋转门定点裁剪兜底扫描
//=============================================================================

#define STR_USE_DOOR_RANGE 200.0

bool g_bUseFallbackPending[MAXPLAYERS + 1];
bool g_bUseFallbackHandled[MAXPLAYERS + 1];
int g_iUseFallbackTick[MAXPLAYERS + 1];
float g_fUseFallbackEye[MAXPLAYERS + 1][3];
float g_fUseFallbackAngles[MAXPLAYERS + 1][3];

/**
 * @brief 重置回放模块的逐客户端辅助缓存（枪声标记与旋转门兜底状态）。
 *
 * @param[in] client  客户端索引（1 到 MAXPLAYERS）。
 */
public void ReplayPlayback_ResetClientState(int client)
{
    if (client < 1 || client > MAXPLAYERS)
    {
        return;
    }

    g_bReplayOwnFireInput[client] = false;
    g_iReplayEndFireTick[client] = -1;
    g_bUseFallbackPending[client] = false;
    g_bUseFallbackHandled[client] = false;
}

/**
 * @brief 开/关旋转门：仅在门处于静止关闭（0）或静止开启（2）状态时取反，防止二次触发。
 *
 * @param[in] entity     prop_door_rotating 实体索引。
 * @param[in] activator  触发者客户端索引。
 */
stock void STR_ToggleRotatingDoor(int entity, int activator)
{
    if (!IsValidEntity(entity))
    {
        return;
    }

    int doorState = GetEntProp(entity, Prop_Send, "m_eDoorState");
    if (doorState == 0)
    {
        AcceptEntityInput(entity, "PlayerOpen", activator);
    }
    else if (doorState == 2)
    {
        AcceptEntityInput(entity, "PlayerClose", activator);
    }
}

/**
 * @brief 兜底门扫描的射线过滤器：跳过触发 use 的玩家本人。
 *
 * @param[in] entity        被检测实体索引。
 * @param[in] contentsMask  内容掩码。
 * @param[in] data          触发 use 的客户端索引。
 * @return                  true 表示参与碰撞检测，false 表示跳过。
 */
public bool STR_TraceFilterSkipClient(int entity, int contentsMask, any data)
{
    return entity != data;
}

/**
 * @brief use 兜底门扫描：对附近旋转门逐个定点裁剪射线，开/关未被遮挡的最近门。
 *
 * 应对引擎中已转动过的 prop_door_rotating 对通用射线（含 FindUseEntity）隐身的特性。
 *
 * @param[in] client  客户端索引。
 */
static void STR_PerformFallbackDoorScan(int client)
{
    float worldDist = 999999.0;
    Handle world = TR_TraceRayFilterEx(g_fUseFallbackEye[client], g_fUseFallbackAngles[client],
        MASK_SHOT, RayType_Infinite, STR_TraceFilterSkipClient, client);
    if (world != null)
    {
        if (TR_DidHit(world))
        {
            float vecEnd[3];
            TR_GetEndPosition(vecEnd, world);
            worldDist = GetVectorDistance(g_fUseFallbackEye[client], vecEnd);
        }
        delete world;
    }

    int bestDoor = -1;
    float bestDist = 0.0;
    static const char sDoorTypes[][] = { "prop_door_rotating", "prop_door_rotating_checkpoint" };

    for (int t = 0; t < 2; t++)
    {
        int ent = -1;
        while ((ent = FindEntityByClassname(ent, sDoorTypes[t])) != -1)
        {
            float doorPos[3];
            GetEntPropVector(ent, Prop_Send, "m_vecOrigin", doorPos);
            if (GetVectorDistance(g_fUseFallbackEye[client], doorPos) > STR_USE_DOOR_RANGE + 150.0)
            {
                continue;
            }

            float dist = 0.0;
            Handle clip = TR_ClipRayToEntityEx(g_fUseFallbackEye[client], g_fUseFallbackAngles[client],
                MASK_SHOT, RayType_Infinite, ent);
            if (clip != null)
            {
                if (TR_DidHit(clip))
                {
                    float vecEnd[3];
                    TR_GetEndPosition(vecEnd, clip);
                    dist = GetVectorDistance(g_fUseFallbackEye[client], vecEnd);
                }
                delete clip;
            }

            if (dist > 0.0 && dist <= STR_USE_DOOR_RANGE && dist <= worldDist + 1.0
                && (bestDoor == -1 || dist < bestDist))
            {
                bestDoor = ent;
                bestDist = dist;
            }
        }
    }

    if (bestDoor != -1)
    {
        STR_ToggleRotatingDoor(bestDoor, client);
    }
}

//=============================================================================
// 帧定位、倒带预览与状态机同步子函数
//=============================================================================

/**
 * @brief 将目标玩家定位到源玩家指定帧的坐标、视角与速度（先 origin 后 TeleportEntity）。
 *
 * @param[in] source  帧数据来源客户端索引。
 * @param[in] target  要应用变换的目标客户端索引。
 * @param[in] frame   帧索引（自动钳制至合法区间）。
 */
public void SetPlayerReplayFrame(int source, int target, int frame)
{
    int count = Player_GetRecordedFramesCount(source);
    if (count <= 0)
    {
        return;
    }

    int clamped = Player_ClampRecordFrame(source, frame);
    any frameinfo[FRAME_Length];
    Player_GetFrame(source, clamped, frameinfo);

    float pos[3];
    float frameangles[2];
    float velocity[3];
    GetArrayVector3(frameinfo, FRAME_PosX, pos);
    GetArrayVector2(frameinfo, FRAME_AngX, frameangles);
    GetArrayVector3(frameinfo, FRAME_VelX, velocity);

    float viewangles[3];
    CopyVector2ToVector3(frameangles, viewangles);

    DispatchKeyValueVector(target, "origin", pos);
    TeleportEntity(target, NULL_VECTOR, viewangles, velocity);
}

/**
 * @brief 处理暂停/倒带期间的帧步进与中心计时 HUD 显示。
 *
 * @param[in] client  客户端索引。
 */
public void HandleReplayRewind(int client)
{
    int count = Player_GetRecordedFramesCount(client);
    if (count <= 0)
    {
        return;
    }

    int lastindex = count - 1;
    int factor = Player_GetRewindSpeed(client);
    int curframe = Player_GetRewindFrame(client);

    if (Player_GetHasRewindKeyDown(client))
    {
        Player_SetRewindFrame(client, curframe - factor);
    }

    if (Player_GetHasFastForwardKeyDown(client))
    {
        Player_SetRewindFrame(client, curframe + factor);
    }

    curframe = Player_ClampRecordFrame(client, Player_GetRewindFrame(client));
    Player_SetRewindFrame(client, curframe);

    if (lastindex > 0)
    {
        float tickinterval = GetTickInterval();
        int timeframe = curframe - Player_GetStartTimeReplayTick(client);
        if (timeframe < 0)
        {
            timeframe = 0;
        }

        float curtime = timeframe * tickinterval;
        char curtimebuf[64];
        FormatTimeSpan(curtimebuf, sizeof(curtimebuf), curtime);

        PrintCenterText(client, "%d / %d\nTime: %s", curframe, lastindex, curtimebuf);
    }
}

/**
 * @brief 在首帧、寻帧、暂停恢复或多人同步解武装首帧时，精准同步引擎边沿按钮与 L4D2 蹲伏状态机。
 *
 * 同步项：m_nOldButtons、m_afButtonLast、FL_DUCKING、m_bDucked、m_bDucking、
 * m_duckUntilOnGround、m_nDuckTimeMsecs、m_vecViewOffset（生还者存活未倒地时）与合法 MoveType。
 *
 * @param[in] client     客户端索引。
 * @param[in] curframe   当前即将回放的帧索引。
 * @param[in] frameinfo  当前帧数据数组。
 */
static void SyncPlaybackPhysicsState(int client, int curframe, const any frameinfo[FRAME_Length])
{
    // 1) 同步上一帧按键历史边沿，防止首帧/恢复帧吞跳或吞按 E
    int prevButtons = 0;
    if (curframe > 0)
    {
        any prevFrame[FRAME_Length];
        Player_GetFrame(client, curframe - 1, prevFrame);
        prevButtons = view_as<int>(prevFrame[FRAME_Buttons]) & ~STR_BTN_CUSTOM_MASK;
    }
    SetEntProp(client, Prop_Data, "m_nOldButtons", prevButtons);
    SetEntProp(client, Prop_Data, "m_afButtonLast", prevButtons);

    // 2) 同步 L4D2 蹲伏状态机与碰撞盒标志
    int recFlags = view_as<int>(frameinfo[FRAME_Flags]);
    int curFlags = GetEntityFlags(client);
    if ((recFlags & FL_DUCKING) != 0)
    {
        curFlags |= FL_DUCKING;
    }
    else
    {
        curFlags &= ~FL_DUCKING;
    }
    SetEntityFlags(client, curFlags);

    int duckState = view_as<int>(frameinfo[FRAME_DuckState]);
    bool bDucked = ((duckState & STR_DUCK_DUCKED) != 0);
    bool bDucking = ((duckState & STR_DUCK_DUCKING) != 0);
    bool bDuckUntilOnGround = ((duckState & STR_DUCK_UNTIL_ONGROUND) != 0);

    SetEntProp(client, Prop_Send, "m_bDucked", bDucked ? 1 : 0);
    SetEntProp(client, Prop_Send, "m_bDucking", bDucking ? 1 : 0);
    SetEntProp(client, Prop_Send, "m_duckUntilOnGround", bDuckUntilOnGround ? 1 : 0);
    SetEntProp(client, Prop_Send, "m_nDuckTimeMsecs", view_as<int>(frameinfo[FRAME_DuckTimeMsecs]));

    // 3) 同步站立/蹲伏眼睛高度偏移（仅对存活未倒地生还者生效，遵循 g_TerrorViewVectors: 62 / 44）
    if (GetClientTeam(client) == L4D2_TEAM_SURVIVOR && IsPlayerAlive(client)
        && GetEntProp(client, Prop_Send, "m_isIncapacitated") == 0)
    {
        float viewOfs[3];
        GetEntPropVector(client, Prop_Data, "m_vecViewOffset", viewOfs);
        if (bDucked || ((recFlags & FL_DUCKING) != 0 && !bDucking))
        {
            viewOfs[2] = 44.0;
        }
        else if (!bDucking)
        {
            viewOfs[2] = 62.0;
        }
        SetEntPropVector(client, Prop_Data, "m_vecViewOffset", viewOfs);
        if (HasEntProp(client, Prop_Send, "m_vecViewOffset[2]"))
        {
            SetEntPropFloat(client, Prop_Send, "m_vecViewOffset[2]", viewOfs[2]);
        }
    }

    // 4) 恢复合法 MoveType（旁观者状态跳过）
    if (GetClientTeam(client) != L4D2_TEAM_SPECTATOR && IsPlayerAlive(client))
    {
        MoveType recMoveType = view_as<MoveType>(frameinfo[FRAME_MoveType]);
        MoveType curMoveType = GetEntityMoveType(client);
        if (curMoveType == MOVETYPE_NONE)
        {
            SetEntityMoveType(client, (recMoveType == MOVETYPE_LADDER) ? MOVETYPE_LADDER : MOVETYPE_WALK);
        }
        else if (recMoveType == MOVETYPE_WALK && curMoveType != MOVETYPE_WALK)
        {
            SetEntityMoveType(client, MOVETYPE_WALK);
        }
    }
}

/**
 * @brief 计算线性位置/视角平滑过渡的目标坐标与视角（sm_smoothreplay）。
 *
 * @param[in]  client     客户端索引。
 * @param[out] outPos     输出插值坐标。
 * @param[out] outAngles  输出插值视角。
 * @return                true 表示仍在过渡期内（已写入输出），false 表示过渡已结束。
 */
static bool ComputeLinearSmoothTransform(int client, float outPos[3], float outAngles[3])
{
    int linetick = Player_GetSmoothLineTickCount(client);
    int iLineSmooth = Player_GetSmoothLineDecrement(client);

    if (linetick <= 0)
    {
        linetick = iLineSmooth;
        Player_SetSmoothLineTickCount(client, linetick);
    }

    if (linetick <= 0 || iLineSmooth <= 0)
    {
        Player_SetIsLinearTransition(client, false);
        return false;
    }

    if (iLineSmooth == linetick)
    {
        float posStart[3];
        float angStart[3];
        GetClientAbsOrigin(client, posStart);
        GetClientEyeAngles(client, angStart);

        Player_SetSmoothStartPos(client, posStart);
        Player_SetSmoothStartAngles(client, angStart);

        int endIdx = Player_ClampRecordFrame(client, Player_GetEndFrame(client));
        any endFrameInfo[FRAME_Length];
        Player_GetFrame(client, endIdx, endFrameInfo);

        float posEnd[3];
        float angEnd2[2];
        GetArrayVector3(endFrameInfo, FRAME_PosX, posEnd);
        GetArrayVector2(endFrameInfo, FRAME_AngX, angEnd2);

        Player_SetSmoothEndPos(client, posEnd);
        Player_SetSmoothEndFrameAngles(client, angEnd2);
    }

    float startPos[3], endPos[3], startAng[3], endFrameAng[2];
    Player_GetSmoothStartPos(client, startPos);
    Player_GetSmoothEndPos(client, endPos);
    Player_GetSmoothStartAngles(client, startAng);
    Player_GetSmoothEndFrameAngles(client, endFrameAng);

    int step = linetick - iLineSmooth;
    outPos[0] = LinearInterPolation_Pos(startPos[0], endPos[0], step, linetick);
    outPos[1] = LinearInterPolation_Pos(startPos[1], endPos[1], step, linetick);
    outPos[2] = LinearInterPolation_Pos(startPos[2], endPos[2], step, linetick);

    float outAng2[2];
    outAng2[0] = LinearInterPolation(startAng[0], endFrameAng[0], step, linetick);
    outAng2[1] = LinearInterPolation(startAng[1], endFrameAng[1], step, linetick);
    CopyVector2ToVector3(outAng2, outAngles);

    Player_SetSmoothLineDecrement(client, iLineSmooth - 1);
    return true;
}

/**
 * @brief 计算真人按住/松开 IN_ZOOM 时的自由视角平滑过渡视角（每客户端独立缓冲）。
 *
 * @param[in]  client            客户端索引。
 * @param[in]  bZoomHeld         本 tick 原始输入是否按住 IN_ZOOM。
 * @param[in]  curframe          当前回放帧索引。
 * @param[in]  frameCount        当前录像总帧数。
 * @param[out] outAngles         处于平滑回正期时输出插值视角。
 * @param[out] bFreeAngleActive  true 表示正在按住自由视角（不锁定 pl.v_angle 与 wishangles）。
 * @return                       true 表示 outAngles 已由平滑插值接管，false 表示使用原始录像视角。
 */
static bool ComputeZoomAngleTransition(int client, bool bZoomHeld, int curframe, int frameCount,
    float outAngles[3], bool &bFreeAngleActive)
{
    bFreeAngleActive = false;

    if (bZoomHeld)
    {
        bFreeAngleActive = true;
        Player_SetAngleSmooth(client, g_iAngleSmoothTickCount);
        if (!Player_GetZoomSlowdownActive(client))
        {
            Player_SetZoomSlowdownActive(client, true);
            if (g_ConVar_HostTimescale != null)
            {
                g_ConVar_HostTimescale.SetFloat(0.08, true, true);
            }
        }
        return false;
    }

    int iSmooth = Player_GetAngleSmooth(client);
    if (iSmooth <= 0)
    {
        return false;
    }

    int preframeang = curframe + g_iAngleSmoothTickCount;
    if (preframeang >= frameCount)
    {
        preframeang = frameCount - 1;
    }

    any preframeinfo[FRAME_Length];
    Player_GetFrame(client, preframeang, preframeinfo);
    GetArrayVector2(preframeinfo, FRAME_AngX, g_fSmoothPrevFrameAngles[client]);

    if (iSmooth == g_iAngleSmoothTickCount)
    {
        g_fSmoothRefFrameAngles[client][0] = g_fSmoothPrevFrameAngles[client][0];
        g_fSmoothRefFrameAngles[client][1] = g_fSmoothPrevFrameAngles[client][1];
        GetClientEyeAngles(client, g_fSmoothCurrentAngles[client]);

        if (Player_GetZoomSlowdownActive(client))
        {
            Player_SetZoomSlowdownActive(client, false);
            if (g_ConVar_HostTimescale != null)
            {
                g_ConVar_HostTimescale.SetFloat(Player_GetPlaybackTimeScale(client), true, true);
            }
        }
    }

    float interpAng[2];
    int step = g_iAngleSmoothTickCount - iSmooth;
    interpAng[0] = LinearInterPolation(g_fSmoothCurrentAngles[client][0],
        g_fSmoothRefFrameAngles[client][0], step, g_iAngleSmoothTickCount);
    interpAng[1] = LinearInterPolation(g_fSmoothCurrentAngles[client][1],
        g_fSmoothRefFrameAngles[client][1], step, g_iAngleSmoothTickCount);

    CopyVector2ToVector3(interpAng, outAngles);
    Player_SetAngleSmooth(client, iSmooth - 1);
    return true;
}

/**
 * @brief 按 L4D2 引擎严格顺序注入坐标、视角与速度：先 DispatchKeyValueVector("origin")，再 TeleportEntity。
 *
 * 先写 origin 调用 SetAbsOrigin（不打 EF_NOINTERP 保留客户端插值），随后调用 TeleportEntity(NULL, ...)
 * 将 VPhysics 阴影 pPhys->SetPosition() 同步到新坐标并更新速度与视角。
 *
 * @param[in] client        客户端索引。
 * @param[in] pos           目标世界坐标。
 * @param[in] targetAngles  目标视角（pitch/yaw/0）。
 * @param[in] velocity      目标速度向量。
 * @param[in] bApplyOrigin  是否覆写坐标。
 * @param[in] bApplyAngles  是否覆写视角（pl.v_angle + fixangle）。
 * @param[in] bApplyVel     是否覆写速度。
 */
static void ApplyPlaybackTransform(int client, const float pos[3], const float targetAngles[3],
    const float velocity[3], bool bApplyOrigin, bool bApplyAngles, bool bApplyVel)
{
    if (bApplyOrigin)
    {
        DispatchKeyValueVector(client, "origin", pos);
    }

    if (bApplyOrigin || bApplyAngles || bApplyVel)
    {
        TeleportEntity(client, NULL_VECTOR,
            bApplyAngles ? targetAngles : NULL_VECTOR,
            bApplyVel ? velocity : NULL_VECTOR);
    }
}

/**
 * @brief 在玩家持有的所有武器中查找指定类名的实体索引（优先槽位 0..4，再遍历 m_hMyWeapons）。
 *
 * @param[in] client       客户端索引。
 * @param[in] targetClass  目标武器类名（如 "weapon_smg_mp5"）。
 * @return                 匹配到的武器实体索引，未持有则返回 -1。
 */
static int FindClientWeaponByClassname(int client, const char[] targetClass)
{
    char sClass[64];

    for (int slot = 0; slot < 5; slot++)
    {
        int ent = GetPlayerWeaponSlot(client, slot);
        if (ent != -1 && IsValidEntity(ent))
        {
            GetEntityClassname(ent, sClass, sizeof(sClass));
            if (StrEqual(sClass, targetClass))
            {
                return ent;
            }
        }
    }

    if (HasEntProp(client, Prop_Send, "m_hMyWeapons"))
    {
        int arrSize = GetEntPropArraySize(client, Prop_Send, "m_hMyWeapons");
        for (int i = 0; i < arrSize; i++)
        {
            int ent = GetEntPropEnt(client, Prop_Send, "m_hMyWeapons", i);
            if (ent != -1 && IsValidEntity(ent))
            {
                GetEntityClassname(ent, sClass, sizeof(sClass));
                if (StrEqual(sClass, targetClass))
                {
                    return ent;
                }
            }
        }
    }

    return -1;
}

/**
 * @brief 注入武器切换意图（优先走原生 ucmd->weaponselect，并阻止 Bot AI 中途抢枪）。
 *
 * @param[in]     client           客户端索引。
 * @param[in,out] weapon           OnPlayerRunCmd 的 weapon 参数引用（ucmd->weaponselect）。
 * @param[in]     frameWeapon      帧中录制的 g_Items 索引（0 表示本帧无切枪请求）。
 * @param[in]     frameActiveSlot  帧中录制的激活槽位编号（1~5，-1 表示未知）。
 * @param[in]     frameMoveType    帧中录制的移动类型。
 */
static void InjectPlaybackWeapon(int client, int &weapon, int frameWeapon, int frameActiveSlot, MoveType frameMoveType)
{
    if (frameMoveType == MOVETYPE_LADDER)
    {
        if (IsFakeClient(client))
        {
            weapon = 0;
        }
        return;
    }

    if (frameWeapon > 0 && frameWeapon < ITEMS_COUNT)
    {
        int matchedEnt = FindClientWeaponByClassname(client, g_Items[frameWeapon]);
        if (matchedEnt != -1)
        {
            weapon = matchedEnt;
        }
        else
        {
            FakeClientCommand(client, "use %s", g_Items[frameWeapon]);
        }
    }
    else if (IsFakeClient(client))
    {
        // 清除 Bot AI 本 tick 自发产生的切枪意图，并校验激活槽位一致
        weapon = 0;
        if (frameActiveSlot >= 1 && frameActiveSlot <= 5)
        {
            int curSlot = GetActiveSlot(client);
            if (curSlot != frameActiveSlot)
            {
                int slotEnt = GetPlayerWeaponSlot(client, frameActiveSlot - 1);
                if (slotEnt != -1 && IsValidEntity(slotEnt))
                {
                    weapon = slotEnt;
                }
            }
        }
    }
}

/**
 * @brief 精确注入当帧 CUserCmd（buttons / wishangles / wishvel / impulse / seed / weapon）。
 *
 * 彻底移除异步 ClientCommand 按键下发：真人客户端采用 buttons |= cleanButtons 叠加模式
 * （允许手推/手射小丧尸并兼容 m_afButtonForced），Bot 采用 buttons = cleanButtons 严格覆写。
 *
 * @param[in]     client            客户端索引。
 * @param[in,out] buttons           OnPlayerRunCmd 按键掩码引用。
 * @param[in,out] impulse           OnPlayerRunCmd 脉冲值引用。
 * @param[in,out] wishvel           OnPlayerRunCmd 期望移动速度向量。
 * @param[in,out] wishangles        OnPlayerRunCmd 期望视角（决定 SetupMove 的移动方向）。
 * @param[in,out] weapon            OnPlayerRunCmd 切枪实体索引引用。
 * @param[in,out] seed              OnPlayerRunCmd 随机种子引用。
 * @param[in]     frameinfo         当前回放帧数据。
 * @param[in]     targetAngles      本帧目标视角（用于同步覆写 wishangles）。
 * @param[in]     bOnlySetVel       是否处于仅速度模式。
 * @param[in]     bFreeAngleActive  真人是否正按住 IN_ZOOM 自由视角。
 */
static void InjectPlaybackUserCmd(int client, int &buttons, int &impulse, float wishvel[3],
    float wishangles[3], int &weapon, int &seed, const any frameinfo[FRAME_Length],
    const float targetAngles[3], bool bOnlySetVel, bool bFreeAngleActive)
{
    int frameButtons = view_as<int>(frameinfo[FRAME_Buttons]);
    int cleanButtons = frameButtons & ~STR_BTN_CUSTOM_MASK;

    if (!IsFakeClient(client))
    {
        buttons |= cleanButtons;
    }
    else
    {
        buttons = cleanButtons;
    }

    if (!bOnlySetVel && !bFreeAngleActive)
    {
        wishangles[0] = targetAngles[0];
        wishangles[1] = targetAngles[1];
        wishangles[2] = 0.0;
    }

    if (!bOnlySetVel)
    {
        float frameWishVel[3];
        GetArrayVector3(frameinfo, FRAME_WishVelX, frameWishVel);
        CopyVector3ToVector3(frameWishVel, wishvel);
    }

    int frameImpulse = view_as<int>(frameinfo[FRAME_Impulse]);
    if (frameImpulse != 0)
    {
        impulse = frameImpulse;
    }

    seed = view_as<int>(frameinfo[FRAME_Seed]);

    InjectPlaybackWeapon(client, weapon,
        view_as<int>(frameinfo[FRAME_Weapon]),
        view_as<int>(frameinfo[FRAME_ActiveSlot]),
        view_as<MoveType>(frameinfo[FRAME_MoveType]));
}

/**
 * @brief 触发 OnPlayTick（SourceMod 全局 Forward 与实体 VScript 回调）。
 *
 * @param[in] client       客户端索引。
 * @param[in] hOnPlayTick  OnPlayTick 全局转发句柄。
 * @param[in] frameNumber  回放帧编号（1 .. length）。
 */
static void FireOnPlayTick(int client, Handle hOnPlayTick, int frameNumber)
{
    char sFileName[PLATFORM_MAX_PATH];
    Player_GetLoadedFileName(client, sFileName, sizeof(sFileName));

    if (hOnPlayTick != null)
    {
        Call_StartForward(hOnPlayTick);
        Call_PushCell(client);
        Call_PushCell(frameNumber);
        Call_PushString(sFileName);
        Call_Finish();
    }

    char sSafeFileName[PLATFORM_MAX_PATH];
    strcopy(sSafeFileName, sizeof(sSafeFileName), sFileName);
    ReplaceString(sSafeFileName, sizeof(sSafeFileName), "\"", "'");

    char sKeyValue[512];
    FormatEx(sKeyValue, sizeof(sKeyValue),
        "if (\"OnPlayTick\" in getroottable()) OnPlayTick(self, %d, \"%s\")",
        frameNumber, sSafeFileName);
    SetVariantString(sKeyValue);
    AcceptEntityInput(client, "RunScriptCode");
}

/**
 * @brief 触发 OnPlayTickEnd（SourceMod 全局 Forward 与实体 VScript 回调）。
 *
 * @param[in] client     客户端索引。
 * @param[in] sFileName  刚结束回放的 .STR 文件名。
 */
public void STR_FireOnPlayTickEnd(int client, const char[] sFileName)
{
    if (g_hOnPlayTickEnd != null)
    {
        Call_StartForward(g_hOnPlayTickEnd);
        Call_PushCell(client);
        Call_PushString(sFileName);
        Call_Finish();
    }

    if (IsClientInGame(client))
    {
        char sSafeFileName[PLATFORM_MAX_PATH];
        strcopy(sSafeFileName, sizeof(sSafeFileName), sFileName);
        ReplaceString(sSafeFileName, sizeof(sSafeFileName), "\"", "'");

        char sEndKeyValue[512];
        FormatEx(sEndKeyValue, sizeof(sEndKeyValue),
            "if (\"OnPlayTickEnd\" in getroottable()) OnPlayTickEnd(self, \"%s\")",
            sSafeFileName);
        SetVariantString(sEndKeyValue);
        AcceptEntityInput(client, "RunScriptCode");
    }
}

/**
 * @brief 结束玩家回放：先复位状态与 MoveType，再触发 OnPlayTickEnd（支持在回调内链式起播下一段）。
 *
 * @param[in] client  客户端索引。
 */
static void FinishReplayPlayback(int client)
{
    char sEndFileName[PLATFORM_MAX_PATH];
    Player_GetLoadedFileName(client, sEndFileName, sizeof(sEndFileName));

    Player_ResetAllReplayState(client);
    ResetButton(client);

    if (IsClientInGame(client) && GetClientTeam(client) != L4D2_TEAM_SPECTATOR
        && GetEntityMoveType(client) == MOVETYPE_NONE)
    {
        SetEntityMoveType(client, MOVETYPE_WALK);
    }

    STR_FireOnPlayTickEnd(client, sEndFileName);
}

//=============================================================================
// 回放主入口
//=============================================================================

/**
 * @brief 处理播放模式的完整 11 参数 OnPlayerRunCmd 回调。
 *
 * 严格按引擎管线顺序执行：原始输入采样 → 兜底门扫描 → 倒地/暂停/多人同步检查 →
 * 物理状态机与边沿按钮同步 → 先 origin 后 TeleportEntity → 精确 CUserCmd 注入 →
 * 同帧开门/IDLE/TakeOver 交互 → 触发 OnPlayTick → 推进帧并检查结束。
 *
 * @param[in]     client                  客户端索引。
 * @param[in,out] buttons                 按键掩码引用。
 * @param[in,out] impulse                 脉冲值引用。
 * @param[in,out] wishvel                 期望移动速度向量。
 * @param[in,out] wishangles              期望视角向量。
 * @param[in,out] weapon                  切枪实体索引引用。
 * @param[in,out] seed                    随机种子引用。
 * @param[in]     hOnPlayTick             OnPlayTick 全局转发句柄。
 * @param[in]     bPlayWhenIncapacitated  倒地时是否继续回放。
 * @param[in]     bPlayingToRecord        到达 StopFrame 时是否自动转入录制。
 * @param[in]     bOnlySetVel             是否仅设置速度模式（str_onlysetvel）。
 * @param[in]     bExPlay                 是否逐帧同步坐标与速度纠偏（str_explay）。
 * @param[in]     fCurrentTimeScale       当前 host_timescale 值。
 * @return                                修改了 CUserCmd 时返回 Plugin_Changed，否则 Plugin_Continue。
 */
public Action HandleReplayPlayback(int client, int &buttons, int &impulse, float wishvel[3],
    float wishangles[3], int &weapon, int &seed, Handle hOnPlayTick, bool bPlayWhenIncapacitated,
    bool bPlayingToRecord, bool bOnlySetVel, bool bExPlay, float fCurrentTimeScale)
{
    // 1) 在任何提前 return 与修改 buttons 前采样原始输入
    g_bReplayOwnFireInput[client] = ((buttons & IN_ATTACK) != 0);
    bool bZoomHeld = (!IsFakeClient(client) && ((buttons & IN_ZOOM) != 0));

    // 处理上一 tick 遗留的旋转门定点裁剪兜底扫描
    if (g_bUseFallbackPending[client])
    {
        g_bUseFallbackPending[client] = false;
        if (!g_bUseFallbackHandled[client] && IsClientInGame(client)
            && Player_GetIsPlayingReplay(client)
            && GetGameTickCount() - g_iUseFallbackTick[client] <= 2)
        {
            STR_PerformFallbackDoorScan(client);
        }
    }

    // 2) 倒地与强制暂停检查
    if (!bPlayWhenIncapacitated && GetEntProp(client, Prop_Send, "m_isIncapacitated") != 0)
    {
        Player_SetPlaybackNeedsStateSync(client, true);
        return Plugin_Continue;
    }

    if (Player_GetIsPauseWhilePlaying(client))
    {
        Player_SetPlaybackNeedsStateSync(client, true);
        TeleportEntity(client, NULL_VECTOR, NULL_VECTOR, g_fZeroVec);
        return Plugin_Continue;
    }

    int length = Player_GetRecordedFramesCount(client);
    if (length <= 0)
    {
        FinishReplayPlayback(client);
        return Plugin_Continue;
    }

    // 3) 多人同步武装等待：等待统一同步 tick 到达
    if (g_iReplaySyncStartTick > 0 && g_bReplaySyncArmed[client])
    {
        if (GetGameTickCount() >= g_iReplaySyncStartTick)
        {
            g_bReplaySyncArmed[client] = false;
            Player_SetIsRewinding(client, false);
            Player_SetPlaybackNeedsStateSync(client, true);
            Player_TryResetGlobalSyncTick();
        }
        else
        {
            int syncFrame = Player_ClampRecordFrame(client, Player_GetStartFrame(client));
            any syncInfo[FRAME_Length];
            Player_GetFrame(client, syncFrame, syncInfo);

            float syncPos[3], syncAng2[2], syncAng[3];
            GetArrayVector3(syncInfo, FRAME_PosX, syncPos);
            GetArrayVector2(syncInfo, FRAME_AngX, syncAng2);
            CopyVector2ToVector3(syncAng2, syncAng);

            if (!bOnlySetVel)
            {
                DispatchKeyValueVector(client, "origin", syncPos);
                TeleportEntity(client, NULL_VECTOR, syncAng, g_fZeroVec);
            }
            else
            {
                TeleportEntity(client, NULL_VECTOR, NULL_VECTOR, g_fZeroVec);
            }

            ZeroVector3(wishvel);
            buttons = 0;
            return Plugin_Changed;
        }
    }

    // 4) 菜单倒带/暂停寻帧状态
    if (Player_GetIsRewinding(client))
    {
        HandleReplayRewind(client);
        int rewindFrame = Player_ClampRecordFrame(client, Player_GetRewindFrame(client));
        any rewindInfo[FRAME_Length];
        Player_GetFrame(client, rewindFrame, rewindInfo);

        float rewindPos[3], rewindAng2[2], rewindAng[3];
        GetArrayVector3(rewindInfo, FRAME_PosX, rewindPos);
        GetArrayVector2(rewindInfo, FRAME_AngX, rewindAng2);
        CopyVector2ToVector3(rewindAng2, rewindAng);

        DispatchKeyValueVector(client, "origin", rewindPos);
        TeleportEntity(client, NULL_VECTOR, rewindAng, g_fZeroVec);
        SyncPlaybackPhysicsState(client, rewindFrame, rewindInfo);
        Player_SetPlaybackNeedsStateSync(client, true);

        ZeroVector3(wishvel);
        if (IsFakeClient(client))
        {
            buttons = 0;
        }
        return Plugin_Changed;
    }

    // 5) 严格边界校验后读取当前帧（支持完整 0 .. length-1 全帧播放）
    int curframe = Player_GetRewindFrame(client);
    if (curframe < 0 || curframe >= length)
    {
        FinishReplayPlayback(client);
        return Plugin_Continue;
    }

    any frameinfo[FRAME_Length];
    Player_GetFrame(client, curframe, frameinfo);

    float pos[3], frameangles[2], viewangles[3], velocity[3];
    GetArrayVector3(frameinfo, FRAME_PosX, pos);
    GetArrayVector2(frameinfo, FRAME_AngX, frameangles);
    CopyVector2ToVector3(frameangles, viewangles);
    GetArrayVector3(frameinfo, FRAME_VelX, velocity);

    int frameButtons = view_as<int>(frameinfo[FRAME_Buttons]);
    MoveType frameMoveType = view_as<MoveType>(frameinfo[FRAME_MoveType]);

    // 6) StopFrame 处理：播放转录制或定点停止
    int stopFrame = Player_GetStopFrame(client);
    if (stopFrame > 0 && !IsFakeClient(client) && curframe == stopFrame)
    {
        if (bPlayingToRecord)
        {
            DispatchKeyValueVector(client, "origin", pos);
            TeleportEntity(client, NULL_VECTOR, viewangles, velocity);
            SyncPlaybackPhysicsState(client, curframe, frameinfo);

            int endframe = curframe + 1;
            if (endframe > length)
            {
                endframe = length;
            }

            Player_ResizeRecordFrameList(client, endframe);
            Player_SetIsRewinding(client, true);
            Player_SetIsSegmenting(client, true);
            Player_SetHasRun(client, false);
            Player_SetPlayingReplay(client, false);
            Player_SetIsLinearTransition(client, false);
            Player_SetAngleSmooth(client, 0);
            Player_SetSmoothLineTickCount(client, 0);
            Player_SetSmoothLineDecrement(client, 0);
            SetEntityMoveType(client, MOVETYPE_NONE);
            Player_SetRewindFrame(client, endframe - 1);

            ResetButton(client);
            ClientCommand(client, "slot1");

            STR_PrintMessageToAllClients("%N的Replay已经从%d帧继续.", client, endframe);
            return Plugin_Changed;
        }
        else
        {
            FinishReplayPlayback(client);
            STR_PrintMessageToAllClients("%N的Replay在%d帧停止.", client, curframe);
            return Plugin_Continue;
        }
    }

    // 7) 首帧 / 寻帧 / 暂停恢复状态机同步 vs 常规帧轻量 MoveType 修正
    bool bIsStartFrame = (curframe == 0 || curframe == Player_GetStartFrame(client));
    bool bNeedsSync = (bIsStartFrame || Player_GetPlaybackNeedsStateSync(client));
    if (bIsStartFrame)
    {
        Player_SetPlaybackTimeScale(client, fCurrentTimeScale);
    }

    if (bNeedsSync)
    {
        SyncPlaybackPhysicsState(client, curframe, frameinfo);
        Player_SetPlaybackNeedsStateSync(client, false);
    }
    else if (GetClientTeam(client) != L4D2_TEAM_SPECTATOR && IsPlayerAlive(client))
    {
        MoveType curMoveType = GetEntityMoveType(client);
        if (curMoveType == MOVETYPE_NONE || (frameMoveType == MOVETYPE_WALK && curMoveType == MOVETYPE_LADDER))
        {
            SetEntityMoveType(client, MOVETYPE_WALK);
        }
    }

    // 8) 计算平滑插值与自由视角状态
    float applyPos[3], targetAngles[3];
    CopyVector3ToVector3(pos, applyPos);
    CopyVector3ToVector3(viewangles, targetAngles);

    bool bLinearSmoothActive = false;
    bool bFreeAngleActive = false;

    if (Player_GetIsLinearTransition(client))
    {
        float smoothPos[3], smoothAng[3];
        if (ComputeLinearSmoothTransform(client, smoothPos, smoothAng))
        {
            CopyVector3ToVector3(smoothPos, applyPos);
            CopyVector3ToVector3(smoothAng, targetAngles);
            bLinearSmoothActive = true;
        }
    }
    else if (!IsFakeClient(client))
    {
        if (bOnlySetVel)
        {
            Player_SetAngleSmooth(client, g_iAngleSmoothTickCount);
        }
        else
        {
            float zoomAng[3];
            if (ComputeZoomAngleTransition(client, bZoomHeld, curframe, length, zoomAng, bFreeAngleActive))
            {
                CopyVector3ToVector3(zoomAng, targetAngles);
            }
        }
    }

    // 9) 严格顺序应用坐标 -> 速度/视角（先 origin 后 TeleportEntity）
    bool bFrameFreeAngle = ((frameButtons & STR_BTN_FREE_ANGLE) != 0);
    bool bApplyOrigin = (((bExPlay || bNeedsSync) && !bOnlySetVel) || bLinearSmoothActive);
    bool bApplyVel = (bExPlay || bNeedsSync || bOnlySetVel || bLinearSmoothActive);
    bool bApplyAngles = !bOnlySetVel && !bFreeAngleActive && !bFrameFreeAngle && !Player_GetScriptFreeAngle(client);

    ApplyPlaybackTransform(client, applyPos, targetAngles, velocity, bApplyOrigin, bApplyAngles, bApplyVel);

    // 10) 精确覆写 CUserCmd（buttons / wishangles / wishvel / impulse / seed / weapon）
    InjectPlaybackUserCmd(client, buttons, impulse, wishvel, wishangles, weapon, seed,
        frameinfo, targetAngles, bOnlySetVel, bFreeAngleActive);

    // 11) 同帧特殊交互（此时 origin 与 EyeAngles 已为当帧精确值）
    bool bUseEdge = ((frameButtons & IN_USE) != 0);
    if (bUseEdge && curframe > 0)
    {
        any prevFrame[FRAME_Length];
        Player_GetFrame(client, curframe - 1, prevFrame);
        bUseEdge = ((view_as<int>(prevFrame[FRAME_Buttons]) & IN_USE) == 0);
    }
    if (bUseEdge)
    {
        // 先标记 pending 与 handled=false，再发 choose_opendoor/choose_closedoor：
        // 若门在命令内同步开启并触发 door_open/door_close，handled 会立即被置 true 防二次开关
        GetClientEyePosition(client, g_fUseFallbackEye[client]);
        CopyVector3ToVector3(targetAngles, g_fUseFallbackAngles[client]);
        g_iUseFallbackTick[client] = GetGameTickCount();
        g_bUseFallbackHandled[client] = false;
        g_bUseFallbackPending[client] = true;

        if (!IsFakeClient(client))
        {
            FakeClientCommand(client, "choose_opendoor");
            FakeClientCommand(client, "choose_closedoor");
        }
    }

    if ((frameButtons & STR_BTN_IDLE) != 0)
    {
        ST_Idle(client, false);
    }
    if ((frameButtons & STR_BTN_TAKEOVER) != 0)
    {
        ST_Idle(client, true);
    }

    // 12) 触发 OnPlayTick（Forward + VScript）并推进帧索引（0 .. length-1）
    int nextFrame = curframe + 1;
    Player_SetRewindFrame(client, nextFrame);

    FireOnPlayTick(client, hOnPlayTick, nextFrame);

    // 若 OnPlayTick 回调中已停止/重置或切换了新录像，直接返回避免破坏新状态
    if (!Player_GetIsPlayingReplay(client) || Player_GetRewindFrame(client) != nextFrame)
    {
        return Plugin_Changed;
    }

    if (g_ConVar_ShowFrame != null && g_ConVar_ShowFrame.BoolValue)
    {
        float tickinterval = GetTickInterval();
        char curtimebuf[64];
        FormatTimeSpan(curtimebuf, sizeof(curtimebuf), nextFrame * tickinterval);
        PrintCenterText(client, "%d / %d\nTime: %s", nextFrame, length, curtimebuf);
    }

    if (nextFrame >= length)
    {
        if (!IsFakeClient(client) && ((frameButtons & IN_ATTACK) != 0))
        {
            g_iReplayEndFireTick[client] = GetGameTickCount();
        }
        FinishReplayPlayback(client);
    }

    return Plugin_Changed;
}

//=============================================================================
// Debug 显示 — VScript HUD
//=============================================================================

/**
 * @brief 将按键位掩码格式化为人类可读的短名称字符串。
 *
 * @param[in]  mask    按键位掩码。
 * @param[out] buffer  输出缓冲区。
 * @param[in]  maxlen  缓冲区大小。
 */
static void Debug_ButtonsToString(int mask, char[] buffer, int maxlen)
{
    buffer[0] = '\0';

    if (mask & IN_ATTACK)    StrCat(buffer, maxlen, " +att");
    if (mask & IN_JUMP)      StrCat(buffer, maxlen, " +jmp");
    if (mask & IN_DUCK)      StrCat(buffer, maxlen, " +duck");
    if (mask & IN_FORWARD)   StrCat(buffer, maxlen, " +fwd");
    if (mask & IN_BACK)      StrCat(buffer, maxlen, " +back");
    if (mask & IN_USE)       StrCat(buffer, maxlen, " +use");
    if (mask & IN_LEFT)      StrCat(buffer, maxlen, " +left");
    if (mask & IN_RIGHT)     StrCat(buffer, maxlen, " +right");
    if (mask & IN_MOVELEFT)  StrCat(buffer, maxlen, " +mleft");
    if (mask & IN_MOVERIGHT) StrCat(buffer, maxlen, " +mright");
    if (mask & IN_ATTACK2)   StrCat(buffer, maxlen, " +att2");
    if (mask & IN_RELOAD)    StrCat(buffer, maxlen, " +rel");
    if (mask & IN_ZOOM)      StrCat(buffer, maxlen, " +zoom");
    if (mask & IN_SPEED)     StrCat(buffer, maxlen, " +spd");
    if (mask & IN_WALK)      StrCat(buffer, maxlen, " +walk");
}

/**
 * @brief 初始化 Debug HUD 的 VScript 根表与 HUD_MID_BOX 布局。
 *
 * 发送到 entity 0（g_MapScript 所在作用域），并启用 terror_gamerules 的 m_bChallengeModeActive。
 */
public void STR_InitDebugHUD()
{
    SetVariantString("::g_STR_Dbg <- {Fields = {}}");
    AcceptEntityInput(0, "RunScriptCode");
    SetVariantString("::g_STR_Dbg.Fields.main <- {slot = g_MapScript.HUD_MID_BOX, dataval = \"\", flags = g_MapScript.HUD_FLAG_NOBG | g_MapScript.HUD_FLAG_ALIGN_LEFT}; HUDPlace(g_MapScript.HUD_MID_BOX, 0.43, 0.42, 0.5, 0.3);");
    AcceptEntityInput(0, "RunScriptCode");

    int gamerules = FindEntityByClassname(-1, "terror_gamerules");
    if (gamerules != -1)
    {
        SetVariantString("NetProps.SetPropInt(self, \"m_bChallengeModeActive\", 1)");
        AcceptEntityInput(gamerules, "RunScriptCode");
    }
}

/**
 * @brief 更新指定客户端的 Debug HUD 显示（关闭后仅清屏一次，消除空闲 RunScriptCode 开销）。
 *
 * @param[in] client  客户端索引。
 */
public void STR_UpdateDebugDisplay(int client)
{
    if (IsFakeClient(client))
    {
        return;
    }

    if (!g_bDebugEnabled[client] || g_iDebugTargetMask[client] == 0)
    {
        if (Player_GetDebugHudNeedsClear(client))
        {
            Player_SetDebugHudNeedsClear(client, false);
            SetVariantString("if (\"g_STR_Dbg\" in getroottable() && \"main\" in g_STR_Dbg.Fields) { g_STR_Dbg.Fields.main.dataval = \"\"; HUDSetLayout(g_STR_Dbg); }");
            AcceptEntityInput(client, "RunScriptCode");
        }
        return;
    }

    if (!Player_GetDebugHudNeedsClear(client))
    {
        STR_InitDebugHUD();
        Player_SetDebugHudNeedsClear(client, true);
    }

    char modeTag[12];
    strcopy(modeTag, sizeof(modeTag), (g_ConVar_ExPlay != null && g_ConVar_ExPlay.BoolValue) ? "ExPlay" : "Input");

    char debugBuf[1024];
    debugBuf[0] = '\0';

    for (int i = 1, printCounter = 1; i <= MaxClients && printCounter < 3; i++)
    {
        if ((g_iDebugTargetMask[client] & (1 << i)) == 0)
        {
            continue;
        }
        if (!IsClientInGame(i))
        {
            continue;
        }

        printCounter++;

        float vel[3];
        GetEntPropVector(i, Prop_Data, "m_vecAbsVelocity", vel);
        float velMag = GetVectorLength(vel);

        int flags = GetEntProp(i, Prop_Send, "m_fFlags");
        int curButtons = GetClientButtons(i);

        char btnStr[128];
        Debug_ButtonsToString(curButtons, btnStr, sizeof(btnStr));

        if (btnStr[0] != '\0')
        {
            int start = 0;
            while (btnStr[start] == ' ')
            {
                start++;
            }
            if (start > 0)
            {
                strcopy(btnStr, sizeof(btnStr), btnStr[start]);
            }
        }
        else
        {
            strcopy(btnStr, sizeof(btnStr), "-");
        }

        char btnWithCode[128];
        FormatEx(btnWithCode, sizeof(btnWithCode), "[%d] %s", curButtons, btnStr);

        char frameInfo[32];
        if (Player_GetIsPlayingReplay(i))
        {
            int curFrame = Player_GetRewindFrame(i);
            int totalFrames = Player_GetRecordedFramesCount(i);
            FormatEx(frameInfo, sizeof(frameInfo), "%d/%d", curFrame, totalFrames);
        }
        else
        {
            strcopy(frameInfo, sizeof(frameInfo), "-");
        }

        char title[64];
        FormatEx(title, sizeof(title), "[%N]", i);

        char titleBuf[24], frameBuf[12], flagsBuf[6], velBuf[8];
        FormatEx(titleBuf, sizeof(titleBuf), "%-10s", title);
        FormatEx(frameBuf, sizeof(frameBuf), "%5s", frameInfo);
        FormatEx(flagsBuf, sizeof(flagsBuf), "%4d", flags);
        FormatEx(velBuf, sizeof(velBuf), "%6.0f", velMag);

        char line[512];
        FormatEx(line, sizeof(line), "%s [%s] 帧:%s  F:%s  VEL:%s  %s\n",
            titleBuf, modeTag, frameBuf, flagsBuf, velBuf, btnWithCode);

        StrCat(debugBuf, sizeof(debugBuf), line);
    }

    if (debugBuf[0] == '\0')
    {
        return;
    }

    ReplaceString(debugBuf, sizeof(debugBuf), "\"", "'");
    ReplaceString(debugBuf, sizeof(debugBuf), "\n", "\\n");

    char sScript[1024];
    FormatEx(sScript, sizeof(sScript),
        "if (\"g_STR_Dbg\" in getroottable() && \"main\" in g_STR_Dbg.Fields) { g_STR_Dbg.Fields.main.dataval = \"%s\"; HUDSetLayout(g_STR_Dbg); }",
        debugBuf);
    SetVariantString(sScript);
    AcceptEntityInput(client, "RunScriptCode");
}
