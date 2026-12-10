#if defined SURVIVOR_POSITIONS_INCLUDED
#endinput
#endif
#define SURVIVOR_POSITIONS_INCLUDED

/**
 * @file STR/SurvivorPositions.inc
 * @brief 地图加载完成后输出所有生还者的坐标到控制台。
 *
 * 用途：章节过渡后记录生还者出生位置，配合过渡偏移量（l4d2_transition_offset）
 * 进行路线规划、坐标换算与物资放置参考。
 */

// 输出延迟/重试参数已改为 ConVar（str_survivorpos_first_delay / str_survivorpos_retry_delay /
// str_survivorpos_retry_max），句柄在主文件声明，可在 .cfg 中配置或游戏内修改。

int g_iSurvivorPosRetries;                    ///< 当前地图的重试计数
bool g_bSurvivorPosAnnounced;                 ///< 是否已输出过（避免重复输出）
int g_iSurvivorPosExpected;                   ///< 上次过关时的生还者名单人数，0 表示未知

/**
 * @brief 地图开始时调用，安排延迟输出生还者坐标。
 *
 * @note 须在主文件 OnMapStart() 中调用。
 */
public void SurvivorPositions_OnMapStart()
{
    g_iSurvivorPosRetries = 0;
    g_bSurvivorPosAnnounced = false;
    CreateTimer(GetConVarFloat(g_ConVar_SurvivorPosFirstDelay), Timer_PrintSurvivorPositions);
}

/**
 * @brief 统计当前已 InGame 的生还者（真人 + Bot）数量，不做任何输出。
 *
 * @return 生还者客户端数量
 */
public int SurvivorPositions_CountSurvivors()
{
    int count = 0;
    for (int i = 1; i <= MaxClients; i++)
    {
        if (IsClientInGame(i) && GetClientTeam(i) == L4D2_TEAM_SURVIVOR)
            count++;
    }
    return count;
}

/**
 * @brief 过关瞬间（map_transition）记录生还者名单人数，供下一张地图等待名单集齐。
 *
 * @note 须在主文件 map_transition 事件处理中调用。
 */
public void SurvivorPositions_OnMapTransition()
{
    g_iSurvivorPosExpected = SurvivorPositions_CountSurvivors();
}

/**
 * @brief 延迟输出回调：等生还者名单达到目标人数后一次性输出。
 *
 * 监听服务器换图时真人客户端重连快，而过渡还原的生还者（fakeclient 过关后
 * 重建为 Bot）生成较慢，不能以"已有一人生还者"为完成条件，否则会漏掉
 * 后到的 Bot。目标人数优先取过关时记录的名单人数（有几人等几人，不会
 * 因配置人数少于 survivor_limit 而空等）；无记录时（服务器开局第一张图）
 * 退回"等到第一个生还者"——第一张图的 Bot 生成时序较快，实测可正常输出。
 * 重试次数耗尽仍不齐时，打印当前已有名单兜底。
 *
 * @param timer 定时器句柄
 * @return Plugin_Continue
 */
public Action Timer_PrintSurvivorPositions(Handle timer)
{
    if (g_bSurvivorPosAnnounced)
        return Plugin_Stop;

    g_iSurvivorPosRetries++;

    int target = (g_iSurvivorPosExpected > 0) ? g_iSurvivorPosExpected : 1;
    if (SurvivorPositions_CountSurvivors() < target && g_iSurvivorPosRetries < GetConVarInt(g_ConVar_SurvivorPosRetryMax))
    {
        // 名单尚未集齐（Bot 生成中），稍后重试
        CreateTimer(GetConVarFloat(g_ConVar_SurvivorPosRetryDelay), Timer_PrintSurvivorPositions);
        return Plugin_Stop;
    }

    int count = SurvivorPositions_Print();
    if (count >= target)
    {
        g_bSurvivorPosAnnounced = true;
    }
    else
    {
        // 无入, 稍后重试
        CreateTimer(GetConVarFloat(g_ConVar_SurvivorPosRetryDelay), Timer_PrintSurvivorPositions);
    }
    return Plugin_Stop;
}

/**
 * @brief 遍历所有客户端，输出所有生还者（真人 + Bot）的坐标与朝向。
 *
 * @return 输出的生还者数量
 */
public int SurvivorPositions_Print()
{
    char mapname[PLATFORM_MAX_PATH];
    GetCurrentMap(mapname, sizeof(mapname));

    int count = 0;
    char name[MAX_NAME_LENGTH];
    float pos[3], ang[3];

    for (int i = 1; i <= MaxClients; i++)
    {
        if (!IsClientInGame(i) || GetClientTeam(i) != L4D2_TEAM_SURVIVOR)
            continue;

        GetClientName(i, name, sizeof(name));
        GetClientAbsOrigin(i, pos);
        GetClientAbsAngles(i, ang);

        PrintToServer("[STR] %s | %s | pos %.3f %.3f %.3f | ang %.2f %.2f %.2f",
            mapname, name, pos[0], pos[1], pos[2], ang[0], ang[1], ang[2]);
        count++;
    }

    if (count == 0)
        PrintToServer("[STR] %s | 当前没有生还者（可能尚未生成）", mapname);

    return count;
}

/**
 * @brief 手动输出一次生还者坐标（任意时刻可调用）。
 *
 * @param client 命令发起者
 * @param args   参数数量
 * @return Plugin_Handled
 */
public Action Cmd_PrintSpawn(int client, int args)
{
    SurvivorPositions_Print();
    return Plugin_Handled;
}
