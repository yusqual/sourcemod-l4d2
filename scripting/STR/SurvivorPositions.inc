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

#define SURVIVOR_POS_FIRST_DELAY   1.0    ///< OnMapStart 后首次输出的延迟（秒）
#define SURVIVOR_POS_RETRY_DELAY   1.0    ///< 生还者尚未生成时的重试间隔（秒）
#define SURVIVOR_POS_RETRY_MAX     10     ///< 最大重试次数，超过后放弃输出

int g_iSurvivorPosRetries;                    ///< 当前地图的重试计数
bool g_bSurvivorPosAnnounced;                 ///< 是否已输出过（避免重复输出）

/**
 * @brief 地图开始时调用，安排延迟输出生还者坐标。
 *
 * @note 须在主文件 OnMapStart() 中调用。
 */
public void SurvivorPositions_OnMapStart()
{
    g_iSurvivorPosRetries = 0;
    g_bSurvivorPosAnnounced = false;
    CreateTimer(SURVIVOR_POS_FIRST_DELAY, Timer_PrintSurvivorPositions);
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
 * @brief 读取本局生还者队伍应有人数（survivor_limit），作为名单集齐的判定目标。
 *
 * @return 生还者队伍人数上限（至少 1）
 */
public int SurvivorPositions_GetTargetCount()
{
    ConVar cv = FindConVar("survivor_limit");
    int limit = (cv != null) ? cv.IntValue : 4;
    return (limit < 1) ? 1 : limit;
}

/**
 * @brief 延迟输出回调：等生还者名单集齐（达到 survivor_limit）后一次性输出。
 *
 * 监听服务器换图时真人客户端重连快，而过渡还原的生还者（fakeclient 过关后
 * 重建为 Bot）生成较慢，不能以"已有一人生还者"为完成条件，否则会漏掉
 * 后到的 Bot。重试次数耗尽仍不齐时，打印当前已有名单兜底。
 *
 * @param timer 定时器句柄
 * @return Plugin_Continue
 */
public Action Timer_PrintSurvivorPositions(Handle timer)
{
    if (g_bSurvivorPosAnnounced)
        return Plugin_Stop;

    g_iSurvivorPosRetries++;

    int count = SurvivorPositions_CountSurvivors();
    if (count < SurvivorPositions_GetTargetCount() && g_iSurvivorPosRetries < SURVIVOR_POS_RETRY_MAX)
    {
        // 名单尚未集齐（Bot 生成中），稍后重试
        CreateTimer(SURVIVOR_POS_RETRY_DELAY, Timer_PrintSurvivorPositions);
        return Plugin_Stop;
    }

    g_bSurvivorPosAnnounced = true;
    SurvivorPositions_Print();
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
