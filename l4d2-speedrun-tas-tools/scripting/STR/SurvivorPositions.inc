#if defined SURVIVOR_POSITIONS_INCLUDED
    #endinput
#endif
#define SURVIVOR_POSITIONS_INCLUDED

/**
 * @file STR/SurvivorPositions.inc
 * @brief 地图加载完成后输出所有生还者的坐标与朝向到服务器控制台。
 *
 * 用途：章节过渡后记录生还者出生位置，配合过渡偏移量（l4d2_transition_offset）
 * 进行路线规划、坐标换算与物资放置参考。
 */

int g_iSurvivorPosRetries;       ///< 当前地图的重试计数
bool g_bSurvivorPosAnnounced;    ///< 是否已完成输出（避免重复输出）
int g_iSurvivorPosExpected;      ///< 上次过关时的生还者名单人数，0 表示未知

/**
 * @brief 地图开始时调用，复位重试状态并安排延迟输出生还者出生坐标。
 *
 * @note 须在主文件 OnMapStart() 中调用。
 */
public void SurvivorPositions_OnMapStart()
{
    g_iSurvivorPosRetries = 0;
    g_bSurvivorPosAnnounced = false;
    CreateTimer(g_ConVar_SurvivorPosFirstDelay.FloatValue, Timer_PrintSurvivorPositions);
}

/**
 * @brief 统计当前已进入游戏的生还者（真人 + Bot）数量。
 *
 * @return 当前在场生还者客户端数量。
 */
public int SurvivorPositions_CountSurvivors()
{
    int count = 0;
    for (int i = 1; i <= MaxClients; i++)
    {
        if (IsClientInGame(i) && GetClientTeam(i) == L4D2_TEAM_SURVIVOR)
        {
            count++;
        }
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
 * @brief 延迟输出定时器回调：待生还者名单集齐或重试耗尽后输出坐标。
 *
 * @param[in] timer  定时器句柄。
 * @return           始终返回 Plugin_Stop（需要重试时重新创建单次定时器）。
 */
public Action Timer_PrintSurvivorPositions(Handle timer)
{
    if (g_bSurvivorPosAnnounced)
    {
        return Plugin_Stop;
    }

    g_iSurvivorPosRetries++;

    int target = (g_iSurvivorPosExpected > 0) ? g_iSurvivorPosExpected : 1;
    if (SurvivorPositions_CountSurvivors() < target && g_iSurvivorPosRetries < g_ConVar_SurvivorPosRetryMax.IntValue)
    {
        CreateTimer(g_ConVar_SurvivorPosRetryDelay.FloatValue, Timer_PrintSurvivorPositions);
        return Plugin_Stop;
    }

    int count = SurvivorPositions_Print();
    if (count >= target)
    {
        g_bSurvivorPosAnnounced = true;
    }
    else if (g_iSurvivorPosRetries < g_ConVar_SurvivorPosRetryMax.IntValue)
    {
        CreateTimer(g_ConVar_SurvivorPosRetryDelay.FloatValue, Timer_PrintSurvivorPositions);
    }
    return Plugin_Stop;
}

/**
 * @brief 遍历所有客户端，向服务器控制台输出全部生还者（真人 + Bot）的坐标与朝向。
 *
 * @return 实际输出的生还者数量。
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
        {
            continue;
        }

        GetClientName(i, name, sizeof(name));
        GetClientAbsOrigin(i, pos);
        GetClientAbsAngles(i, ang);

        PrintToServer("[STR] %s | %s | pos %.3f %.3f %.3f | ang %.2f %.2f %.2f",
            mapname, name, pos[0], pos[1], pos[2], ang[0], ang[1], ang[2]);
        count++;
    }

    if (count == 0)
    {
        PrintToServer("[STR] %s | 当前没有生还者（可能尚未生成）", mapname);
    }

    return count;
}

/**
 * @brief sm_printspawn 命令处理器：手动输出一次全部生还者坐标与朝向。
 *
 * @param[in] client  命令发起者客户端索引。
 * @param[in] args    命令参数数量。
 * @return            始终返回 Plugin_Handled。
 */
public Action Cmd_PrintSpawn(int client, int args)
{
    SurvivorPositions_Print();
    return Plugin_Handled;
}
