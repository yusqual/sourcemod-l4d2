//SourcePawn

/**
 * @brief Left 4 Dead 2 随机路线控制插件（基于 BSP Lump 0 实体 I/O 图谱分析）。
 *
 * 独立运行，不依赖 Speedrun TAS Tools（STR），同时向外部插件提供可选 Native 接口
 * （库名 "l4d2_route_control"），方便 STR 等插件在主菜单中按需集成入口。
 */

#pragma semicolon 1
#pragma newdecls required

#include <sourcemod>
#include <sdktools>
#include <sdkhooks>

// VScript 同步触发 ConVar 句柄
ConVar g_ConVar_Route_TriggerRoute;
ConVar g_ConVar_Route_TriggerRelay;
// 兼容旧版 STR VScript 的别名 ConVar 句柄
ConVar g_ConVar_STR_TriggerRoute;
ConVar g_ConVar_STR_TriggerRelay;

#include "route_control/RelayRoute.inc"

public Plugin myinfo =
{
    name        = "L4D2 Route Control",
    author      = "Yusqual",
    description = "基于 BSP 实体图谱分析的 L4D2 随机路线控制与开局固定插件",
    version     = "1.0.0",
    url         = ""
};

/**
 * @brief 向客户端聊天框或服务端控制台输出带前缀的提示消息。
 *
 * @param[in] client 客户端索引（0 表示服务端控制台）。
 * @param[in] format 格式化模板字符串。
 * @param[in] ...    可变格式化参数。
 */
void Route_PrintMessageToClient(int client, const char[] format, any ...)
{
    char buffer[256];
    VFormat(buffer, sizeof(buffer), format, 3);

    if (client == 0)
    {
        PrintToServer("[Route] %s", buffer);
    }
    else if (client > 0 && client <= MaxClients && IsClientInGame(client))
    {
        PrintToChat(client, "[Route] %s", buffer);
    }
}

/**
 * @brief 插件预加载回调：注册对外 Native 接口与插件库名，支持其他插件软依赖联动。
 *
 * @param[in]  myself 本插件句柄。
 * @param[in]  late   是否延迟加载。
 * @param[out] error  失败原因缓冲。
 * @param[in]  errMax 缓冲最大长度。
 * @return            APLRes_Success。
 */
public APLRes AskPluginLoad2(Handle myself, bool late, char[] error, int errMax)
{
    CreateNative("RouteControl_OpenMenu",   Native_RouteControl_OpenMenu);
    CreateNative("RouteControl_PinBranch",  Native_RouteControl_PinBranch);
    CreateNative("RouteControl_FireBranch", Native_RouteControl_FireBranch);
    CreateNative("RouteControl_OpenAll",    Native_RouteControl_OpenAll);
    CreateNative("RouteControl_Unpin",      Native_RouteControl_Unpin);

    RegPluginLibrary("l4d2_route_control");
    return APLRes_Success;
}

/**
 * @brief 插件启动入口：注册控制台命令与 VScript 同步触发 ConVar。
 */
public void OnPluginStart()
{
    // 主命令与兼容别名
    RegConsoleCmd("sm_route",      Cmd_Route_Main,  "打开随机路线控制菜单或通过参数控制/固定随机路线");
    RegConsoleCmd("sm_str_route",  Cmd_STR_Route,   "扫描、触发或开局固定当前地图随机路线（兼容别名）");
    RegConsoleCmd("sm_route_fire", Cmd_STR_Fire,    "向任意实体发送 Input（支持非网络化实体及末尾 * 通配符）");
    RegConsoleCmd("sm_str_fire",   Cmd_STR_Fire,    "向任意实体发送 Input（兼容别名）");

    // 推荐 ConVar（VScript 同步触发，自动归零）
    g_ConVar_Route_TriggerRoute = CreateConVar("route_trigger_route", "0",
        "VScript trigger: control map random route ('ctrl;branch', 'pin;ctrl;branch', 'fire;ctrl;branch', 'openall;ctrl', 'unpin[;ctrl]'). Auto-resets to 0.");
    g_ConVar_Route_TriggerRelay = CreateConVar("route_trigger_relay", "0",
        "VScript trigger: fire map logic_relay by targetname. Auto-resets to 0.");

    // 向后兼容旧版 STR VScript 触发 ConVar（自动归零）
    g_ConVar_STR_TriggerRoute = CreateConVar("str_trigger_route", "0",
        "Legacy VScript trigger alias for route_trigger_route. Auto-resets to 0.");
    g_ConVar_STR_TriggerRelay = CreateConVar("str_trigger_relay", "0",
        "Legacy VScript trigger alias for route_trigger_relay. Auto-resets to 0.");

    HookConVarChange(g_ConVar_Route_TriggerRoute, ConVarChanged_STR_TriggerRoute);
    HookConVarChange(g_ConVar_Route_TriggerRelay, ConVarChanged_STR_TriggerRelay);
    HookConVarChange(g_ConVar_STR_TriggerRoute,   ConVarChanged_STR_TriggerRoute);
    HookConVarChange(g_ConVar_STR_TriggerRelay,   ConVarChanged_STR_TriggerRelay);
}

