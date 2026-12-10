#if defined REPLAYPLAYBACK_INCLUDED
#endinput
#endif
#define REPLAYPLAYBACK_INCLUDED

#include "STAPlayer.inc"
#include "ReplayFrame.inc"
#include "ItemList.inc"

/**
 * @brief 用于平滑角度过渡的 tick 数量（全局常量）。
 */
static const int g_iAngleSmoothTickCount = 10;

/**
 * @brief 全局临时变量：角度平滑的参考帧角度。
 * 用于视角平滑插值的起点。
 */
static float g_fSmoothRefFrameAngles[2];

/**
 * @brief 全局临时变量：当前玩家实际视角的副本。
 * 用于视角平滑插值的计算。
 */
static float g_fSmoothCurrentAngles[3];

/**
 * @brief 全局临时变量：视角平滑插值结果的输出缓冲。
 */
static float g_fSmoothOutViewAngles[3];

/**
 * @brief 全局临时变量：上一帧的参考角度。
 * 用于自由视角过渡的角度缓存。
 */
static float g_fSmoothPrevFrameAngles[2];

/**
 * @brief 将玩家设置到指定帧的位置/角度/速度。
 * 从帧数据中读取位置/角度/速度并应用到目标客户端。
 *
 * @param source       帧数据来源的玩家。
 * @param target       要应用帧数据的目标客户端。
 * @param frame        帧索引。
 */
public void SetPlayerReplayFrame(int source, int target, int frame)
{
    any frameinfo[FRAME_Length];
    Player_GetFrame(source, frame, frameinfo);
    
    float pos[3];
    float frameangles[2];
    float velocity[3];
    GetArrayVector3(frameinfo, FRAME_PosX, pos);
    GetArrayVector2(frameinfo, FRAME_AngX, frameangles);
    GetArrayVector3(frameinfo, FRAME_VelX, velocity);
    
    float viewangles[3];
    CopyVector2ToVector3(frameangles, viewangles);
    
    TeleportEntity(target, pos, viewangles, velocity);
}

/**
 * @brief 处理倒带/快进逻辑。
 * 根据玩家的 Rewind/FastForward 按键状态调整当前播放帧。
 *
 * @param client  客户端索引。
 */
public void HandleReplayRewind(int client)
{
    int lastindex = Player_GetRecordedFramesCount(client) - 1;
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
    
    curframe = Player_GetRewindFrame(client);
    
    if (curframe < 0)
    {
        Player_SetRewindFrame(client, 0);
    }
    else if (curframe > lastindex)
    {
        Player_SetRewindFrame(client, lastindex);
    }
    
    // 显示当前帧信息（暂停/倒带时始终显示，不依赖 ConVar）
    curframe = Player_GetRewindFrame(client);
    if (lastindex > 0)
    {
        float tickinterval = GetTickInterval();
        int timeframe = curframe - Player_GetStartTimeReplayTick(client);
        if (timeframe < 0) timeframe = 0;
        
        float curtime = timeframe * tickinterval;
        char curtimebuf[64];
        FormatTimeSpan(curtimebuf, sizeof(curtimebuf), curtime);
        
        PrintCenterText(client, "%d / %d\nTime: %s", curframe, lastindex, curtimebuf);
    }
}

/**
 * @brief 处理自由视角线性平滑过渡（仅对真人玩家有效）。
 * 当玩家按住 IN_ZOOM 时锁定视角不动，松开后从当前视角平滑过渡到录制视角。
 *
 * @param client       客户端索引。
 * @param buttons      当前按键掩码。
 * @param frameinfo    当前播放帧数据。
 * @param viewangles   播放帧的目标视角。
 * @param pos          播放帧的目标位置。
 * @param velocity     播放帧的目标速度。
 * @param bOnlySetVel  是否仅设置速度。
 * @param fPlaybackTimeScale 播放时的 host_timescale 值。
 * @return             true 表示已处理（不继续走普通播放路径）。
 */
static bool HandleAngleSmoothTransition(int client, int buttons,
    float pos[3], float velocity[3], float fPlaybackTimeScale)
{
    bool handled = false;
    
    if (buttons & IN_ZOOM)
    {
        // 锁定视角：设置位置和速度，但不设置角度
        TeleportEntity(client, NULL_VECTOR, NULL_VECTOR, velocity);
        DispatchKeyValueVector(client, "origin", pos);
        Player_SetAngleSmooth(client, g_iAngleSmoothTickCount);
        SetConVarFloat(FindConVar("host_timescale"), 0.08, true, true);
        handled = true;
    }
    else
    {
        int iSmooth = Player_GetAngleSmooth(client);
        if (iSmooth > 0)
        {
            // 视角平滑过渡中
            int preframeang = Player_GetRewindFrame(client) + g_iAngleSmoothTickCount;
            int frameCount = Player_GetRecordedFramesCount(client);
            if (preframeang >= frameCount)
            {
                preframeang = frameCount - 1;
            }
            
            any preframeinfoang[FRAME_Length];
            Player_GetFrame(client, preframeang, preframeinfoang);
            GetArrayVector2(preframeinfoang, FRAME_AngX, g_fSmoothPrevFrameAngles);
            
            if (iSmooth == g_iAngleSmoothTickCount)
            {
                g_fSmoothRefFrameAngles = g_fSmoothPrevFrameAngles;
                GetClientEyeAngles(client, g_fSmoothCurrentAngles);
                SetConVarFloat(FindConVar("host_timescale"), fPlaybackTimeScale, true, true);
            }
            
            float outang[2];
            outang[0] = LinearInterPolation(g_fSmoothCurrentAngles[0], g_fSmoothRefFrameAngles[0],
                g_iAngleSmoothTickCount - iSmooth, g_iAngleSmoothTickCount);
            outang[1] = LinearInterPolation(g_fSmoothCurrentAngles[1], g_fSmoothRefFrameAngles[1],
                g_iAngleSmoothTickCount - iSmooth, g_iAngleSmoothTickCount);
            
            CopyVector2ToVector3(outang, g_fSmoothOutViewAngles);
            TeleportEntity(client, NULL_VECTOR, g_fSmoothOutViewAngles, velocity);
            DispatchKeyValueVector(client, "origin", pos);
            Player_SetAngleSmooth(client, iSmooth - 1);
            handled = true;
        }
    }
    
    return handled;
}

/**
 * @brief 处理线性位置/角度平滑过渡。
 * 从起始帧位置线性插值到结束帧位置。
 *
 * @param client     客户端索引。
 * @param velocity   当前帧的速度向量。
 * @return           true 表示已应用平滑插值。
 */
static bool HandleLinearSmoothTransition(int client, float velocity[3])
{
    int linetick = Player_GetSmoothLineTickCount(client);
    int iLineSmooth = Player_GetSmoothLineDecrement(client);
    
    if (iLineSmooth == linetick)
    {
        // 初始化平滑数据
        float pos_start[3];
        float viewangles_start[3];
        GetClientAbsOrigin(client, pos_start);
        GetClientEyeAngles(client, viewangles_start);
        
        Player_SetSmoothStartPos(client, pos_start);
        Player_SetSmoothStartAngles(client, viewangles_start);
        
        any frameinfo_linesmooth[FRAME_Length];
        Player_GetFrame(client, Player_GetEndFrame(client), frameinfo_linesmooth);
        
        float pos_end[3];
        float frameangles_end[2];
        GetArrayVector3(frameinfo_linesmooth, FRAME_PosX, pos_end);
        GetArrayVector2(frameinfo_linesmooth, FRAME_AngX, frameangles_end);
        
        Player_SetSmoothEndPos(client, pos_end);
        Player_SetSmoothEndFrameAngles(client, frameangles_end);
    }
    
    if (iLineSmooth > 0)
    {
        float startPos[3], endPos[3], startAng[3], endFrameAng[2];
        Player_GetSmoothStartPos(client, startPos);
        Player_GetSmoothEndPos(client, endPos);
        Player_GetSmoothStartAngles(client, startAng);
        Player_GetSmoothEndFrameAngles(client, endFrameAng);
        
        float outpos[3], outang[2], viewangles_line[3];
        
        outpos[0] = LinearInterPolation_Pos(startPos[0], endPos[0], linetick - iLineSmooth, linetick);
        outpos[1] = LinearInterPolation_Pos(startPos[1], endPos[1], linetick - iLineSmooth, linetick);
        outpos[2] = LinearInterPolation_Pos(startPos[2], endPos[2], linetick - iLineSmooth, linetick);
        
        outang[0] = LinearInterPolation(startAng[0], endFrameAng[0], linetick - iLineSmooth, linetick);
        outang[1] = LinearInterPolation(startAng[1], endFrameAng[1], linetick - iLineSmooth, linetick);
        CopyVector2ToVector3(outang, viewangles_line);
        
        TeleportEntity(client, NULL_VECTOR, viewangles_line, velocity);
        DispatchKeyValueVector(client, "origin", outpos);
        
        Player_SetSmoothLineDecrement(client, iLineSmooth - 1);
        
        return true;
    }
    else
    {
        // 平滑结束
        Player_SetIsLinearTransition(client, false);
        return false;
    }
}

/**
 * @brief 注入播放帧的按键指令到客户端。
 * 移动/蹲跳类按键经 ClientCommand 下发；动作键（攻击/右键/装填/使用）对
 * fake client 经 ClientCommand，对真人客户端合并进服务端按键掩码。
 * 将帧数据的按键信息转换为 +duck/-duck 等指令。
 *
 * @param client       客户端索引。
 * @param buttons      当前按键掩码（可修改，真人客户端的动作键在此合并）。
 * @param frameinfo    当前播放帧数据。
 * @param frameinfo_action 下一帧数据（用于解决1tick延迟问题）。
 * @param bOnlySetVel  是否仅设置速度（跳过部分地面移动按键）。
 */
public void InjectPlaybackButtons(int client, int& buttons, any frameinfo[FRAME_Length],
    any frameinfo_action[FRAME_Length], bool bOnlySetVel)
{
    int ibuttons = frameinfo[FRAME_Buttons];
    int ibuttonsEx = frameinfo_action[FRAME_Buttons];
    
    if (!IsFakeClient(client) || frameinfo[FRAME_MOVETYPE] == MOVETYPE_LADDER || (GetClientTeam(client) == 3))
    {

        if (ibuttons & IN_JUMP) buttons |= IN_JUMP;
        else buttons &= ~IN_JUMP;
        
        if (ibuttons & IN_DUCK) ClientCommand(client, "+duck");
        else ClientCommand(client, "-duck");

        // 爬梯时 FL_ONGROUND 为 false，移除该限制使 +forward 能正常发送
        if (ibuttons & IN_FORWARD && !bOnlySetVel)
            ClientCommand(client, "+forward");
        else ClientCommand(client, "-forward");
        
        if (ibuttons & IN_BACK && !bOnlySetVel)
            ClientCommand(client, "+back");
        else ClientCommand(client, "-back");
        
        if (ibuttons & IN_LEFT && !bOnlySetVel)
            ClientCommand(client, "+left");
        else ClientCommand(client, "-left");
        
        if (ibuttons & IN_RIGHT && !bOnlySetVel)
            ClientCommand(client, "+right");
        else ClientCommand(client, "-right");

        if (ibuttons & IN_MOVELEFT && !bOnlySetVel)
            ClientCommand(client, "+moveleft");
        else ClientCommand(client, "-moveleft");

        if (ibuttons & IN_MOVERIGHT && !bOnlySetVel)
            ClientCommand(client, "+moveright");
        else ClientCommand(client, "-moveright");

        if (ibuttons & IN_ATTACK2) ClientCommand(client, "+attack2");
        else ClientCommand(client, "-attack2");
        
        if (ibuttons & IN_RELOAD) ClientCommand(client, "+reload");
        else ClientCommand(client, "-reload");
    }
    
    // 扩展按键（下一帧）：+use 使用 ibuttonsEx（因为开门需要提前1tick）
    // 仅对 fake client 发送 ClientCommand。真人客户端的 +use 会经
    // "客户端本机按键状态 → usercmd" 反馈回路，比下方的掩码合并晚若干
    // tick 再产生一个 use 上升沿；手里已持有携带物（油桶等）时，第二个
    // 上升沿等于"再按一次E"，导致先拾取后丢弃（慢速时错位更大更明显）。
    // 真人客户端只保留掩码合并，由服务端权威处理拾取/开门。
    if (IsFakeClient(client))
    {
        if (ibuttonsEx & IN_USE) ClientCommand(client, "+use");
        else ClientCommand(client, "-use");
    }

    // 真人客户端：将动作键合并进服务端按键掩码。
    // ClientCommand 依赖客户端本机执行，对远程联机客户端不可靠（可能被
    // cl_restrict_server_commands 拦截），联机时其他客户端会看不到按E/右键
    // 等动作；掩码由服务端直接处理（门交互/推击/开火均为服务端判定并同步），
    // 保证动作必然发生。帧不含该键时无需显式清除，下一 tick 客户端掩码
    // 自然归零。注意 +use 不再对真人客户端发送 ClientCommand（见上方注释，
    // 双路径会产生第二个 use 上升沿导致携带物被丢弃）。
    if (!IsFakeClient(client))
    {
        if (ibuttons & IN_ATTACK) buttons |= IN_ATTACK;
        if (ibuttons & IN_ATTACK2) buttons |= IN_ATTACK2;
        if (ibuttons & IN_RELOAD) buttons |= IN_RELOAD;
        if (ibuttons & IN_USE) buttons |= IN_USE;
        // use 必须用当前帧（ibuttons），与攻击键同帧：掩码路径没有
        // ClientCommand 的"本机输入状态 → 下一帧 usercmd"管道延迟，无需
        // 提前 1 tick 补偿，同帧注入与录制的因果一致，use 判定位置与录像
        // 按 E 时刻重合。若沿用 fake client ClientCommand 路径的 ibuttonsEx
        // （提前 1 帧），移动中（边走边按 E 开门/拾取）判定位置比录像落后
        // 约一个身位（220u/s ≈ 7 单位/帧），玩家恰好在可用范围边缘按下时
        // FindUseEntity 落空，门/拾取无反应；站立时前后帧位置相同，不受
        // 影响（主机实测 100% 复现）。
    }

    // 攻击按键：仅对 fake client 发送 ClientCommand；真人客户端只走上方掩码合并。
    // 不再对真人客户端发送 +attack/-attack（同 MR）：该指令经"客户端本机输入
    // 状态 → usercmd"反馈回路，比掩码合并晚 1~N tick 生效，会在帧数据释放攻击
    // 后多打出"尾巴弹"，且使客户端预测的开火 tick 与服务端错位（本人枪声忽有
    // 忽无）；暂停时 HandleReplayPlayback 提前 return 会令 -attack 发不出去，
    // 闩住的 +attack 导致暂停期间持续开火。真人客户端枪声缺失由
    // Event_STR_WeaponFire 补播解决。fake client 路径保留：爬梯帧不执行
    // buttons 帧数据赋值，掩码不覆盖该场景下的开火。
    if (IsFakeClient(client))
    {
        if (ibuttons & IN_ATTACK) ClientCommand(client, "+attack");
        else ClientCommand(client, "-attack");
    }
}