/**
 * @brief 地图初始化阶段（实体创建前）预解析当前地图的随机路线图谱。
 *
 * @param[in] mapName 即将加载的地图名。
 */
public void OnMapInit(const char[] mapName)
{
    RelayRoute_OnMapInit(mapName);
}

/**
 * @brief 实体创建钩子：存在固定路线时拦截对应决策实体。
 *
 * @param[in] entity    实体索引或非网络化实体引用。
 * @param[in] classname 实体类名。
 */
public void OnEntityCreated(int entity, const char[] classname)
{
    RelayRoute_OnEntityCreated(entity, classname);
}

/**
 * @brief sm_route 主命令处理器：玩家无参调用时直接打开菜单，带参或服务端调用时转发命令行逻辑。
 *
 * @param[in] client 客户端索引（0 表示服务端控制台）。
 * @param[in] args   命令参数个数。
 * @return           Plugin_Handled。
 */
public Action Cmd_Route_Main(int client, int args)
{
    if (args == 0 && client > 0 && IsClientInGame(client))
    {
        STR_OpenRelayRouteMenu(client);
        return Plugin_Handled;
    }

    if (args == 1)
    {
        char arg1[32];
        GetCmdArg(1, arg1, sizeof(arg1));
        if (StrEqual(arg1, "list", false))
        {
            return Cmd_STR_Route(client, 0);
        }
    }

    return Cmd_STR_Route(client, args);
}

//=============================================================================
// 对外 Native 实现
//=============================================================================

/**
 * @brief Native 实现：为指定客户端打开随机路线控制菜单。
 *
 * @param[in] plugin    调用方插件句柄。
 * @param[in] numParams 参数个数。
 * @return              0。
 */
public int Native_RouteControl_OpenMenu(Handle plugin, int numParams)
{
    int client = GetNativeCell(1);
    if (client > 0 && client <= MaxClients && IsClientInGame(client))
    {
        STR_OpenRelayRouteMenu(client);
    }
    return 0;
}

/**
 * @brief Native 实现：固定指定控制器的目标分支（开局生效）。
 *
 * @param[in] plugin    调用方插件句柄。
 * @param[in] numParams 参数个数。
 * @return              true 表示固定成功，false 表示未找到目标。
 */
public int Native_RouteControl_PinBranch(Handle plugin, int numParams)
{
    char ctrlTok[64], branchTok[64];
    GetNativeString(1, ctrlTok, sizeof(ctrlTok));
    GetNativeString(2, branchTok, sizeof(branchTok));

    STR_Route_EnsureScanned();
    int cIdx = STR_Route_FindCtrl(ctrlTok);
    if (cIdx == -1)
    {
        return false;
    }
    int bIdx = STR_Route_FindBranch(cIdx, branchTok);
    if (bIdx == -1)
    {
        return false;
    }
    STR_Route_PinBranch(cIdx, bIdx);
    return true;
}

/**
 * @brief Native 实现：立即触发指定控制器的目标分支。
 *
 * @param[in] plugin    调用方插件句柄。
 * @param[in] numParams 参数个数。
 * @return              true 表示触发成功，false 表示未找到目标或触发失败。
 */
public int Native_RouteControl_FireBranch(Handle plugin, int numParams)
{
    char ctrlTok[64], branchTok[64];
    GetNativeString(1, ctrlTok, sizeof(ctrlTok));
    GetNativeString(2, branchTok, sizeof(branchTok));

    STR_Route_EnsureScanned();
    int cIdx = STR_Route_FindCtrl(ctrlTok);
    if (cIdx == -1)
    {
        return false;
    }
    int bIdx = STR_Route_FindBranch(cIdx, branchTok);
    if (bIdx == -1)
    {
        return false;
    }
    return STR_Route_FireBranchNow(cIdx, bIdx);
}

/**
 * @brief Native 实现：清除指定控制器下全部模板阻挡实体。
 *
 * @param[in] plugin    调用方插件句柄。
 * @param[in] numParams 参数个数。
 * @return              移除的实体数量；未找到控制器时返回 -1。
 */
public int Native_RouteControl_OpenAll(Handle plugin, int numParams)
{
    char ctrlTok[64];
    GetNativeString(1, ctrlTok, sizeof(ctrlTok));

    STR_Route_EnsureScanned();
    int cIdx = STR_Route_FindCtrl(ctrlTok);
    if (cIdx == -1)
    {
        return -1;
    }
    return STR_Route_CleanupTemplates(cIdx);
}

/**
 * @brief Native 实现：解除指定控制器或全部控制器的路线固定状态。
 *
 * @param[in] plugin    调用方插件句柄。
 * @param[in] numParams 参数个数。
 * @return              0。
 */
public int Native_RouteControl_Unpin(Handle plugin, int numParams)
{
    char ctrlTok[64];
    GetNativeString(1, ctrlTok, sizeof(ctrlTok));

    STR_Route_EnsureScanned();
    if (ctrlTok[0] == '\0')
    {
        STR_Route_UnpinAll();
    }
    else
    {
        int cIdx = STR_Route_FindCtrl(ctrlTok);
        if (cIdx != -1)
        {
            STR_Route_PinBranch(cIdx, -1);
        }
    }
    return 0;
}