//=============================================================================
// 开火声音补偿（同 MR 1.3.12 方案）
// 真人客户端在播放中由服务端掩码注入的开火，本人客户端没有预测该次开火、
// 本地不播放枪声（L4D2 中开火者本人的枪声依赖客户端预测播放），需在
// weapon_fire 事件中手动补播；客户端自己按住攻击键产生的开火（已预测、
// 本地已响）不补播。
//=============================================================================

/**
 * @brief 播放期间记录各客户端本 tick 原始输入是否含 IN_ATTACK。
 * 在 HandleReplayPlayback 入口（修改 buttons 之前）采集，供
 * Event_STR_WeaponFire 区分"客户端自己预测的开火"与"掩码注入的开火"。
 */
static bool g_bReplayOwnFireInput[MAXPLAYERS + 1];

/**
 * @brief 根据 weapon_fire 事件的武器名获取需要补播的开火音效脚本名。
 *
 * 基础映射与 MR（Movement Reader）1.3.12 一致（M60.Fire 等已对照
 * game_sounds_weapons.txt 验证）；霰弹枪的服务端枪声本来就能送达本人
 * 客户端，补播会出现双声，故跳过（同 MR 1.3.13）。
 * CSS 系列武器（MP5/SG552/AWP/Scout）为 MR 映射表的补充，音效名取自
 * 各武器脚本 SoundData 的 single_shot 字段（weapon_smg_mp5.txt 等）。
 *
 * @param sWeapon    weapon_fire 事件的 weapon 字段（不含 weapon_ 前缀）。
 * @param client     开火客户端索引（用于双持手枪的弹匣奇偶判定）。
 * @param sSound     输出音效脚本名缓冲。
 * @param maxlen     输出缓冲大小。
 * @return           true 表示该武器需要补播且 sSound 有效，false 表示无需补播。
 */
static bool Replay_GetFireSoundName(const char[] sWeapon, int client, char[] sSound, int maxlen)
{
    sSound[0] = '\0';

    // 霰弹枪不补播（服务端声音可达本人，补播双声）
    if (StrEqual(sWeapon, "pumpshotgun") || StrEqual(sWeapon, "shotgun_chrome")
        || StrEqual(sWeapon, "shotgun_spas") || StrEqual(sWeapon, "autoshotgun"))
    {
        return false;
    }

    if (StrEqual(sWeapon, "pistol"))
    {
        int weapon = GetEntPropEnt(client, Prop_Send, "m_hActiveWeapon");
        if (weapon != -1 && GetEntProp(weapon, Prop_Send, "m_hasDualWeapons"))
        {
            // 双持交替开火：按弹匣奇偶区分左右枪音效（同 MR）
            strcopy(sSound, maxlen, (GetEntProp(weapon, Prop_Send, "m_iClip1") % 2) ? "Pistol_Silver.Fire" : "Pistol.DualFire");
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
 * @brief weapon_fire 事件回调：为掩码注入的开火在本人客户端补播枪声。
 *
 * 服务端掩码注入的开火，其他客户端能听到服务端广播的枪声，但开火者本人
 * 的客户端没有预测该次开火、本地无声；此处仅对回放中的真人客户端、且本
 * tick 原始输入不含 IN_ATTACK 的开火用 playgamesound 补播（同 MR 1.3.12）。
 *
 * @param event             事件句柄。
 * @param name              事件名。
 * @param dontBroadcast     是否禁止广播。
 * @note                   客户端自己按键产生的开火已由客户端预测播放，跳过补播；
 *                         播放结束重置状态那一 tick 的最后一发可能因回放状态已
 *                         清除而漏补（与 MR 行为一致）。
 */
public void Event_STR_WeaponFire(Event event, const char[] name, bool dontBroadcast)
{
    int client = GetClientOfUserId(GetEventInt(event, "userid"));
    if (client < 1 || client > MaxClients || !IsClientInGame(client)) return;
    if (!Player_GetIsPlayingReplay(client) || IsFakeClient(client)) return;
    if (g_bReplayOwnFireInput[client]) return; // 客户端自己预测的开火，本地已响

    char sWeapon[32];
    GetEventString(event, "weapon", sWeapon, sizeof(sWeapon));

    char sSound[64];
    if (!Replay_GetFireSoundName(sWeapon, client, sSound, sizeof(sSound))) return;

    ClientCommand(client, "playgamesound %s", sSound);
}

//=============================================================================
// use 兜底门扫描
// 播放时引擎自身的 use 判定存在两层失效可能，均导致 player_use 事件不触发、
// 门无反应，需兜底：
// 1. 物理重现误差：播放的移动由 TeleportEntity 速度 + wishvel 注入经引擎
//    物理积分重现，与录制真实物理不逐 tick 相等，连跳等高速移动下判定瞬间
//    偏离录像按 E 位置数个单位，恰在门可用范围边缘时 FindUseEntity 落空。
// 2. 旋转门对通用 trace 隐身（实测）：prop_door_rotating 被开关过（门板转
//    动过）之后，通用射线检测（含引擎自身 use 扫描）不再命中其门板——实体
//    碰撞体仍在原位（TR_ClipRayToEntity 定点裁剪可命中），疑为引擎对带
//    FSOLID_CUSTOMRAYTEST 标志的旋转门实体在门板旋转后未更新通用 trace 的
//    可见性。因此兜底不能依赖通用 trace，必须对附近门实体逐个定点裁剪。
// 兜底策略：use 触发沿时缓存录制位置的眼睛坐标与视角，下一 tick 若引擎
// 路径未命中门（player_use 事件未触发），对附近门实体逐个定点裁剪射线，
// 命中且可见（比世界命中更近）的最近门直接开/关，使门交互不依赖物理重现
// 精度与门的 trace 可见性。fake/真人客户端统一生效。
//=============================================================================

/**
 * @brief use 兜底门扫描的判定距离上限（眼睛到门板命中点）。
 * 录制实测 103 单位处按 E 可开门，取 200 留余量。
 */
#define STR_USE_DOOR_RANGE 200.0

/**
 * @brief use 兜底门扫描的待处理标记：触发沿已记录，等待下一 tick 执行。
 */
bool g_bUseFallbackPending[MAXPLAYERS + 1];

/**
 * @brief use 兜底门扫描的已处理标记：引擎自身扫描已命中该门（player_use
 * 事件触发且目标是 prop_door_rotating），兜底扫描跳过以防二次开关门。
 */
bool g_bUseFallbackHandled[MAXPLAYERS + 1];

/**
 * @brief use 触发沿的 GameTick，用于 pending 新鲜度校验：正常情况下兜底在
 * 下一 tick 执行；若播放会话在期间被结束/重置，遗留的 pending 会在新会话
 * 的第一 tick 被读到，tick 差过大即放弃，避免用旧会话坐标误扫门。
 */
int g_iUseFallbackTick[MAXPLAYERS + 1];

/**
 * @brief use 触发沿时刻缓存的眼睛位置（≈ 录像按 E 时刻的视线起点）。
 */
float g_fUseFallbackEye[MAXPLAYERS + 1][3];

/**
 * @brief use 触发沿时刻缓存的录制视角（兜底扫描方向）。
 */
float g_fUseFallbackAngles[MAXPLAYERS + 1][3];

/**
 * @brief 开/关旋转门：根据门的当前状态取反。
 *
 * @param entity     prop_door_rotating 实体索引。
 * @param activator  触发者客户端索引（作为门输入的 activator）。
 */
stock void STR_ToggleRotatingDoor(int entity, int activator)
{
    if (!GetEntProp(entity, Prop_Send, "m_eDoorState"))
        AcceptEntityInput(entity, "PlayerOpen", activator);
    else
        AcceptEntityInput(entity, "PlayerClose", activator);
}

/**
 * @brief use 兜底门扫描：对附近门实体逐个定点裁剪射线，开/关命中的最近门。
 *
 * 不使用通用 trace（旋转过的 prop_door_rotating 对其不可见，见节首说明），
 * 而是 FindEntityByClassname 枚举附近的 prop_door_rotating(_checkpoint)，
 * 对每个实体用 TR_ClipRayToEntityEx 沿触发沿缓存的眼睛位置与录制视角定点
 * 裁剪：命中距离在判定范围内、且比通用 trace 的世界命中点更近（未被墙
 * 遮挡）的最近门即为目标，直接开/关。判定发生在触发沿的下一 tick 的
 * RunCmd 阶段（HandleReplayPlayback 顶部），此时引擎本 tick 的 use 判定
 * 已结束，不存在与引擎同时开关门的竞争。
 *
 * @param client  客户端索引。
 */
void STR_PerformFallbackDoorScan(int client)
{
    // 通用 trace 首个命中距离，作为遮挡判定基准（门命中必须比它更近，
    // 避免隔墙开关门）。注意旋转过的门对通用 trace 不可见，世界命中的是
    // 门后的墙，门命中距离小于它即代表门确实挡在玩家与墙之间。
    float worldDist = 999999.0;
    Handle world = TR_TraceRayFilterEx(g_fUseFallbackEye[client], g_fUseFallbackAngles[client],
        MASK_SHOT, RayType_Infinite, STR_TraceFilterSkipClient, client);
    if (world != INVALID_HANDLE)
    {
        if (TR_DidHit(world))
        {
            float vecEnd[3];
            TR_GetEndPosition(vecEnd, world);
            worldDist = GetVectorDistance(g_fUseFallbackEye[client], vecEnd);
        }
        CloseHandle(world);
    }

    int bestDoor = -1;
    float bestDist = 0.0;
    static const char sDoorTypes[][] = { "prop_door_rotating", "prop_door_rotating_checkpoint" };
    for (int t = 0; t < 2; t++)
    {
        int ent = -1;
        while ((ent = FindEntityByClassname(ent, sDoorTypes[t])) != -1)
        {
            // 粗筛：门铰链原点超出判定范围（含门板长度余量）的跳过
            float doorPos[3];
            GetEntPropVector(ent, Prop_Send, "m_vecOrigin", doorPos);
            if (GetVectorDistance(g_fUseFallbackEye[client], doorPos) > STR_USE_DOOR_RANGE + 150.0)
            {
                continue;
            }

            // 定点裁剪：该门碰撞体与判定射线的交点距离
            float dist = 0.0;
            Handle clip = TR_ClipRayToEntityEx(g_fUseFallbackEye[client], g_fUseFallbackAngles[client],
                MASK_SHOT, RayType_Infinite, ent);
            if (clip != INVALID_HANDLE)
            {
                if (TR_DidHit(clip))
                {
                    float vecEnd[3];
                    TR_GetEndPosition(vecEnd, clip);
                    dist = GetVectorDistance(g_fUseFallbackEye[client], vecEnd);
                }
                CloseHandle(clip);
            }

            // 遮挡判定用 +1 容差：门未被旋转时对通用 trace 可见，worldDist
            // 就是门板自身（dist == worldDist），必须放行；门被墙遮挡时门
            // 命中距离必然大于墙面命中距离，被拒绝。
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

/**
 * @brief 兜底门扫描的射线过滤器：跳过触发 use 的玩家本人。
 *
 * @param entity        被检测实体索引。
 * @param contentsMask  内容掩码。
 * @param data          触发 use 的客户端索引。
 * @return              true 表示参与检测，false 表示跳过。
 */
public bool STR_TraceFilterSkipClient(int entity, int contentsMask, any data)
{
    return entity != data;
}

/**
 * @brief 处理播放模式的 OnPlayerRunCmd 回调。
 * 包含：帧迭代、位置/角度/速度应用、按键注入、线性/视角平滑、
 * 暂停处理、播放转录制、播放结束检测。
 *
 * @param client             客户端索引。
 * @param buttons            按键掩码（可修改）。
 * @param wishvel            期望速度向量（可修改，用于爬梯）。
 * @param wishangles         期望角度。
 * @param weapon             武器实体索引。
 * @param hOnPlayTick        OnPlayTick 全局转发句柄。
 * @param bPlayWhenIncapacitated 是否在倒地时继续播放。
 * @param bPlayingToRecord   是否启用播放转录制功能。
 * @param bOnlySetVel        是否仅设置速度。
 * @param fPlaybackTimeScale 播放时的 host_timescale 值。
 * @return                   Action 值。
 */
public Action HandleReplayPlayback(int client, int& buttons, float wishvel[3], float wishangles[3],
    int& weapon, Handle hOnPlayTick, bool bPlayWhenIncapacitated, bool bPlayingToRecord,
    bool bOnlySetVel, float fPlaybackTimeScale)
{
    // 记录本 tick 原始输入是否含 IN_ATTACK。必须在修改 buttons 和任何提前
    // return（倒地/暂停）之前采集：暂停期间玩家自己按键开火属于客户端预测
    // 开火，Event_STR_WeaponFire 需要凭新鲜标志跳过补播，否则会双声。
    g_bReplayOwnFireInput[client] = ((buttons & IN_ATTACK) != 0);

    // use 兜底门扫描：上一 tick 的 use 触发沿若未被引擎路径处理
    // （player_use 事件未命中门），在此执行兜底。放在函数最顶部（任何提前
    // return 之前）保证暂停时也不丢；此时引擎上一 tick 的 use 判定已结束，
    // 不存在与引擎同时开关门的竞争。tick 新鲜度校验丢弃跨会话的遗留
    // pending；播放已结束（未进入本函数）的 pending 由同校验自然失效。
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

    // 倒地检查
    if (!bPlayWhenIncapacitated)
    {
        if (GetEntProp(client, Prop_Send, "m_isIncapacitated") != 0)
        {
            return Plugin_Continue;
        }
    }
    
    // 暂停检查
    if (Player_GetIsPauseWhilePlaying(client))
    {
        // 暂停时保持位置不动
        TeleportEntity(client, NULL_VECTOR, NULL_VECTOR, Float:{0.0, 0.0, 0.0});
        return Plugin_Continue;
    }

    // =========================================================
    // 多人同步开始：武装玩家等待统一起始 tick
    // =========================================================
    if (g_iReplaySyncStartTick > 0 && g_bReplaySyncArmed[client])
    {
        if (GetGameTickCount() >= g_iReplaySyncStartTick)
        {
            g_bReplaySyncArmed[client] = false;
            Player_SetIsRewinding(client, false);
        }
        else
        {
            Player_SetPlaybackButtons(client, 0);
            Player_SetPlaybackButtonsEx(client, 0);
            TeleportEntity(client, NULL_VECTOR, NULL_VECTOR, Float:{0.0, 0.0, 0.0});
            return Plugin_Changed;
        }
    }

    bool normalproc = true;
    int curframe = Player_GetRewindFrame(client);
    
    any frameinfo[FRAME_Length];
    Player_GetFrame(client, curframe, frameinfo);
    
    // 下一帧数据用于按键延迟处理
    any frameinfo_action[FRAME_Length];
    Player_GetFrame(client, curframe + 1, frameinfo_action);
    
    // 提取帧数据
    float pos[3];
    float frameangles[2];
    float velocity[3];
    GetArrayVector3(frameinfo, FRAME_PosX, pos);
    GetArrayVector2(frameinfo, FRAME_AngX, frameangles);
    GetArrayVector3(frameinfo, FRAME_VelX, velocity);
    
    float viewangles[3];
    CopyVector2ToVector3(frameangles, viewangles);
    
    // =========================================================
    // StopFrame 处理：播放转录制 / 播放停止
    // =========================================================
    int stopFrame = Player_GetStopFrame(client);
    if (stopFrame > 0 && !IsFakeClient(client))
    {
        if (curframe == stopFrame && bPlayingToRecord)
        {
            // 播放转录制
            normalproc = false;
            HandleReplayRewind(client);
            TeleportEntity(client, NULL_VECTOR, viewangles, velocity);
            DispatchKeyValueVector(client, "origin", pos);
            
            int endframe = Player_GetRewindFrame(client) + 1;
            int framecount = Player_GetRecordedFramesCount(client) - 1;
            if (endframe > framecount)
            {
                endframe = framecount;
            }
            
            Player_ResizeRecordFrameList(client, endframe);
            Player_SetIsRewinding(client, true);
            Player_SetIsSegmenting(client, true);
            Player_SetHasRun(client, false);
            Player_SetPlayingReplay(client, false);
            SetEntityMoveType(client, MOVETYPE_NONE);
            Player_SetRewindFrame(client, endframe - 1);
            
            ResetButton(client);
            ClientCommand(client, "slot1");
            
            STR_PrintMessageToAllClients("%N的Replay已经从%d帧继续.", client, endframe);
            return Plugin_Changed;
        }
        else if (curframe == stopFrame)
        {
            // 播放到指定帧停止
            // 在重置状态前触发 OnPlayTickEnd
            if (g_hOnPlayTickEnd != INVALID_HANDLE)
            {
                char sFileName[PLATFORM_MAX_PATH];
                Player_GetLoadedFileName(client, sFileName, sizeof(sFileName));
                Call_StartForward(g_hOnPlayTickEnd);
                Call_PushCell(client);
                Call_PushString(sFileName);
                Call_Finish();
            }

            char sKeyValue[512];
            char sFileName[PLATFORM_MAX_PATH];
            char sSafeFileName[PLATFORM_MAX_PATH];
            Player_GetLoadedFileName(client, sFileName, sizeof(sFileName));
            strcopy(sSafeFileName, sizeof(sSafeFileName), sFileName);
            ReplaceString(sSafeFileName, sizeof(sSafeFileName), "\"", "'");
            Format(sKeyValue, sizeof(sKeyValue), "if (\"OnPlayTickEnd\" in getroottable()) OnPlayTickEnd(self, \"%s\")", sSafeFileName);
            SetVariantString(sKeyValue);
            AcceptEntityInput(client, "RunScriptCode");

            Player_ResetAllReplayState(client);
            ResetButton(client);
            if (IsClientInGame(client) && GetClientTeam(client) != 1)
            {
                SetEntityMoveType(client, MOVETYPE_WALK);
            }
            STR_PrintMessageToAllClients("%N的Replay在%d帧停止.", client, curframe);
            return Plugin_Continue;
        }
    }
    
    // =========================================================
    // 暂停（倒带/快进）处理
    // =========================================================
    if (Player_GetIsRewinding(client))
    {
        normalproc = false;
        HandleReplayRewind(client);
        TeleportEntity(client, NULL_VECTOR, viewangles, velocity);
        DispatchKeyValueVector(client, "origin", pos);
    }
    
    // =========================================================
    // 武器切换
    // =========================================================
    if (frameinfo[FRAME_WEAPON] > 0 && frameinfo[FRAME_MOVETYPE] != MOVETYPE_LADDER)
    {
        FakeClientCommand(client, "use %s", g_Items[frameinfo[FRAME_WEAPON]]);
    }
    
    // =========================================================
    // 按键注入
    // =========================================================
    InjectPlaybackButtons(client, buttons, frameinfo, frameinfo_action, bOnlySetVel);

    // =========================================================
    // wishvel 注入（cmd->forwardmove/sidemove）
    // 仅设置 buttons / TeleportEntity 速度时，引擎本 tick 的移动代码会先
    // 施加摩擦再根据 wishvel 加速；wishvel≈0 时速度被衰减到摩擦稳态
    // （220 * (1 - sv_friction*tickinterval) ≈ 191），导致平地速度上不了 220。
    // 与 MR 一致，根据帧按键直接注入 ±450 的 forwardmove/sidemove，
    // 对 fake client 和联机真人均生效（ClientCommand +forward 只对主机可靠）。
    // =========================================================
    if (normalproc && !bOnlySetVel)
    {
        int ibuttons_frame = frameinfo[FRAME_Buttons];
        wishvel[0] = 0.0;
        wishvel[1] = 0.0;
        if (ibuttons_frame & IN_FORWARD) wishvel[0] += 450.0;
        if (ibuttons_frame & IN_BACK) wishvel[0] -= 450.0;
        if (ibuttons_frame & IN_MOVERIGHT) wishvel[1] += 450.0;
        if (ibuttons_frame & IN_MOVELEFT) wishvel[1] -= 450.0;
    }

    // =========================================================
    // 位置/角度/速度应用
    // =========================================================
    if (curframe == 0)
    {
        // 第一帧保存当前倍速快照，并强制设置位置/角度/速度
        Player_SetPlaybackTimeScale(client, GetConVarFloat(FindConVar("host_timescale")));
        TeleportEntity(client, NULL_VECTOR, viewangles, velocity);
        DispatchKeyValueVector(client, "origin", pos);
    }
    else
    {
        // 线性平滑处理
        if (Player_GetIsLinearTransition(client))
        {
            if (HandleLinearSmoothTransition(client, velocity))
            {
                // 平滑已完成此帧处理
            }
            else
            {
                // 平滑结束，使用正常帧数据
                TeleportEntity(client, NULL_VECTOR, viewangles, velocity);
                DispatchKeyValueVector(client, "origin", pos);
            }
        }
        else
        {
            // 自由视角平滑过渡（仅对真人玩家）
            if (!IsFakeClient(client))
            {
                int curButtons = GetClientButtons(client);
                bool bOnlySetVelConVar = view_as<bool>(GetConVarBool(FindConVar("str_onlysetvel")));
                
                if (bOnlySetVelConVar)
                {
                    // 仅设置速度模式
                    TeleportEntity(client, NULL_VECTOR, NULL_VECTOR, velocity);
                    DispatchKeyValueVector(client, "origin", pos);
                    Player_SetAngleSmooth(client, g_iAngleSmoothTickCount);
                }
                else if (!HandleAngleSmoothTransition(client, curButtons, pos, velocity, Player_GetPlaybackTimeScale(client)))
                {
                    // 正常播放路径
                    ApplyPlaybackPosition(client, frameinfo, viewangles, velocity, pos, buttons);
                }
            }
            else
            {
                if (frameinfo[FRAME_MOVETYPE] == MOVETYPE_LADDER)
                {
                    // wishvel 已在上方统一注入；爬梯帧不设置 velocity，
                    // 让引擎从按键+wishvel 自然处理爬梯物理
                    TeleportEntity(client, NULL_VECTOR, viewangles, NULL_VECTOR);
                }
                else
                {
                    // 非爬梯帧恢复 MOVETYPE_WALK，防止爬梯状态残留
                    SetEntityMoveType(client, MOVETYPE_WALK);
                    TeleportEntity(client, NULL_VECTOR, viewangles, velocity);
                }
                DispatchKeyValueVector(client, "origin", pos);
                buttons = frameinfo[FRAME_Buttons];
            }
        }
    }
    
    // =========================================================
    // use 触发沿检测：缓存录制按 E 时刻的眼睛坐标与视角，供下一 tick 的
    // 兜底门扫描（STR_PerformFallbackDoorScan）使用。此时本帧位置/视角
    // 刚应用完毕，实时眼睛坐标 ≈ 录像按 E 时刻的视线起点。
    // =========================================================
    if (normalproc)
    {
        bool bUseEdge = ((view_as<int>(frameinfo[FRAME_Buttons]) & IN_USE) != 0);
        if (bUseEdge && curframe > 0)
        {
            // 与上一帧的帧数据比较判定触发沿（本帧含 use 且上一帧不含）
            any frameinfoPrev[FRAME_Length];
            Player_GetFrame(client, curframe - 1, frameinfoPrev);
            bUseEdge = ((view_as<int>(frameinfoPrev[FRAME_Buttons]) & IN_USE) == 0);
        }
        if (bUseEdge)
        {
            GetClientEyePosition(client, g_fUseFallbackEye[client]);
            CopyVector3ToVector3(viewangles, g_fUseFallbackAngles[client]);
            g_iUseFallbackTick[client] = GetGameTickCount();
            g_bUseFallbackHandled[client] = false;
            g_bUseFallbackPending[client] = true;
        }
    }

    // =========================================================
    // 帧推进 & 结束检测
    // =========================================================
    if (normalproc)
    {
        Player_IncrementRewindFrame(client);
        curframe = Player_GetRewindFrame(client);
        int length = Player_GetRecordedFramesCount(client);
        
        // 触发 OnPlayTick 转发
        if (hOnPlayTick != INVALID_HANDLE)
        {
            char sFileName[PLATFORM_MAX_PATH];
            Player_GetLoadedFileName(client, sFileName, sizeof(sFileName));
            Call_StartForward(hOnPlayTick);
            Call_PushCell(client);
            Call_PushCell(curframe);
            Call_PushString(sFileName);
            Call_Finish();
        }

        char sKeyValue[512];
        char sFileName[PLATFORM_MAX_PATH];
        char sSafeFileName[PLATFORM_MAX_PATH];
        Player_GetLoadedFileName(client, sFileName, sizeof(sFileName));
        strcopy(sSafeFileName, sizeof(sSafeFileName), sFileName);
        ReplaceString(sSafeFileName, sizeof(sSafeFileName), "\"", "'");
        Format(sKeyValue, sizeof(sKeyValue), "if (\"OnPlayTick\" in getroottable()) OnPlayTick(self, %d, \"%s\")", curframe, sSafeFileName);
        SetVariantString(sKeyValue);
        AcceptEntityInput(client, "RunScriptCode");
        
        // 显示帧信息（正常播放时受 sm_showframe 控制）
        if (GetConVarBool(FindConVar("sm_showframe")))
        {
            float tickinterval = GetTickInterval();
            char curtimebuf[64];
            FormatTimeSpan(curtimebuf, sizeof(curtimebuf), curframe * tickinterval);
            PrintCenterText(client, "%d / %d\nTime: %s", curframe, length - 1, curtimebuf);
        }
        
        // 播放结束检测
        if (curframe >= length - 2)
        {
            Player_SetRewindFrame(client, length - 1);
            Player_SetIsRewinding(client, false);

            // 在重置状态前触发 OnPlayTickEnd
            if (g_hOnPlayTickEnd != INVALID_HANDLE)
            {
                char sEndFileName[PLATFORM_MAX_PATH];
                Player_GetLoadedFileName(client, sEndFileName, sizeof(sEndFileName));
                Call_StartForward(g_hOnPlayTickEnd);
                Call_PushCell(client);
                Call_PushString(sEndFileName);
                Call_Finish();
            }

            char sEndKeyValue[512];
            char sEndFileName[PLATFORM_MAX_PATH];
            char sEndSafeFileName[PLATFORM_MAX_PATH];
            Player_GetLoadedFileName(client, sEndFileName, sizeof(sEndFileName));
            strcopy(sEndSafeFileName, sizeof(sEndSafeFileName), sEndFileName);
            ReplaceString(sEndSafeFileName, sizeof(sEndSafeFileName), "\"", "'");
            Format(sEndKeyValue, sizeof(sEndKeyValue), "if (\"OnPlayTickEnd\" in getroottable()) OnPlayTickEnd(self, \"%s\")", sEndSafeFileName);
            SetVariantString(sEndKeyValue);
            AcceptEntityInput(client, "RunScriptCode");

            // 在所有状态变量之前释放按键，防止最后一帧注入的
            // +attack/+attack2 等卡死（尤其 +attack 导致左键失效）
            ResetButton(client);
            Player_ResetAllReplayState(client);
            if (IsClientInGame(client) && GetClientTeam(client) != 1)
            {
                SetEntityMoveType(client, MOVETYPE_WALK);
            }
        }
    }
    
    return Plugin_Changed;
}

/**
 * @brief 应用播放帧的位置/角度/速度。
 * 处理爬梯模式（MOVETYPE_LADDER）的特殊逻辑。
 *
 * @param client      客户端索引。
 * @param frameinfo   当前帧数据。
 * @param viewangles  目标视角。
 * @param velocity    目标速度。
 * @param pos         目标位置。
 * @param buttons     当前帧按键掩码（可修改，用于爬梯）。
 * @param wishvel     期望速度向量（可修改，用于爬梯）。
 */
static void ApplyPlaybackPosition(int client, any frameinfo[FRAME_Length],
    float viewangles[3], float velocity[3], float pos[3],
    int& buttons)
{
    if (frameinfo[FRAME_MOVETYPE] == MOVETYPE_LADDER)
    {
        // 爬梯帧：不设置 MOVETYPE/velocity（wishvel 已在 HandleReplayPlayback 统一注入），
        // 让引擎从按键+角度自然处理爬梯物理
        buttons = frameinfo[FRAME_Buttons];
        TeleportEntity(client, NULL_VECTOR, viewangles, NULL_VECTOR);
    }
    else
    {
        // 非爬梯帧恢复 MOVETYPE_WALK，防止爬梯状态残留
        SetEntityMoveType(client, MOVETYPE_WALK);
        TeleportEntity(client, NULL_VECTOR, viewangles, velocity);
    }
    DispatchKeyValueVector(client, "origin", pos);
}

//=============================================================================
// Debug 显示 — VScript HUD 方式
//=============================================================================

/**
 * @brief 将按键掩码转换为可读的短名称字符串。
 */
static void Debug_ButtonsToString(int mask, char[] buffer, int maxlen)
{
    buffer[0] = '\0';

    if (mask & IN_ATTACK)   StrCat(buffer, maxlen, " +att");
    if (mask & IN_JUMP)     StrCat(buffer, maxlen, " +jmp");
    if (mask & IN_DUCK)     StrCat(buffer, maxlen, " +duck");
    if (mask & IN_FORWARD)  StrCat(buffer, maxlen, " +fwd");
    if (mask & IN_BACK)     StrCat(buffer, maxlen, " +back");
    if (mask & IN_USE)      StrCat(buffer, maxlen, " +use");
    if (mask & IN_LEFT)     StrCat(buffer, maxlen, " +left");
    if (mask & IN_RIGHT)    StrCat(buffer, maxlen, " +right");
    if (mask & IN_MOVELEFT) StrCat(buffer, maxlen, " +mleft");
    if (mask & IN_MOVERIGHT)StrCat(buffer, maxlen, " +mright");
    if (mask & IN_ATTACK2)  StrCat(buffer, maxlen, " +att2");
    if (mask & IN_RELOAD)   StrCat(buffer, maxlen, " +rel");
    if (mask & IN_ZOOM)     StrCat(buffer, maxlen, " +zoom");
    if (mask & IN_SPEED)    StrCat(buffer, maxlen, " +spd");
    if (mask & IN_WALK)     StrCat(buffer, maxlen, " +walk");
}

/**
 * @brief 初始化 Debug HUD 的 VScript 表（同 stmr2 逻辑）。
 * 无条件重建，确保 !restart 后 HUD 位置和 m_bChallengeModeActive 正确。
 * 发送到 entity 0 —— g_MapScript 仅在该作用域可用。
 */
public void STR_InitDebugHUD()
{
    SetVariantString("::g_STR_Dbg <- {Fields = {}}");
    AcceptEntityInput(0, "RunScriptCode");
    SetVariantString("::g_STR_Dbg.Fields.main <- {slot = g_MapScript.HUD_MID_BOX, dataval = \"\", flags = g_MapScript.HUD_FLAG_NOBG | g_MapScript.HUD_FLAG_ALIGN_LEFT}; HUDPlace(g_MapScript.HUD_MID_BOX, 0.43, 0.42, 0.5, 0.3);");
    AcceptEntityInput(0, "RunScriptCode");
    SetVariantString("NetProps.SetPropInt(self, \"m_bChallengeModeActive\", 1)");
    AcceptEntityInput(FindEntityByClassname(-1, "terror_gamerules"), "RunScriptCode");
}

/**
 * @brief 更新 Debug HUD 显示。
 * 使用 VScript HUD 系统（同 stmr2）在屏幕上持久显示调试信息。
 * 每 tick 调用，VScript 字段会自动保持显示。
 *
 * @param client  要为其更新 HUD 的客户端索引。
 */
public void STR_UpdateDebugDisplay(int client)
{
    if (!g_bDebugEnabled[client] || g_iDebugTargetMask[client] == 0)
    {
        // 清除 HUD（发送到 client，每玩家独立渲染）
        SetVariantString("if (\"g_STR_Dbg\" in getroottable() && \"main\" in g_STR_Dbg.Fields) { g_STR_Dbg.Fields.main.dataval = \"\"; HUDSetLayout(g_STR_Dbg); }");
        AcceptEntityInput(client, "RunScriptCode");
        return;
    }

    STR_InitDebugHUD();

    // 构建调试文本
    char debugBuf[1024];
    debugBuf[0] = '\0';

    for (int i = 1, printCounter = 1; i <= MaxClients && printCounter < 3; i++)
    {
        if (!(g_iDebugTargetMask[client] & (1 << i)))
            continue;
        if (!IsClientInGame(i))
            continue;

        printCounter++;

        float vel[3];
        GetEntPropVector(i, Prop_Data, "m_vecVelocity", vel);
        float velMag = GetVectorLength(vel);

        int flags = GetEntProp(i, Prop_Send, "m_fFlags");
        int buttons = GetClientButtons(i);

        char btnStr[128];
        Debug_ButtonsToString(buttons, btnStr, sizeof(btnStr));

        if (btnStr[0] != '\0')
        {
            // 去掉开头的空格
            int start = 0;
            while (btnStr[start] == ' ') start++;
            if (start > 0)
                strcopy(btnStr, sizeof(btnStr), btnStr[start]);
        }
        else
        {
            btnStr = "-";
        }

        // 在按键名前加上位码
        char btnWithCode[128];
        FormatEx(btnWithCode, sizeof(btnWithCode), "[%d] %s", buttons, btnStr);

        char frameInfo[32];
        if (Player_GetIsPlayingReplay(i))
        {
            int curFrame = Player_GetRewindFrame(i);
            int totalFrames = Player_GetRecordedFramesCount(i);
            FormatEx(frameInfo, sizeof(frameInfo), "%d/%d", curFrame, totalFrames);
        }
        else
        {
            FormatEx(frameInfo, sizeof(frameInfo), "-");
        }

        char title[64];
        FormatEx(title, sizeof(title), "[%N]", i);

        // 格式：每目标 1 行，固定宽度右对齐数值实现竖直对齐
        char titleBuf[24], frameBuf[12], flagsBuf[6], velBuf[8];
        FormatEx(titleBuf, sizeof(titleBuf), "%-10s", title);
        FormatEx(frameBuf, sizeof(frameBuf), "%5s", frameInfo);
        FormatEx(flagsBuf, sizeof(flagsBuf), "%4d", flags);
        FormatEx(velBuf, sizeof(velBuf), "%6.0f", velMag);

        char line[512];
        FormatEx(line, sizeof(line), "%s  帧:%s  F:%s  VEL:%s  %s\n",
            titleBuf, frameBuf, flagsBuf, velBuf, btnWithCode);

        StrCat(debugBuf, sizeof(debugBuf), line);
    }

    if (debugBuf[0] == '\0')
        return;

    // 转义特殊字符：双引号 → 单引号，换行 → \n 转义序列
    ReplaceString(debugBuf, sizeof(debugBuf), "\"", "'");
    ReplaceString(debugBuf, sizeof(debugBuf), "\n", "\\n");

    char sScript[1024];
    Format(sScript, sizeof(sScript), "g_STR_Dbg.Fields.main.dataval = \"%s\"", debugBuf);
    SetVariantString(sScript);
    AcceptEntityInput(client, "RunScriptCode");
    SetVariantString("HUDSetLayout(g_STR_Dbg)");
    AcceptEntityInput(client, "RunScriptCode");
}

