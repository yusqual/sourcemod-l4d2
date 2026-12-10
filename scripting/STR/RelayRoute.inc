#if defined RELAYROUTE_INCLUDED
#endinput
#endif
#define RELAYROUTE_INCLUDED

/*
    随机路线控制模块（BSP 实体图谱分析 + 运行时触发 + 开局固定）
    - 直接通过 Valve 文件系统（use_valve_fs=true，兼容官图/DLC/第三方 VPK）解析当前地图 BSP Lump 0 实体块
    - 基于实体 I/O 依赖图精准识别真正控制随机路线的决策实体（logic_case / logic_compare / logic_versus_random / logic_branch），
      要求：由 logic_director_query(OutAnger) 或 PickRandom/PickRandomShuffle/TestRandomChance 驱动，
      且其分支输出在多跳内触达导航阻挡（func_nav_blocker / func_nav_connection_blocker / func_nav_attribute_region）
      或门体控制（prop_door_rotating / func_door / func_door_rotating）
    - 自动过滤非路线实体（警报车、音效、颜色、天花板碎片、物资箱等）
    - 支持三种操作模式：
      1) 立即触发 + 开局固定（默认）：清理同组 point_template 残留阻挡后立即应用目标分支，同时锁定该路线以便重开生效
      2) 仅开局固定：通过 OnEntityCreated/SpawnPost 拦截 logic_director_query 愤怒值映射或替换 PickRandom 决策实体，
         在地图自身 logic_auto.OnMapSpawn 触发前 100% 确定性地走目标分支
      3) 仅立即触发：仅在当前局触发该分支
    - 保留查看全部 logic_relay 调试子菜单、通用实体输入命令 sm_str_fire、以及兼容 VScript ConVar 触发接口
*/

#define STR_ROUTE_MAX_CTRL      32
#define STR_ROUTE_MAX_BRANCHES  16
#define STR_ROUTE_MAX_LDQS      8
#define STR_ROUTE_NAME_LEN      64
#define STR_ROUTE_LABEL_LEN     96
#define STR_ROUTE_ACTION_LEN    192
#define STR_ROUTE_PAGE_SIZE     7
#define STR_ROUTE_INVALID_ANGER -999999

#define STR_RELAY_MAX           128
#define STR_RELAY_NAME_LEN      64

enum RouteCtrlType
{
    ROUTE_CTRL_CASE = 0,          // logic_case
    ROUTE_CTRL_COMPARE,           // logic_compare
    ROUTE_CTRL_VERSUS_RANDOM,     // logic_versus_random
    ROUTE_CTRL_BRANCH             // logic_branch
};

enum RouteDriverType
{
    ROUTE_DRIVER_LDQ = 0,         // 由 logic_director_query (OutAnger) 驱动
    ROUTE_DRIVER_RANDOM           // 由 PickRandom / PickRandomShuffle / TestRandomChance 驱动
};

enum RouteClickMode
{
    ROUTE_MODE_FIRE_AND_PIN = 0,  // 立即触发 + 开局固定（默认）
    ROUTE_MODE_PIN_ONLY,          // 仅开局固定（重开生效）
    ROUTE_MODE_FIRE_ONLY          // 仅立即触发
};

// BSP 解析阶段的临时实体结构（使用扁平 ArrayList + 链表索引，全程仅占用极少临时句柄）
enum struct BspEntity
{
    char classname[48];
    char targetname[STR_ROUTE_NAME_LEN];
    char targetnameLower[STR_ROUTE_NAME_LEN];
    float initVal;
    float cmpVal;
    int outStart;
    int outCount;
    int caseStart;
    int caseCount;
    int tplStart;
    int tplCount;
    int nextSameName;
    bool isNavTarget;
    bool isDoorTarget;
    bool isDrivenLdq;
    bool isDrivenRandom;
}

// BSP 解析阶段的临时输出项
enum struct BspOutput
{
    char outKey[32];
    char target[STR_ROUTE_NAME_LEN];
    char input[48];
    char param[96];
    float delay;
    int timesToFire;
    char rawAction[STR_ROUTE_ACTION_LEN];
}

// BSP 解析阶段的临时 Case 键值项
enum struct BspCaseVal
{
    char key[16];
    char val[32];
}

//=============================================================================
// 全局状态与缓存
//=============================================================================

char g_sRouteCachedMap[64];
bool g_bRouteScanned = false;
bool g_bRouteHasAnyPin = false;
bool g_bSpawningPinnedCase = false;

int g_iRouteCtrlCount = 0;
char g_sRouteCtrlName[STR_ROUTE_MAX_CTRL][STR_ROUTE_NAME_LEN];
RouteCtrlType g_eRouteCtrlType[STR_ROUTE_MAX_CTRL];
RouteDriverType g_eRouteCtrlDriver[STR_ROUTE_MAX_CTRL];
int g_iRouteCtrlLdqCount[STR_ROUTE_MAX_CTRL];
char g_sRouteCtrlLdqNames[STR_ROUTE_MAX_CTRL][STR_ROUTE_MAX_LDQS][STR_ROUTE_NAME_LEN];
char g_sRouteCtrlLdqInput[STR_ROUTE_MAX_CTRL][32];
float g_fRouteCtrlCmpInit[STR_ROUTE_MAX_CTRL];
float g_fRouteCtrlCmpTarget[STR_ROUTE_MAX_CTRL];
int g_iRouteCtrlBranchCount[STR_ROUTE_MAX_CTRL];
int g_iRouteCtrlPinned[STR_ROUTE_MAX_CTRL];
ArrayList g_hRouteCtrlAllTemplateTargets[STR_ROUTE_MAX_CTRL];

char g_sRouteBranchOut[STR_ROUTE_MAX_CTRL][STR_ROUTE_MAX_BRANCHES][24];
char g_sRouteBranchCaseVal[STR_ROUTE_MAX_CTRL][STR_ROUTE_MAX_BRANCHES][32];
int g_iRouteBranchAngerVal[STR_ROUTE_MAX_CTRL][STR_ROUTE_MAX_BRANCHES];
char g_sRouteBranchLabel[STR_ROUTE_MAX_CTRL][STR_ROUTE_MAX_BRANCHES][STR_ROUTE_LABEL_LEN];
bool g_bRouteBranchHasOnce[STR_ROUTE_MAX_CTRL][STR_ROUTE_MAX_BRANCHES];
ArrayList g_hRouteBranchActions[STR_ROUTE_MAX_CTRL][STR_ROUTE_MAX_BRANCHES];

// 客户端菜单状态
RouteClickMode g_eRouteClickMode[MAXPLAYERS + 1];
int g_iRouteMenuCtrl[MAXPLAYERS + 1];

// 调试用：全部 logic_relay 列表缓存
char g_sRelayNames[STR_RELAY_MAX][STR_RELAY_NAME_LEN];
int g_iRelayCount = 0;

//=============================================================================
// 基础字符串与实体工具
//=============================================================================

/**
 * @brief 将字符串原地转换为小写。
 *
 * @param[in,out] str 待转换的字符串缓冲。
 */
void STR_Route_ToLower(char[] str)
{
    int len = strlen(str);
    for (int i = 0; i < len; i++)
    {
        str[i] = CharToLower(str[i]);
    }
}

/**
 * @brief 按 Source 引擎目标名规则匹配两个实体名（忽略大小写，支持末尾 '*' 通配符）。
 *
 * @param[in] entityName    实际实体的 targetname。
 * @param[in] pattern       匹配模式（精确名称或末尾带 '*' 的前缀）。
 * @return                  true 表示匹配成功，false 表示不匹配。
 */
bool STR_Route_MatchTargetName(const char[] entityName, const char[] pattern)
{
    if (entityName[0] == '\0' || pattern[0] == '\0')
        return false;

    int patLen = strlen(pattern);
    if (pattern[patLen - 1] == '*')
    {
        if (patLen == 1)
            return true;
        return strncmp(entityName, pattern, patLen - 1, false) == 0;
    }
    return StrEqual(entityName, pattern, false);
}

/**
 * @brief 解析单条 BSP 实体键值行，提取 key 与 value。
 *
 * @param[in]  line     原始行文本（格式如 "key" "value"）。
 * @param[out] key      提取出的键名缓冲。
 * @param[in]  keyMax   键名缓冲最大长度。
 * @param[out] val      提取出的值缓冲。
 * @param[in]  valMax   值缓冲最大长度。
 * @return              true 表示成功解析出一对键值，false 表示非键值行。
 */
bool STR_Route_ParseKeyValueLine(const char[] line, char[] key, int keyMax, char[] val, int valMax)
{
    int len = strlen(line);
    int q1 = -1, q2 = -1, q3 = -1, q4 = -1;

    for (int i = 0; i < len; i++)
    {
        if (line[i] == '"')
        {
            if (q1 == -1)      q1 = i;
            else if (q2 == -1) q2 = i;
            else if (q3 == -1) q3 = i;
            else
            {
                q4 = i;
                break;
            }
        }
    }

    if (q1 == -1 || q2 == -1 || q3 == -1 || q4 == -1)
        return false;

    int kLen = q2 - q1 - 1;
    if (kLen >= keyMax) kLen = keyMax - 1;
    if (kLen > 0)
        strcopy(key, kLen + 1, line[q1 + 1]);
    else
        key[0] = '\0';

    int vLen = q4 - q3 - 1;
    if (vLen >= valMax) vLen = valMax - 1;
    if (vLen > 0)
        strcopy(val, vLen + 1, line[q3 + 1]);
    else
        val[0] = '\0';

    return true;
}

/**
 * @brief 解析 BSP 实体输出值字符串为 BspOutput 结构。
 * 兼容 L4D2 VBSP 的 ESC(0x1B) 分隔符与传统逗号 ',' 分隔符。
 *
 * @param[in]  outKey   输出事件名（如 OnCase01、OutAnger、OnTrigger）。
 * @param[in]  rawVal   原始输出值字符串。
 * @param[out] out      解析结果结构体。
 * @return              true 表示至少包含目标名和输入名，false 表示格式无效。
 */
bool STR_Route_ParseOutputVal(const char[] outKey, const char[] rawVal, BspOutput out)
{
    char norm[STR_ROUTE_ACTION_LEN];
    strcopy(norm, sizeof(norm), rawVal);

    int len = strlen(norm);
    for (int i = 0; i < len; i++)
    {
        if (norm[i] == 0x1B)
            norm[i] = ',';
    }

    char parts[5][96];
    int count = ExplodeString(norm, ",", parts, 5, sizeof(parts[]));
    if (count < 2 || parts[0][0] == '\0' || parts[1][0] == '\0')
        return false;

    strcopy(out.outKey, sizeof(out.outKey), outKey);
    strcopy(out.target, sizeof(out.target), parts[0]);
    strcopy(out.input, sizeof(out.input), parts[1]);
    if (count >= 3) strcopy(out.param, sizeof(out.param), parts[2]);
    else out.param[0] = '\0';

    out.delay = (count >= 4 && parts[3][0] != '\0') ? StringToFloat(parts[3]) : 0.0;
    out.timesToFire = (count >= 5 && parts[4][0] != '\0') ? StringToInt(parts[4]) : -1;
    strcopy(out.rawAction, sizeof(out.rawAction), norm);
    return true;
}

/**
 * @brief 判断指定类名是否为导航阻挡/区域类实体（随机路线的核心特征目标）。
 *
 * @param[in] classname 实体类名。
 * @return              true 表示是导航阻挡/导航区域实体，false 表示不是。
 */
bool STR_Route_IsNavTargetClass(const char[] classname)
{
    return StrEqual(classname, "func_nav_blocker", false)
        || StrEqual(classname, "func_nav_connection_blocker", false)
        || StrEqual(classname, "func_nav_attribute_region", false);
}

/**
 * @brief 判断指定类名是否为门体类实体。
 *
 * @param[in] classname 实体类名。
 * @return              true 表示是门体实体，false 表示不是。
 */
bool STR_Route_IsDoorTargetClass(const char[] classname)
{
    return StrEqual(classname, "prop_door_rotating", false)
        || StrEqual(classname, "func_door", false)
        || StrEqual(classname, "func_door_rotating", false);
}

/**
 * @brief 判断输入名是否属于导航阻挡或路线开关操作。
 *
 * @param[in] input 输入名。
 * @return          true 表示属于路线阻挡/开关输入，false 表示不是。
 */
bool STR_Route_IsRouteActionInput(const char[] input)
{
    return StrEqual(input, "BlockNav", false)
        || StrEqual(input, "UnblockNav", false)
        || StrEqual(input, "Enable", false)
        || StrEqual(input, "Disable", false)
        || StrEqual(input, "Kill", false)
        || StrEqual(input, "Lock", false)
        || StrEqual(input, "Unlock", false)
        || StrEqual(input, "Open", false)
        || StrEqual(input, "Close", false)
        || StrEqual(input, "ForceSpawn", false);
}

/**
 * @brief 判断输入名是否为随机抽取类输入。
 *
 * @param[in] input 输入名。
 * @return          true 表示是随机抽取输入，false 表示不是。
 */
bool STR_Route_IsRandomInput(const char[] input)
{
    return StrEqual(input, "PickRandom", false)
        || StrEqual(input, "PickRandomShuffle", false)
        || StrEqual(input, "PickRandomCases", false)
        || StrEqual(input, "TestRandomChance", false);
}

/**
 * @brief 判断实体类名是否需要记录其 I/O 输出（用于构建依赖图）。
 *
 * @param[in] classname 实体类名。
 * @return              true 表示该类实体的输出需要纳入图谱分析，false 表示可忽略。
 */
bool STR_Route_ShouldRecordOutputs(const char[] classname)
{
    return StrEqual(classname, "logic_director_query", false)
        || StrEqual(classname, "logic_case", false)
        || StrEqual(classname, "logic_compare", false)
        || StrEqual(classname, "logic_versus_random", false)
        || StrEqual(classname, "logic_branch", false)
        || StrEqual(classname, "logic_relay", false)
        || StrEqual(classname, "logic_auto", false)
        || StrEqual(classname, "info_gamemode", false)
        || StrEqual(classname, "info_director", false)
        || StrEqual(classname, "point_template", false)
        || StrEqual(classname, "trigger_once", false)
        || StrEqual(classname, "trigger_multiple", false)
        || StrEqual(classname, "func_button", false);
}

/**
 * @brief 获取分支输出名的规范排序权重，使菜单中的分支按逻辑顺序排列。
 *
 * @param[in] type   控制器类型。
 * @param[in] outKey 输出事件名（如 OnCase01、OnLessThan 等）。
 * @return           非负整数表示规范排序序号，-1 表示非该控制器的分支输出。
 */
int STR_Route_GetBranchSortOrder(RouteCtrlType type, const char[] outKey)
{
    if (type == ROUTE_CTRL_CASE)
    {
        if (strncmp(outKey, "OnCase", 6, false) == 0)
        {
            int num = StringToInt(outKey[6]);
            if (num >= 1 && num <= 16)
                return num;
        }
        else if (StrEqual(outKey, "OnDefault", false))
        {
            return 17;
        }
        return -1;
    }
    else if (type == ROUTE_CTRL_COMPARE)
    {
        if (StrEqual(outKey, "OnLessThan", false))    return 1;
        if (StrEqual(outKey, "OnEqualTo", false))     return 2;
        if (StrEqual(outKey, "OnGreaterThan", false)) return 3;
        return -1;
    }
    else if (type == ROUTE_CTRL_VERSUS_RANDOM)
    {
        if (strncmp(outKey, "OnRandom", 8, false) == 0)
        {
            int num = StringToInt(outKey[8]);
            if (num >= 1 && num <= 16)
                return num;
        }
        return -1;
    }
    else if (type == ROUTE_CTRL_BRANCH)
    {
        if (StrEqual(outKey, "OnTrue", false))  return 1;
        if (StrEqual(outKey, "OnFalse", false)) return 2;
        return -1;
    }
    return -1;
}

/**
 * @brief 将字符串数组（无重复）追加一个元素。
 *
 * @param[in,out] list  目标 ArrayList（存储字符串）。
 * @param[in]     value 要添加的字符串。
 * @return              true 表示新添加成功，false 表示已存在或为空。
 */
bool STR_Route_AddUniqueString(ArrayList list, const char[] value)
{
    if (list == null || value[0] == '\0')
        return false;

    char existing[STR_ROUTE_NAME_LEN];
    int len = list.Length;
    for (int i = 0; i < len; i++)
    {
        list.GetString(i, existing, sizeof(existing));
        if (StrEqual(existing, value, false))
            return false;
    }
    list.PushString(value);
    return true;
}

//=============================================================================
// 缓存清理与状态管理
//=============================================================================

/**
 * @brief 刷新全局是否存在固定路线的标记，用于在无固定路线时跳过实体创建钩子开销。
 */
void STR_Route_RefreshPinFlag()
{
    g_bRouteHasAnyPin = false;
    for (int i = 0; i < g_iRouteCtrlCount; i++)
    {
        if (g_iRouteCtrlPinned[i] >= 0)
        {
            g_bRouteHasAnyPin = true;
            return;
        }
    }
}

/**
 * @brief 清空当前地图缓存的随机路线图谱与动态句柄。
 * 释放所有分支动作列表和模板实体目标列表，避免句柄泄漏。
 */
void STR_Route_ClearCache()
{
    for (int c = 0; c < STR_ROUTE_MAX_CTRL; c++)
    {
        delete g_hRouteCtrlAllTemplateTargets[c];
        g_iRouteCtrlLdqCount[c] = 0;
        g_iRouteCtrlBranchCount[c] = 0;
        g_iRouteCtrlPinned[c] = -1;
        g_sRouteCtrlName[c][0] = '\0';
        g_sRouteCtrlLdqInput[c][0] = '\0';

        for (int b = 0; b < STR_ROUTE_MAX_BRANCHES; b++)
        {
            delete g_hRouteBranchActions[c][b];
            g_sRouteBranchOut[c][b][0] = '\0';
            g_sRouteBranchCaseVal[c][b][0] = '\0';
            g_iRouteBranchAngerVal[c][b] = STR_ROUTE_INVALID_ANGER;
            g_sRouteBranchLabel[c][b][0] = '\0';
            g_bRouteBranchHasOnce[c][b] = false;
        }
    }
    g_iRouteCtrlCount = 0;
    g_bRouteScanned = false;
    g_bRouteHasAnyPin = false;
    g_sRouteCachedMap[0] = '\0';
}

//=============================================================================
// BSP Lump 0 解析与随机路线图谱分析
//=============================================================================

/**
 * @brief 在 BSP 解析表中按目标名（支持末尾 '*' 通配符）收集所有匹配实体的索引。
 *
 * @param[in]  ents          已解析的实体数组。
 * @param[in]  nameMap       targetnameLower -> 链表头索引映射。
 * @param[in]  uniqueHeads   所有唯一 targetname 的链表头索引列表（用于通配符前缀扫描）。
 * @param[in]  targetPattern 目标名（精确匹配或末尾带 '*'）。
 * @param[out] outIndices    输出匹配的实体索引列表（函数内部会先清空）。
 */
void STR_Route_BspFindTargets(ArrayList ents, StringMap nameMap, ArrayList uniqueHeads,
                              const char[] targetPattern, ArrayList outIndices)
{
    outIndices.Clear();
    if (targetPattern[0] == '\0' || targetPattern[0] == '!')
        return;

    char patLower[STR_ROUTE_NAME_LEN];
    strcopy(patLower, sizeof(patLower), targetPattern);
    STR_Route_ToLower(patLower);

    int patLen = strlen(patLower);
    BspEntity ent;

    if (patLower[patLen - 1] == '*')
    {
        int prefixLen = patLen - 1;
        int uCount = uniqueHeads.Length;
        for (int i = 0; i < uCount; i++)
        {
            int headIdx = uniqueHeads.Get(i);
            ents.GetArray(headIdx, ent, sizeof(ent));
            if (prefixLen == 0 || strncmp(ent.targetnameLower, patLower, prefixLen) == 0)
            {
                int cur = headIdx;
                while (cur != -1)
                {
                    outIndices.Push(cur);
                    ents.GetArray(cur, ent, sizeof(ent));
                    cur = ent.nextSameName;
                }
            }
        }
    }
    else
    {
        int headIdx = -1;
        if (nameMap.GetValue(patLower, headIdx))
        {
            int cur = headIdx;
            while (cur != -1)
            {
                outIndices.Push(cur);
                ents.GetArray(cur, ent, sizeof(ent));
                cur = ent.nextSameName;
            }
        }
    }
}

/**
 * @brief 递归追踪某个实体在 BSP I/O 图中是否能触达导航阻挡或门体目标。
 * 同时收集路径上所有 point_template 的模板实体名，供后续切路线时清理残留阻挡使用。
 *
 * @param[in]     ents          已解析的实体数组。
 * @param[in]     allOutputs    全局输出数组。
 * @param[in]     allTemplates  全局 point_template 成员名数组。
 * @param[in]     nameMap       targetnameLower 映射表。
 * @param[in]     uniqueHeads   唯一目标名链表头列表。
 * @param[in]     entIdx        当前探索的实体索引。
 * @param[in]     depth         当前递归深度（最大 4 跳）。
 * @param[in]     viaUserOut    若由 FireUser1~4 进入，指定只跟进对应的 OnUser1~4 输出，否则为空串。
 * @param[in,out] hitRoute      是否已触达导航阻挡或门体目标。
 * @param[in,out] tplTargets    收集到的 point_template 模板实体名列表（可为 null）。
 */
void STR_Route_TraceEntityDFS(ArrayList ents, ArrayList allOutputs, ArrayList allTemplates,
                              StringMap nameMap, ArrayList uniqueHeads,
                              int entIdx, int depth, const char[] viaUserOut,
                              bool &hitRoute, ArrayList tplTargets)
{
    if (depth > 4)
        return;

    BspEntity ent;
    ents.GetArray(entIdx, ent, sizeof(ent));

    // point_template：检查其 Template01~16 成员及 OnEntitySpawned 输出
    if (StrEqual(ent.classname, "point_template", false))
    {
        ArrayList matched = new ArrayList();
        char tplName[STR_ROUTE_NAME_LEN];
        BspEntity tEnt;

        for (int i = 0; i < ent.tplCount; i++)
        {
            allTemplates.GetString(ent.tplStart + i, tplName, sizeof(tplName));
            if (tplTargets != null)
            {
                STR_Route_AddUniqueString(tplTargets, tplName);
            }
            STR_Route_BspFindTargets(ents, nameMap, uniqueHeads, tplName, matched);
            for (int m = 0; m < matched.Length; m++)
            {
                ents.GetArray(matched.Get(m), tEnt, sizeof(tEnt));
                if (tEnt.isNavTarget || tEnt.isDoorTarget)
                {
                    hitRoute = true;
                }
            }
        }

        BspOutput out;
        for (int i = 0; i < ent.outCount; i++)
        {
            allOutputs.GetArray(ent.outStart + i, out, sizeof(out));
            if (!StrEqual(out.outKey, "OnEntitySpawned", false))
                continue;
            STR_Route_BspFindTargets(ents, nameMap, uniqueHeads, out.target, matched);
            for (int m = 0; m < matched.Length; m++)
            {
                ents.GetArray(matched.Get(m), tEnt, sizeof(tEnt));
                if (tEnt.isNavTarget || tEnt.isDoorTarget)
                {
                    hitRoute = true;
                }
            }
        }
        delete matched;
        return;
    }

    bool isLogicRelay = StrEqual(ent.classname, "logic_relay", false);
    bool isDecision   = StrEqual(ent.classname, "logic_case", false)
                     || StrEqual(ent.classname, "logic_compare", false)
                     || StrEqual(ent.classname, "logic_versus_random", false)
                     || StrEqual(ent.classname, "logic_branch", false);

    if (viaUserOut[0] == '\0' && !isLogicRelay && !isDecision)
        return;

    ArrayList matched = new ArrayList();
    BspOutput out;
    BspEntity tEnt;

    for (int i = 0; i < ent.outCount; i++)
    {
        allOutputs.GetArray(ent.outStart + i, out, sizeof(out));

        if (viaUserOut[0] != '\0')
        {
            if (!StrEqual(out.outKey, viaUserOut, false))
                continue;
        }
        else if (isLogicRelay)
        {
            if (!StrEqual(out.outKey, "OnTrigger", false))
                continue;
        }

        STR_Route_BspFindTargets(ents, nameMap, uniqueHeads, out.target, matched);
        for (int m = 0; m < matched.Length; m++)
        {
            int targetIdx = matched.Get(m);
            ents.GetArray(targetIdx, tEnt, sizeof(tEnt));

            if (tEnt.isNavTarget && STR_Route_IsRouteActionInput(out.input))
            {
                hitRoute = true;
            }
            else if (tEnt.isDoorTarget && STR_Route_IsRouteActionInput(out.input))
            {
                hitRoute = true;
            }
            else if (StrEqual(tEnt.classname, "logic_relay", false)
                && (StrEqual(out.input, "Trigger", false) || StrEqual(out.input, "Enable", false)))
            {
                STR_Route_TraceEntityDFS(ents, allOutputs, allTemplates, nameMap, uniqueHeads,
                    targetIdx, depth + 1, "", hitRoute, tplTargets);
            }
            else if (StrEqual(tEnt.classname, "point_template", false)
                && StrEqual(out.input, "ForceSpawn", false))
            {
                STR_Route_TraceEntityDFS(ents, allOutputs, allTemplates, nameMap, uniqueHeads,
                    targetIdx, depth + 1, "", hitRoute, tplTargets);
            }
            else if (strncmp(out.input, "FireUser", 8, false) == 0 && out.input[8] >= '1' && out.input[8] <= '4')
            {
                char userOut[12];
                FormatEx(userOut, sizeof(userOut), "OnUser%c", out.input[8]);
                STR_Route_TraceEntityDFS(ents, allOutputs, allTemplates, nameMap, uniqueHeads,
                    targetIdx, depth + 1, userOut, hitRoute, tplTargets);
            }
        }
    }

    delete matched;
}

/**
 * @brief 打开当前地图对应的 BSP 文件并定位到 Lump 0（实体块）起始位置。
 * 通过 Valve 文件系统（use_valve_fs=true）打开，兼容官图、DLC 及自定义 VPK 地图。
 *
 * @param[in]  mapName   地图名（不含 .bsp 后缀）。
 * @param[out] lumpOfs   返回 Lump 0 在文件中的字节偏移。
 * @param[out] lumpLen   返回 Lump 0 的字节长度。
 * @return               已定位到 Lump 0 起点的 File 句柄，失败返回 null。
 */
File STR_Route_OpenBspEntityLump(const char[] mapName, int &lumpOfs, int &lumpLen)
{
    char bspPath[PLATFORM_MAX_PATH];
    FormatEx(bspPath, sizeof(bspPath), "maps/%s.bsp", mapName);

    File file = OpenFile(bspPath, "rb", true, "GAME");
    if (file == null)
    {
        file = OpenFile(bspPath, "rb", true, NULL_STRING);
    }
    if (file == null)
    {
        return null;
    }

    int magic = 0, version = 0;
    int h0 = 0, h1 = 0, h2 = 0, h3 = 0;
    if (!file.ReadInt32(magic) || !file.ReadInt32(version)
        || !file.ReadInt32(h0) || !file.ReadInt32(h1)
        || !file.ReadInt32(h2) || !file.ReadInt32(h3))
    {
        delete file;
        return null;
    }

    // "VBSP" little-endian = 0x50534256
    if (magic != 0x50534256)
    {
        delete file;
        return null;
    }

    // L4D2 (version 21) lump header: {version, fileofs, filelen, fourCC}
    // 旧版 Source (<= 20) lump header: {fileofs, filelen, version, fourCC}
    int candOfs1, candLen1, candOfs2, candLen2;
    if (version == 21)
    {
        candOfs1 = h1; candLen1 = h2;
        candOfs2 = h0; candLen2 = h1;
    }
    else
    {
        candOfs1 = h0; candLen1 = h1;
        candOfs2 = h1; candLen2 = h2;
    }

    int firstByte = 0;
    if (candOfs1 > 0 && candLen1 > 0 && file.Seek(candOfs1, SEEK_SET)
        && file.ReadInt8(firstByte) && firstByte == '{')
    {
        lumpOfs = candOfs1;
        lumpLen = candLen1;
        file.Seek(lumpOfs, SEEK_SET);
        return file;
    }

    if (candOfs2 > 0 && candLen2 > 0 && file.Seek(candOfs2, SEEK_SET)
        && file.ReadInt8(firstByte) && firstByte == '{')
    {
        lumpOfs = candOfs2;
        lumpLen = candLen2;
        file.Seek(lumpOfs, SEEK_SET);
        return file;
    }

    delete file;
    return null;
}

/**
 * @brief 为指定控制器与分支生成简洁可读的菜单摘要标签。
 *
 * @param[in] ctrlIdx   控制器索引。
 * @param[in] branchIdx 分支索引。
 */
void STR_Route_BuildBranchLabel(int ctrlIdx, int branchIdx)
{
    ArrayList actions = g_hRouteBranchActions[ctrlIdx][branchIdx];
    if (actions == null || actions.Length == 0)
    {
        strcopy(g_sRouteBranchLabel[ctrlIdx][branchIdx], STR_ROUTE_LABEL_LEN, "(空)");
        return;
    }

    char raw[STR_ROUTE_ACTION_LEN];
    char parts[5][64];
    char summary[STR_ROUTE_LABEL_LEN];
    summary[0] = '\0';

    int actCount = actions.Length;
    int shown = 0;
    for (int i = 0; i < actCount && shown < 2; i++)
    {
        actions.GetString(i, raw, sizeof(raw));
        int n = ExplodeString(raw, ",", parts, 5, sizeof(parts[]));
        if (n < 2) continue;

        // 跳过日志/调试类无意义目标（如 @director WriteToJournal）
        if (StrEqual(parts[1], "WriteToJournal", false))
            continue;

        if (shown > 0)
            StrCat(summary, sizeof(summary), ", ");

        // 若是 Trigger/ForceSpawn，只展示目标名最清晰；否则附上 Input 名
        if (StrEqual(parts[1], "Trigger", false) || StrEqual(parts[1], "ForceSpawn", false))
        {
            StrCat(summary, sizeof(summary), parts[0]);
        }
        else
        {
            char item[72];
            FormatEx(item, sizeof(item), "%s.%s", parts[0], parts[1]);
            StrCat(summary, sizeof(summary), item);
        }
        shown++;
    }

    if (summary[0] == '\0')
    {
        actions.GetString(0, raw, sizeof(raw));
        ExplodeString(raw, ",", parts, 5, sizeof(parts[]));
        FormatEx(summary, sizeof(summary), "%s.%s", parts[0], parts[1]);
        shown = 1;
    }

    if (actCount > shown)
    {
        char tail[16];
        FormatEx(tail, sizeof(tail), " (+%d)", actCount - shown);
        StrCat(summary, sizeof(summary), tail);
    }

    strcopy(g_sRouteBranchLabel[ctrlIdx][branchIdx], STR_ROUTE_LABEL_LEN, summary);
}

/**
 * @brief 计算 logic_compare 某分支对应的 logic_director_query 愤怒值整数。
 * 结合 LDQ 发送给 logic_compare 的输入类型（SetCompareValue vs SetValue/SetValueCompare）
 * 与 InitialValue / CompareValue，确保重开后准确触发目标分支。
 *
 * @param[in] ctrlIdx   控制器索引（必须为 ROUTE_CTRL_COMPARE）。
 * @param[in] outKey    分支输出名（OnLessThan / OnEqualTo / OnGreaterThan）。
 * @return              对应的愤怒值整数，无法确定则返回 STR_ROUTE_INVALID_ANGER。
 */
int STR_Route_ComputeCompareAnger(int ctrlIdx, const char[] outKey)
{
    bool setsCompareVal = StrEqual(g_sRouteCtrlLdqInput[ctrlIdx], "SetCompareValue", false);
    if (setsCompareVal)
    {
        // DoCompare 比较 m_flInValue (initVal) vs m_flCompareValue (anger)
        int base = RoundToNearest(g_fRouteCtrlCmpInit[ctrlIdx]);
        if (StrEqual(outKey, "OnLessThan", false))    return base + 1;
        if (StrEqual(outKey, "OnEqualTo", false))     return base;
        if (StrEqual(outKey, "OnGreaterThan", false)) return base - 1;
    }
    else
    {
        // DoCompare 比较 m_flInValue (anger) vs m_flCompareValue (cmpVal)
        int base = RoundToNearest(g_fRouteCtrlCmpTarget[ctrlIdx]);
        if (StrEqual(outKey, "OnLessThan", false))    return base - 1;
        if (StrEqual(outKey, "OnEqualTo", false))     return base;
        if (StrEqual(outKey, "OnGreaterThan", false)) return base + 1;
    }
    return STR_ROUTE_INVALID_ANGER;
}

/**
 * @brief 扫描指定地图的 BSP 实体块并构建随机路线控制器表。
 * 若地图名与当前缓存一致且已扫描则直接复用缓存（保留已固定的路线设置）。
 *
 * @param[in] mapName  目标地图名（若为空串则自动获取当前地图名）。
 * @param[in] force    true 表示强制重新解析（会清空现有固定状态），false 表示复用同图缓存。
 * @return             识别到的随机路线控制器数量。
 */
int STR_Route_EnsureScanned(const char[] mapName = "", bool force = false)
{
    char targetMap[64];
    if (mapName[0] != '\0')
        strcopy(targetMap, sizeof(targetMap), mapName);
    else
        GetCurrentMap(targetMap, sizeof(targetMap));

    if (targetMap[0] == '\0')
        return 0;

    if (!force && g_bRouteScanned && StrEqual(targetMap, g_sRouteCachedMap, false))
        return g_iRouteCtrlCount;

    STR_Route_ClearCache();
    strcopy(g_sRouteCachedMap, sizeof(g_sRouteCachedMap), targetMap);
    g_bRouteScanned = true;

    int lumpOfs = 0, lumpLen = 0;
    File file = STR_Route_OpenBspEntityLump(targetMap, lumpOfs, lumpLen);
    if (file == null)
    {
        PrintToServer("[STR] Route scanner: failed to open maps/%s.bsp", targetMap);
        return 0;
    }

    // 全部解析阶段仅使用 6 个临时句柄
    ArrayList ents = new ArrayList(sizeof(BspEntity));
    ArrayList allOutputs = new ArrayList(sizeof(BspOutput));
    ArrayList allCaseVals = new ArrayList(sizeof(BspCaseVal));
    ArrayList allTemplates = new ArrayList(ByteCountToCells(STR_ROUTE_NAME_LEN));
    StringMap nameMap = new StringMap();
    ArrayList uniqueHeads = new ArrayList();

    // 临时暂存当前正在读取的单个实体的输出/case/template，等读到 '}' 拿到 classname 后决定是否提交
    ArrayList curOutKeys = new ArrayList(ByteCountToCells(32));
    ArrayList curOutVals = new ArrayList(ByteCountToCells(STR_ROUTE_ACTION_LEN));
    ArrayList curCaseKeys = new ArrayList(ByteCountToCells(16));
    ArrayList curCaseVals = new ArrayList(ByteCountToCells(32));
    ArrayList curTpls = new ArrayList(ByteCountToCells(STR_ROUTE_NAME_LEN));

    char line[1024];
    char key[64];
    char val[512];
    bool inEnt = false;
    BspEntity curEnt;
    BspOutput tmpOut;
    BspCaseVal tmpCv;

    int lumpEnd = lumpOfs + lumpLen;
    int bytesRead = 0;

    while (!file.EndOfFile() && bytesRead <= lumpLen + 64)
    {
        int pos = file.Position;
        if (pos >= 0 && pos >= lumpEnd)
            break;

        if (!file.ReadLine(line, sizeof(line)))
            break;
        if (line[0] == '\0')
            break;

        bytesRead += strlen(line);
        TrimString(line);
        if (line[0] == '\0')
            continue;

        if (line[0] == '{' && line[1] == '\0')
        {
            inEnt = true;
            curEnt.classname[0] = '\0';
            curEnt.targetname[0] = '\0';
            curEnt.targetnameLower[0] = '\0';
            curEnt.initVal = 0.0;
            curEnt.cmpVal = 0.0;
            curEnt.outStart = 0;
            curEnt.outCount = 0;
            curEnt.caseStart = 0;
            curEnt.caseCount = 0;
            curEnt.tplStart = 0;
            curEnt.tplCount = 0;
            curEnt.nextSameName = -1;
            curEnt.isNavTarget = false;
            curEnt.isDoorTarget = false;
            curEnt.isDrivenLdq = false;
            curEnt.isDrivenRandom = false;

            curOutKeys.Clear();
            curOutVals.Clear();
            curCaseKeys.Clear();
            curCaseVals.Clear();
            curTpls.Clear();
        }
        else if (line[0] == '}' && line[1] == '\0')
        {
            if (inEnt && curEnt.classname[0] != '\0')
            {
                curEnt.isNavTarget = STR_Route_IsNavTargetClass(curEnt.classname);
                curEnt.isDoorTarget = STR_Route_IsDoorTargetClass(curEnt.classname);
                bool recordAllOut = STR_Route_ShouldRecordOutputs(curEnt.classname);

                // 提交输出
                curEnt.outStart = allOutputs.Length;
                int nOut = curOutKeys.Length;
                for (int i = 0; i < nOut; i++)
                {
                    char oKey[32];
                    char oVal[STR_ROUTE_ACTION_LEN];
                    curOutKeys.GetString(i, oKey, sizeof(oKey));
                    if (!recordAllOut && strncmp(oKey, "OnUser", 6, false) != 0)
                        continue;

                    curOutVals.GetString(i, oVal, sizeof(oVal));
                    if (STR_Route_ParseOutputVal(oKey, oVal, tmpOut))
                    {
                        allOutputs.PushArray(tmpOut, sizeof(tmpOut));
                        curEnt.outCount++;
                    }
                }

                // 提交 Case01~16（仅 logic_case）
                if (StrEqual(curEnt.classname, "logic_case", false))
                {
                    curEnt.caseStart = allCaseVals.Length;
                    int nCase = curCaseKeys.Length;
                    for (int i = 0; i < nCase; i++)
                    {
                        curCaseKeys.GetString(i, tmpCv.key, sizeof(tmpCv.key));
                        curCaseVals.GetString(i, tmpCv.val, sizeof(tmpCv.val));
                        allCaseVals.PushArray(tmpCv, sizeof(tmpCv));
                        curEnt.caseCount++;
                    }
                }

                // 提交 Template01~16（仅 point_template）
                if (StrEqual(curEnt.classname, "point_template", false))
                {
                    curEnt.tplStart = allTemplates.Length;
                    int nTpl = curTpls.Length;
                    for (int i = 0; i < nTpl; i++)
                    {
                        char tplName[STR_ROUTE_NAME_LEN];
                        curTpls.GetString(i, tplName, sizeof(tplName));
                        allTemplates.PushString(tplName);
                        curEnt.tplCount++;
                    }
                }

                int entIdx = ents.Length;
                if (curEnt.targetname[0] != '\0')
                {
                    strcopy(curEnt.targetnameLower, sizeof(curEnt.targetnameLower), curEnt.targetname);
                    STR_Route_ToLower(curEnt.targetnameLower);

                    int prevHead = -1;
                    if (nameMap.GetValue(curEnt.targetnameLower, prevHead))
                    {
                        curEnt.nextSameName = prevHead;
                    }
                    else
                    {
                        curEnt.nextSameName = -1;
                        uniqueHeads.Push(entIdx);
                    }
                    nameMap.SetValue(curEnt.targetnameLower, entIdx);
                }

                ents.PushArray(curEnt, sizeof(curEnt));
            }
            inEnt = false;
        }
        else if (inEnt && line[0] == '"')
        {
            if (!STR_Route_ParseKeyValueLine(line, key, sizeof(key), val, sizeof(val)))
                continue;

            if (StrEqual(key, "classname", false))
            {
                strcopy(curEnt.classname, sizeof(curEnt.classname), val);
            }
            else if (StrEqual(key, "targetname", false))
            {
                strcopy(curEnt.targetname, sizeof(curEnt.targetname), val);
            }
            else if (StrEqual(key, "InitialValue", false))
            {
                curEnt.initVal = StringToFloat(val);
            }
            else if (StrEqual(key, "CompareValue", false))
            {
                curEnt.cmpVal = StringToFloat(val);
            }
            else if (strncmp(key, "Case", 4, false) == 0 && key[4] >= '0' && key[4] <= '9')
            {
                curCaseKeys.PushString(key);
                curCaseVals.PushString(val);
            }
            else if (strncmp(key, "Template", 8, false) == 0 && key[8] >= '0' && key[8] <= '9')
            {
                if (val[0] != '\0')
                    curTpls.PushString(val);
            }
            else if ((key[0] == 'O' || key[0] == 'o')
                && ((key[1] == 'n' || key[1] == 'N') || ((key[1] == 'u' || key[1] == 'U') && (key[2] == 't' || key[2] == 'T'))))
            {
                curOutKeys.PushString(key);
                curOutVals.PushString(val);
            }
        }
    }

    delete file;
    delete curOutKeys;
    delete curOutVals;
    delete curCaseKeys;
    delete curCaseVals;
    delete curTpls;

    // 阶段 2：标记所有由 logic_director_query(OutAnger) 或随机抽取输入驱动的实体
    int entCount = ents.Length;
    ArrayList matched = new ArrayList();
    BspEntity srcEnt, dstEnt;

    for (int i = 0; i < entCount; i++)
    {
        ents.GetArray(i, srcEnt, sizeof(srcEnt));
        if (srcEnt.outCount == 0)
            continue;

        bool srcIsLdq = StrEqual(srcEnt.classname, "logic_director_query", false);

        for (int o = 0; o < srcEnt.outCount; o++)
        {
            allOutputs.GetArray(srcEnt.outStart + o, tmpOut, sizeof(tmpOut));
            bool isLdqEdge = srcIsLdq && StrEqual(tmpOut.outKey, "OutAnger", false);
            bool isRndEdge = STR_Route_IsRandomInput(tmpOut.input);

            if (!isLdqEdge && !isRndEdge)
                continue;

            STR_Route_BspFindTargets(ents, nameMap, uniqueHeads, tmpOut.target, matched);
            for (int m = 0; m < matched.Length; m++)
            {
                int dstIdx = matched.Get(m);
                ents.GetArray(dstIdx, dstEnt, sizeof(dstEnt));
                if (isLdqEdge) dstEnt.isDrivenLdq = true;
                if (isRndEdge) dstEnt.isDrivenRandom = true;
                ents.SetArray(dstIdx, dstEnt, sizeof(dstEnt));
            }
        }
    }

    // 阶段 3：筛选触达导航阻挡或门体的决策实体，组装随机路线控制器表
    StringMap seenCtrlNames = new StringMap();

    for (int i = 0; i < entCount && g_iRouteCtrlCount < STR_ROUTE_MAX_CTRL; i++)
    {
        ents.GetArray(i, srcEnt, sizeof(srcEnt));
        if (srcEnt.targetname[0] == '\0' || srcEnt.outCount == 0)
            continue;
        if (!srcEnt.isDrivenLdq && !srcEnt.isDrivenRandom)
            continue;

        RouteCtrlType cType;
        if (StrEqual(srcEnt.classname, "logic_case", false))
            cType = ROUTE_CTRL_CASE;
        else if (StrEqual(srcEnt.classname, "logic_compare", false))
            cType = ROUTE_CTRL_COMPARE;
        else if (StrEqual(srcEnt.classname, "logic_versus_random", false))
            cType = ROUTE_CTRL_VERSUS_RANDOM;
        else if (StrEqual(srcEnt.classname, "logic_branch", false))
            cType = ROUTE_CTRL_BRANCH;
        else
            continue;

        int dummy = 0;
        if (seenCtrlNames.GetValue(srcEnt.targetnameLower, dummy))
            continue;

        // 追踪是否触达导航阻挡或门体，并收集同组 point_template 成员
        bool hitRoute = false;
        ArrayList tplTargets = new ArrayList(ByteCountToCells(STR_ROUTE_NAME_LEN));
        STR_Route_TraceEntityDFS(ents, allOutputs, allTemplates, nameMap, uniqueHeads,
            i, 0, "", hitRoute, tplTargets);

        if (!hitRoute)
        {
            delete tplTargets;
            continue;
        }

        // 收集分支（按规范顺序归并相同输出名的多条 Action）
        int ctrlIdx = g_iRouteCtrlCount;
        int branchOrder[STR_ROUTE_MAX_BRANCHES];
        int branchCount = 0;

        for (int o = 0; o < srcEnt.outCount; o++)
        {
            allOutputs.GetArray(srcEnt.outStart + o, tmpOut, sizeof(tmpOut));
            int sortOrd = STR_Route_GetBranchSortOrder(cType, tmpOut.outKey);
            if (sortOrd < 0)
                continue;

            int bIdx = -1;
            for (int b = 0; b < branchCount; b++)
            {
                if (branchOrder[b] == sortOrd)
                {
                    bIdx = b;
                    break;
                }
            }

            if (bIdx == -1)
            {
                if (branchCount >= STR_ROUTE_MAX_BRANCHES)
                    continue;
                bIdx = branchCount++;
                branchOrder[bIdx] = sortOrd;
                strcopy(g_sRouteBranchOut[ctrlIdx][bIdx], sizeof(g_sRouteBranchOut[][]), tmpOut.outKey);
                g_sRouteBranchCaseVal[ctrlIdx][bIdx][0] = '\0';
                g_iRouteBranchAngerVal[ctrlIdx][bIdx] = STR_ROUTE_INVALID_ANGER;
                g_bRouteBranchHasOnce[ctrlIdx][bIdx] = false;
                g_hRouteBranchActions[ctrlIdx][bIdx] = new ArrayList(ByteCountToCells(STR_ROUTE_ACTION_LEN));
            }

            g_hRouteBranchActions[ctrlIdx][bIdx].PushString(tmpOut.rawAction);
            if (tmpOut.timesToFire == 1)
            {
                g_bRouteBranchHasOnce[ctrlIdx][bIdx] = true;
            }
        }

        if (branchCount == 0)
        {
            delete tplTargets;
            continue;
        }

        // 按 branchOrder 升序排序分支（插入排序，最多 16 项）
        for (int a = 1; a < branchCount; a++)
        {
            int curOrd = branchOrder[a];
            char curOut[24];
            strcopy(curOut, sizeof(curOut), g_sRouteBranchOut[ctrlIdx][a]);
            bool curOnce = g_bRouteBranchHasOnce[ctrlIdx][a];
            ArrayList curActs = g_hRouteBranchActions[ctrlIdx][a];

            int b = a - 1;
            while (b >= 0 && branchOrder[b] > curOrd)
            {
                branchOrder[b + 1] = branchOrder[b];
                strcopy(g_sRouteBranchOut[ctrlIdx][b + 1], sizeof(g_sRouteBranchOut[][]), g_sRouteBranchOut[ctrlIdx][b]);
                g_bRouteBranchHasOnce[ctrlIdx][b + 1] = g_bRouteBranchHasOnce[ctrlIdx][b];
                g_hRouteBranchActions[ctrlIdx][b + 1] = g_hRouteBranchActions[ctrlIdx][b];
                b--;
            }
            branchOrder[b + 1] = curOrd;
            strcopy(g_sRouteBranchOut[ctrlIdx][b + 1], sizeof(g_sRouteBranchOut[][]), curOut);
            g_bRouteBranchHasOnce[ctrlIdx][b + 1] = curOnce;
            g_hRouteBranchActions[ctrlIdx][b + 1] = curActs;
        }

        // 填充控制器元数据
        seenCtrlNames.SetValue(srcEnt.targetnameLower, 1);
        strcopy(g_sRouteCtrlName[ctrlIdx], STR_ROUTE_NAME_LEN, srcEnt.targetname);
        g_eRouteCtrlType[ctrlIdx] = cType;
        g_eRouteCtrlDriver[ctrlIdx] = srcEnt.isDrivenLdq ? ROUTE_DRIVER_LDQ : ROUTE_DRIVER_RANDOM;
        g_fRouteCtrlCmpInit[ctrlIdx] = srcEnt.initVal;
        g_fRouteCtrlCmpTarget[ctrlIdx] = srcEnt.cmpVal;
        g_iRouteCtrlBranchCount[ctrlIdx] = branchCount;
        g_iRouteCtrlPinned[ctrlIdx] = -1;
        g_hRouteCtrlAllTemplateTargets[ctrlIdx] = tplTargets;
        g_iRouteCtrlLdqCount[ctrlIdx] = 0;
        g_sRouteCtrlLdqInput[ctrlIdx][0] = '\0';

        // 查找所有指向该控制器的 logic_director_query
        if (srcEnt.isDrivenLdq)
        {
            for (int k = 0; k < entCount; k++)
            {
                ents.GetArray(k, dstEnt, sizeof(dstEnt));
                if (!StrEqual(dstEnt.classname, "logic_director_query", false) || dstEnt.targetname[0] == '\0')
                    continue;

                for (int o = 0; o < dstEnt.outCount; o++)
                {
                    allOutputs.GetArray(dstEnt.outStart + o, tmpOut, sizeof(tmpOut));
                    if (!StrEqual(tmpOut.outKey, "OutAnger", false))
                        continue;

                    if (STR_Route_MatchTargetName(srcEnt.targetname, tmpOut.target))
                    {
                        bool dupLdq = false;
                        for (int l = 0; l < g_iRouteCtrlLdqCount[ctrlIdx]; l++)
                        {
                            if (StrEqual(g_sRouteCtrlLdqNames[ctrlIdx][l], dstEnt.targetname, false))
                            {
                                dupLdq = true;
                                break;
                            }
                        }
                        if (!dupLdq && g_iRouteCtrlLdqCount[ctrlIdx] < STR_ROUTE_MAX_LDQS)
                        {
                            strcopy(g_sRouteCtrlLdqNames[ctrlIdx][g_iRouteCtrlLdqCount[ctrlIdx]],
                                STR_ROUTE_NAME_LEN, dstEnt.targetname);
                            g_iRouteCtrlLdqCount[ctrlIdx]++;
                        }
                        if (g_sRouteCtrlLdqInput[ctrlIdx][0] == '\0')
                        {
                            strcopy(g_sRouteCtrlLdqInput[ctrlIdx], sizeof(g_sRouteCtrlLdqInput[]), tmpOut.input);
                        }
                    }
                }
            }
        }

        // 填充每个分支的 Case 值、LDQ 愤怒映射值与可读标签
        for (int b = 0; b < branchCount; b++)
        {
            if (cType == ROUTE_CTRL_CASE && strncmp(g_sRouteBranchOut[ctrlIdx][b], "OnCase", 6, false) == 0)
            {
                char expectKey[16];
                FormatEx(expectKey, sizeof(expectKey), "Case%s", g_sRouteBranchOut[ctrlIdx][b][6]);
                for (int cv = 0; cv < srcEnt.caseCount; cv++)
                {
                    allCaseVals.GetArray(srcEnt.caseStart + cv, tmpCv, sizeof(tmpCv));
                    if (StrEqual(tmpCv.key, expectKey, false))
                    {
                        strcopy(g_sRouteBranchCaseVal[ctrlIdx][b], sizeof(g_sRouteBranchCaseVal[][]), tmpCv.val);
                        int parsedInt = 0;
                        int consumed = StringToIntEx(tmpCv.val, parsedInt);
                        if (consumed > 0 && consumed == strlen(tmpCv.val))
                        {
                            g_iRouteBranchAngerVal[ctrlIdx][b] = parsedInt;
                        }
                        break;
                    }
                }
            }
            else if (cType == ROUTE_CTRL_COMPARE)
            {
                g_iRouteBranchAngerVal[ctrlIdx][b] = STR_Route_ComputeCompareAnger(ctrlIdx, g_sRouteBranchOut[ctrlIdx][b]);
            }

            STR_Route_BuildBranchLabel(ctrlIdx, b);
        }

        g_iRouteCtrlCount++;
    }

    delete seenCtrlNames;
    delete matched;
    delete ents;
    delete allOutputs;
    delete allCaseVals;
    delete allTemplates;
    delete nameMap;
    delete uniqueHeads;

    return g_iRouteCtrlCount;
}

//=============================================================================
// 通用实体 I/O 触发（修复：支持逻辑实体与通配符）
//=============================================================================

/**
 * @brief 向所有 targetname 匹配的实体发送指定 Input（等效 ent_fire <目标> <输入> [参数]）。
 * 使用 FindEntityByClassname("*") 遍历全量实体，支持非网络化逻辑实体（logic_case / logic_relay /
 * logic_director_query / point_template 等）以及末尾 '*' 通配符匹配。
 *
 * @param[in] target 目标实体的 targetname（忽略大小写，支持末尾 '*' 通配符）。
 * @param[in] input  要发送的 Input 名（如 Trigger / Kill / InValue / ForceSpawn）。
 * @param[in] param  Input 参数字符串（可为空串）。
 * @return           true 表示至少命中并触发了一个实体，false 表示未找到匹配实体。
 */
bool STR_FireInput(const char[] target, const char[] input, const char[] param)
{
    if (target[0] == '\0' || input[0] == '\0')
        return false;

    bool found = false;
    int ent = -1;
    char name[STR_ROUTE_NAME_LEN];

    while ((ent = FindEntityByClassname(ent, "*")) != -1)
    {
        if (!IsValidEntity(ent) || !HasEntProp(ent, Prop_Data, "m_iName"))
            continue;

        GetEntPropString(ent, Prop_Data, "m_iName", name, sizeof(name));
        if (STR_Route_MatchTargetName(name, target))
        {
            SetVariantString(param);
            AcceptEntityInput(ent, input);
            found = true;
        }
    }
    return found;
}

/**
 * @brief 延迟实体输入定时器回调，用于重放带有 delay 的分支 I/O 动作。
 *
 * @param[in] timer 定时器句柄。
 * @param[in] pack  包含 target、input、param 的 DataPack 句柄。
 * @return          Plugin_Stop。
 */
public Action Timer_STR_DelayedFire(Handle timer, DataPack pack)
{
    pack.Reset();
    char target[STR_ROUTE_NAME_LEN];
    char input[48];
    char param[96];
    pack.ReadString(target, sizeof(target));
    pack.ReadString(input, sizeof(input));
    pack.ReadString(param, sizeof(param));

    STR_FireInput(target, input, param);
    return Plugin_Stop;
}

//=============================================================================
// 路线执行、模板清理与开局固定拦截
//=============================================================================

/**
 * @brief 清理指定控制器下所有 point_template 生成的阻挡实体（等同于通用版 MazeOpenAll）。
 * 若匹配实体为导航阻挡（func_nav_blocker / func_nav_connection_blocker），会先执行 UnblockNav 再 Kill。
 * 不会销毁 point_template 实体自身，以便随时再次 ForceSpawn。
 *
 * @param[in] ctrlIdx 控制器索引。
 * @return            实际清理掉的实体数量。
 */
int STR_Route_CleanupTemplates(int ctrlIdx)
{
    if (ctrlIdx < 0 || ctrlIdx >= g_iRouteCtrlCount)
        return 0;

    ArrayList tplTargets = g_hRouteCtrlAllTemplateTargets[ctrlIdx];
    if (tplTargets == null || tplTargets.Length == 0)
        return 0;

    int killed = 0;
    int tCount = tplTargets.Length;
    char tplName[STR_ROUTE_NAME_LEN];
    char entName[STR_ROUTE_NAME_LEN];
    char clsName[48];

    int ent = -1;
    while ((ent = FindEntityByClassname(ent, "*")) != -1)
    {
        if (!IsValidEntity(ent) || !HasEntProp(ent, Prop_Data, "m_iName"))
            continue;

        GetEntityClassname(ent, clsName, sizeof(clsName));
        if (StrEqual(clsName, "point_template", false))
            continue;

        GetEntPropString(ent, Prop_Data, "m_iName", entName, sizeof(entName));
        if (entName[0] == '\0')
            continue;

        bool match = false;
        for (int i = 0; i < tCount; i++)
        {
            tplTargets.GetString(i, tplName, sizeof(tplName));
            if (STR_Route_MatchTargetName(entName, tplName))
            {
                match = true;
                break;
            }
        }

        if (!match)
            continue;

        if (StrEqual(clsName, "func_nav_blocker", false)
            || StrEqual(clsName, "func_nav_connection_blocker", false))
        {
            AcceptEntityInput(ent, "UnblockNav");
        }
        AcceptEntityInput(ent, "Kill");
        killed++;
    }

    return killed;
}

/**
 * @brief 直接重放指定分支的解析 I/O 动作列表（支持延迟触发）。
 *
 * @param[in] ctrlIdx   控制器索引。
 * @param[in] branchIdx 分支索引。
 * @return              true 表示至少派发了一条动作，false 表示分支为空。
 */
bool STR_Route_ReplayBranchActions(int ctrlIdx, int branchIdx)
{
    ArrayList actions = g_hRouteBranchActions[ctrlIdx][branchIdx];
    if (actions == null || actions.Length == 0)
        return false;

    char raw[STR_ROUTE_ACTION_LEN];
    char parts[5][96];
    int count = actions.Length;
    bool firedAny = false;

    for (int i = 0; i < count; i++)
    {
        actions.GetString(i, raw, sizeof(raw));
        int n = ExplodeString(raw, ",", parts, 5, sizeof(parts[]));
        if (n < 2) continue;

        char param[96];
        if (n >= 3) strcopy(param, sizeof(param), parts[2]);
        else param[0] = '\0';

        float delay = (n >= 4 && parts[3][0] != '\0') ? StringToFloat(parts[3]) : 0.0;
        if (delay <= 0.0)
        {
            STR_FireInput(parts[0], parts[1], param);
        }
        else
        {
            DataPack pack = new DataPack();
            pack.WriteString(parts[0]);
            pack.WriteString(parts[1]);
            pack.WriteString(param);
            CreateTimer(delay, Timer_STR_DelayedFire, pack, TIMER_FLAG_NO_MAPCHANGE | TIMER_DATA_HNDL_CLOSE);
        }
        firedAny = true;
    }

    return firedAny;
}

/**
 * @brief 立即触发指定控制器的目标分支。
 * 若控制器包含同组 point_template，触发前会自动清理之前生成的阻挡实体，防止新旧路线叠加。
 *
 * @param[in] ctrlIdx   控制器索引。
 * @param[in] branchIdx 分支索引。
 * @return              true 表示触发成功，false 表示参数无效或实体未找到。
 */
bool STR_Route_FireBranchNow(int ctrlIdx, int branchIdx)
{
    if (ctrlIdx < 0 || ctrlIdx >= g_iRouteCtrlCount)
        return false;
    if (branchIdx < 0 || branchIdx >= g_iRouteCtrlBranchCount[ctrlIdx])
        return false;

    // 清理同组 point_template 已生成的实体（例如 c5m3 墓园切换 A/B/C/D 时先清掉旧铁门与空气墙）
    if (g_hRouteCtrlAllTemplateTargets[ctrlIdx] != null
        && g_hRouteCtrlAllTemplateTargets[ctrlIdx].Length > 0)
    {
        STR_Route_CleanupTemplates(ctrlIdx);
    }

    RouteCtrlType cType = g_eRouteCtrlType[ctrlIdx];

    if (cType == ROUTE_CTRL_CASE)
    {
        // 若存在 CaseXX 键值且分支中无一次性(fireOnce=1)输出，则原生走 InValue；否则直接重放动作
        if (g_sRouteBranchCaseVal[ctrlIdx][branchIdx][0] != '\0' && !g_bRouteBranchHasOnce[ctrlIdx][branchIdx])
        {
            if (STR_FireInput(g_sRouteCtrlName[ctrlIdx], "InValue", g_sRouteBranchCaseVal[ctrlIdx][branchIdx]))
                return true;
        }
        return STR_Route_ReplayBranchActions(ctrlIdx, branchIdx);
    }
    else if (cType == ROUTE_CTRL_COMPARE)
    {
        bool fired = false;
        int ent = -1;
        char name[STR_ROUTE_NAME_LEN];
        while ((ent = FindEntityByClassname(ent, "logic_compare")) != -1)
        {
            if (!IsValidEntity(ent)) continue;
            GetEntPropString(ent, Prop_Data, "m_iName", name, sizeof(name));
            if (!StrEqual(name, g_sRouteCtrlName[ctrlIdx], false))
                continue;

            float curCmp = GetEntPropFloat(ent, Prop_Data, "m_flCompareValue");
            float sendVal = curCmp;
            if (StrEqual(g_sRouteBranchOut[ctrlIdx][branchIdx], "OnLessThan", false))
                sendVal = curCmp - 1.0;
            else if (StrEqual(g_sRouteBranchOut[ctrlIdx][branchIdx], "OnGreaterThan", false))
                sendVal = curCmp + 1.0;

            SetVariantFloat(sendVal);
            AcceptEntityInput(ent, "SetValueCompare");
            fired = true;
        }
        if (fired)
            return true;
        return STR_Route_ReplayBranchActions(ctrlIdx, branchIdx);
    }
    else if (cType == ROUTE_CTRL_BRANCH)
    {
        bool isTrue = StrEqual(g_sRouteBranchOut[ctrlIdx][branchIdx], "OnTrue", false);
        if (STR_FireInput(g_sRouteCtrlName[ctrlIdx], "SetValueTest", isTrue ? "1" : "0"))
            return true;
        return STR_Route_ReplayBranchActions(ctrlIdx, branchIdx);
    }
    else
    {
        // logic_versus_random 无 InValue 输入，直接重放分支动作
        return STR_Route_ReplayBranchActions(ctrlIdx, branchIdx);
    }
}

/**
 * @brief 将固定分支的确定性愤怒值应用到单个 logic_director_query 实体。
 * 将 m_nMinRemapVal 与 m_nMaxRemapVal 同时锁定为目标值且 m_nNoise 置 0，
 * 使引擎 HowAngry() 在任意模式与血量下恒定输出目标值。
 *
 * @param[in] entity    logic_director_query 实体索引或引用。
 * @param[in] angerVal  目标输出愤怒值整数。
 */
void STR_Route_PatchLdqEntity(int entity, int angerVal)
{
    if (!IsValidEntity(entity) || angerVal == STR_ROUTE_INVALID_ANGER)
        return;

    SetEntProp(entity, Prop_Data, "m_nMinRemapVal", angerVal);
    SetEntProp(entity, Prop_Data, "m_nMaxRemapVal", angerVal);
    SetEntProp(entity, Prop_Data, "m_nNoise", 0);
}

/**
 * @brief 用仅含固定分支的替代实体替换原 PickRandom 决策实体（logic_case / logic_versus_random）。
 * 原实体先改名再 Kill，确保引擎随后执行 PickRandom 时必定命中固定分支。
 *
 * @param[in] entity    原决策实体索引或引用。
 * @param[in] ctrlIdx   控制器索引。
 * @param[in] branchIdx 固定的分支索引。
 */
void STR_Route_ReplaceRandomEntity(int entity, int ctrlIdx, int branchIdx)
{
    if (!IsValidEntity(entity))
        return;

    ArrayList actions = g_hRouteBranchActions[ctrlIdx][branchIdx];
    if (actions == null || actions.Length == 0)
        return;

    char clsName[32];
    char outKey[16];
    if (g_eRouteCtrlType[ctrlIdx] == ROUTE_CTRL_VERSUS_RANDOM)
    {
        strcopy(clsName, sizeof(clsName), "logic_versus_random");
        strcopy(outKey, sizeof(outKey), "OnRandom01");
    }
    else
    {
        strcopy(clsName, sizeof(clsName), "logic_case");
        strcopy(outKey, sizeof(outKey), "OnCase01");
    }

    g_bSpawningPinnedCase = true;
    int newEnt = CreateEntityByName(clsName);
    if (newEnt != -1)
    {
        DispatchKeyValue(newEnt, "targetname", g_sRouteCtrlName[ctrlIdx]);
        if (g_eRouteCtrlType[ctrlIdx] == ROUTE_CTRL_CASE
            && g_sRouteBranchCaseVal[ctrlIdx][branchIdx][0] != '\0')
        {
            DispatchKeyValue(newEnt, "Case01", g_sRouteBranchCaseVal[ctrlIdx][branchIdx]);
        }

        char raw[STR_ROUTE_ACTION_LEN];
        int count = actions.Length;
        for (int i = 0; i < count; i++)
        {
            actions.GetString(i, raw, sizeof(raw));
            DispatchKeyValue(newEnt, outKey, raw);
        }
        DispatchSpawn(newEnt);

        // 先改名避免同帧查找命中旧实体，随后销毁旧实体
        DispatchKeyValue(entity, "targetname", "__str_replaced_route");
        AcceptEntityInput(entity, "Kill");
    }
    g_bSpawningPinnedCase = false;
}

/**
 * @brief 对当前局中已存在的实体立即应用指定控制器的固定规则。
 * 适用于中途才触发的随机判定（例如 c1m1 二楼火路在玩家到达二楼 trigger 时才查询 LDQ）。
 *
 * @param[in] ctrlIdx 控制器索引。
 */
void STR_Route_ApplyPinToLiveEntities(int ctrlIdx)
{
    if (ctrlIdx < 0 || ctrlIdx >= g_iRouteCtrlCount)
        return;

    int bIdx = g_iRouteCtrlPinned[ctrlIdx];
    if (bIdx < 0 || bIdx >= g_iRouteCtrlBranchCount[ctrlIdx])
        return;

    char name[STR_ROUTE_NAME_LEN];

    if (g_eRouteCtrlDriver[ctrlIdx] == ROUTE_DRIVER_LDQ
        && g_iRouteBranchAngerVal[ctrlIdx][bIdx] != STR_ROUTE_INVALID_ANGER)
    {
        int ent = -1;
        while ((ent = FindEntityByClassname(ent, "logic_director_query")) != -1)
        {
            if (!IsValidEntity(ent)) continue;
            GetEntPropString(ent, Prop_Data, "m_iName", name, sizeof(name));
            for (int l = 0; l < g_iRouteCtrlLdqCount[ctrlIdx]; l++)
            {
                if (StrEqual(name, g_sRouteCtrlLdqNames[ctrlIdx][l], false))
                {
                    STR_Route_PatchLdqEntity(ent, g_iRouteBranchAngerVal[ctrlIdx][bIdx]);
                    break;
                }
            }
        }
    }
    else if (g_eRouteCtrlType[ctrlIdx] == ROUTE_CTRL_CASE
        || g_eRouteCtrlType[ctrlIdx] == ROUTE_CTRL_VERSUS_RANDOM)
    {
        char clsName[32];
        strcopy(clsName, sizeof(clsName),
            g_eRouteCtrlType[ctrlIdx] == ROUTE_CTRL_VERSUS_RANDOM ? "logic_versus_random" : "logic_case");

        // 先收集匹配的实体引用再替换，避免遍历中创建实体影响迭代
        ArrayList toReplace = new ArrayList();
        int ent = -1;
        while ((ent = FindEntityByClassname(ent, clsName)) != -1)
        {
            if (!IsValidEntity(ent)) continue;
            GetEntPropString(ent, Prop_Data, "m_iName", name, sizeof(name));
            if (StrEqual(name, g_sRouteCtrlName[ctrlIdx], false))
            {
                toReplace.Push(ent);
            }
        }
        for (int i = 0; i < toReplace.Length; i++)
        {
            STR_Route_ReplaceRandomEntity(toReplace.Get(i), ctrlIdx, bIdx);
        }
        delete toReplace;
    }
    else if (g_eRouteCtrlType[ctrlIdx] == ROUTE_CTRL_BRANCH)
    {
        bool isTrue = StrEqual(g_sRouteBranchOut[ctrlIdx][bIdx], "OnTrue", false);
        STR_FireInput(g_sRouteCtrlName[ctrlIdx], "SetValue", isTrue ? "1" : "0");
    }
}

/**
 * @brief 固定指定控制器的目标分支，使其在重开回合与尚未触发的判定点自动生效。
 *
 * @param[in] ctrlIdx   控制器索引。
 * @param[in] branchIdx 目标分支索引（传 -1 表示解除固定）。
 * @return              true 表示设置成功，false 表示索引越界。
 */
bool STR_Route_PinBranch(int ctrlIdx, int branchIdx)
{
    if (ctrlIdx < 0 || ctrlIdx >= g_iRouteCtrlCount)
        return false;
    if (branchIdx < -1 || branchIdx >= g_iRouteCtrlBranchCount[ctrlIdx])
        return false;

    g_iRouteCtrlPinned[ctrlIdx] = branchIdx;
    STR_Route_RefreshPinFlag();

    if (branchIdx >= 0)
    {
        STR_Route_ApplyPinToLiveEntities(ctrlIdx);
    }
    return true;
}

/**
 * @brief 解除当前地图所有随机路线控制器的固定状态。
 */
void STR_Route_UnpinAll()
{
    for (int i = 0; i < g_iRouteCtrlCount; i++)
    {
        g_iRouteCtrlPinned[i] = -1;
    }
    g_bRouteHasAnyPin = false;
}

//=============================================================================
// 生命周期钩子（供 SpeedrunTastools.sp 调用）
//=============================================================================

/**
 * @brief 地图初始化阶段（实体创建前）预解析当前地图 BSP 实体图谱。
 * 同图重载会保留已固定的路线设置，切换新图时自动清空旧图固定状态。
 *
 * @param[in] mapName 即将加载的地图名。
 */
void RelayRoute_OnMapInit(const char[] mapName)
{
    STR_Route_EnsureScanned(mapName, false);
}

/**
 * @brief 实体创建回调：当存在固定路线时，为相关随机决策实体挂载 SpawnPost 钩子。
 *
 * @param[in] entity    实体索引或非网络化实体引用（逻辑实体为负值）。
 * @param[in] classname 实体类名。
 */
void RelayRoute_OnEntityCreated(int entity, const char[] classname)
{
    if (!g_bRouteHasAnyPin || g_bSpawningPinnedCase)
        return;

    if (StrEqual(classname, "logic_director_query", false))
    {
        SDKHook(entity, SDKHook_SpawnPost, Hook_STR_RouteLdqSpawnPost);
    }
    else if (StrEqual(classname, "logic_case", false)
        || StrEqual(classname, "logic_versus_random", false))
    {
        SDKHook(entity, SDKHook_SpawnPost, Hook_STR_RouteRandomSpawnPost);
    }
    else if (StrEqual(classname, "logic_branch", false))
    {
        SDKHook(entity, SDKHook_SpawnPost, Hook_STR_RouteBranchSpawnPost);
    }
}

/**
 * @brief logic_director_query 的 SpawnPost 钩子：在 logic_auto.OnMapSpawn 触发前锁定其愤怒值输出。
 *
 * @param[in] entity logic_director_query 实体索引或引用。
 */
public void Hook_STR_RouteLdqSpawnPost(int entity)
{
    if (!g_bRouteHasAnyPin || !IsValidEntity(entity))
        return;

    char name[STR_ROUTE_NAME_LEN];
    GetEntPropString(entity, Prop_Data, "m_iName", name, sizeof(name));
    if (name[0] == '\0')
        return;

    for (int c = 0; c < g_iRouteCtrlCount; c++)
    {
        int bIdx = g_iRouteCtrlPinned[c];
        if (bIdx < 0 || g_eRouteCtrlDriver[c] != ROUTE_DRIVER_LDQ)
            continue;

        for (int l = 0; l < g_iRouteCtrlLdqCount[c]; l++)
        {
            if (StrEqual(name, g_sRouteCtrlLdqNames[c][l], false))
            {
                STR_Route_PatchLdqEntity(entity, g_iRouteBranchAngerVal[c][bIdx]);
                PrintToServer("[STR] Route pin applied: LDQ %s -> %d (%s.%s)",
                    name, g_iRouteBranchAngerVal[c][bIdx],
                    g_sRouteCtrlName[c], g_sRouteBranchOut[c][bIdx]);
                return;
            }
        }
    }
}

/**
 * @brief logic_case / logic_versus_random 的 SpawnPost 钩子：替换被固定的 PickRandom 决策实体。
 *
 * @param[in] entity logic_case 或 logic_versus_random 实体索引或引用。
 */
public void Hook_STR_RouteRandomSpawnPost(int entity)
{
    if (!g_bRouteHasAnyPin || g_bSpawningPinnedCase || !IsValidEntity(entity))
        return;

    char name[STR_ROUTE_NAME_LEN];
    GetEntPropString(entity, Prop_Data, "m_iName", name, sizeof(name));
    if (name[0] == '\0')
        return;

    for (int c = 0; c < g_iRouteCtrlCount; c++)
    {
        int bIdx = g_iRouteCtrlPinned[c];
        if (bIdx < 0 || g_eRouteCtrlDriver[c] != ROUTE_DRIVER_RANDOM)
            continue;

        if (StrEqual(name, g_sRouteCtrlName[c], false))
        {
            STR_Route_ReplaceRandomEntity(entity, c, bIdx);
            PrintToServer("[STR] Route pin applied: replaced %s -> %s (%s)",
                name, g_sRouteBranchOut[c][bIdx], g_sRouteBranchLabel[c][bIdx]);
            return;
        }
    }
}

/**
 * @brief logic_branch 的 SpawnPost 钩子：锁定被固定的分支布尔值。
 *
 * @param[in] entity logic_branch 实体索引或引用。
 */
public void Hook_STR_RouteBranchSpawnPost(int entity)
{
    if (!g_bRouteHasAnyPin || !IsValidEntity(entity))
        return;

    char name[STR_ROUTE_NAME_LEN];
    GetEntPropString(entity, Prop_Data, "m_iName", name, sizeof(name));
    if (name[0] == '\0')
        return;

    for (int c = 0; c < g_iRouteCtrlCount; c++)
    {
        int bIdx = g_iRouteCtrlPinned[c];
        if (bIdx < 0 || g_eRouteCtrlType[c] != ROUTE_CTRL_BRANCH)
            continue;

        if (StrEqual(name, g_sRouteCtrlName[c], false))
        {
            bool isTrue = StrEqual(g_sRouteBranchOut[c][bIdx], "OnTrue", false);
            SetVariantInt(isTrue ? 1 : 0);
            AcceptEntityInput(entity, "SetValue");
            return;
        }
    }
}

//=============================================================================
// 控制器/分支按名称或编号查找（供命令与 VScript 使用）
//=============================================================================

/**
 * @brief 按控制器名或 1-based 序号查找已检测到的随机路线控制器索引。
 *
 * @param[in] token 控制器 targetname 或 1-based 数字序号。
 * @return          控制器索引（0..count-1），未找到返回 -1。
 */
int STR_Route_FindCtrl(const char[] token)
{
    if (token[0] == '\0')
        return -1;

    for (int i = 0; i < g_iRouteCtrlCount; i++)
    {
        if (StrEqual(g_sRouteCtrlName[i], token, false))
            return i;
    }

    int idx = 0;
    int consumed = StringToIntEx(token, idx);
    if (consumed > 0 && consumed == strlen(token) && idx >= 1 && idx <= g_iRouteCtrlCount)
    {
        return idx - 1;
    }
    return -1;
}

/**
 * @brief 按 1-based 序号、输出名（如 OnCase02 / Case02 / OnLessThan）、Case 值或标签子串查找分支索引。
 *
 * @param[in] ctrlIdx 控制器索引。
 * @param[in] token   分支标识字符串。
 * @return            分支索引（0..branchCount-1），未找到返回 -1。
 */
int STR_Route_FindBranch(int ctrlIdx, const char[] token)
{
    if (ctrlIdx < 0 || ctrlIdx >= g_iRouteCtrlCount || token[0] == '\0')
        return -1;

    int bCount = g_iRouteCtrlBranchCount[ctrlIdx];

    // 1. 精确匹配输出名（OnCase02 / OnLessThan）或去掉 "On" 前缀（Case02 / LessThan）
    for (int b = 0; b < bCount; b++)
    {
        if (StrEqual(g_sRouteBranchOut[ctrlIdx][b], token, false))
            return b;
        if (strncmp(g_sRouteBranchOut[ctrlIdx][b], "On", 2, false) == 0
            && StrEqual(g_sRouteBranchOut[ctrlIdx][b][2], token, false))
            return b;
    }

    // 2. 精确匹配 Case 值（例如 "1".."4"）
    for (int b = 0; b < bCount; b++)
    {
        if (g_sRouteBranchCaseVal[ctrlIdx][b][0] != '\0'
            && StrEqual(g_sRouteBranchCaseVal[ctrlIdx][b], token, false))
            return b;
    }

    // 3. 按 1-based 分支序号匹配
    int idx = 0;
    int consumed = StringToIntEx(token, idx);
    if (consumed > 0 && consumed == strlen(token) && idx >= 1 && idx <= bCount)
    {
        return idx - 1;
    }

    // 4. 按分支摘要标签子串模糊匹配（例如 "Path_B" / "relay_hallway_close"）
    for (int b = 0; b < bCount; b++)
    {
        if (StrContains(g_sRouteBranchLabel[ctrlIdx][b], token, false) != -1)
            return b;
    }

    return -1;
}

//=============================================================================
// 调试辅助：全部 logic_relay 扫描与触发（保持兼容）
//=============================================================================

/**
 * @brief 扫描当前地图所有具有 targetname 的 logic_relay 实体并去重（仅用于调试子菜单）。
 *
 * @return 扫描到的唯一 logic_relay 数量。
 */
int STR_ScanMapRelays()
{
    g_iRelayCount = 0;
    int ent = -1;
    char name[STR_RELAY_NAME_LEN];
    while ((ent = FindEntityByClassname(ent, "logic_relay")) != -1)
    {
        if (!IsValidEntity(ent))
            continue;
        GetEntPropString(ent, Prop_Data, "m_iName", name, sizeof(name));
        if (name[0] == '\0')
            continue;

        bool duplicated = false;
        for (int i = 0; i < g_iRelayCount; i++)
        {
            if (StrEqual(g_sRelayNames[i], name, false))
            {
                duplicated = true;
                break;
            }
        }
        if (duplicated)
            continue;

        if (g_iRelayCount >= STR_RELAY_MAX)
            break;
        strcopy(g_sRelayNames[g_iRelayCount], STR_RELAY_NAME_LEN, name);
        g_iRelayCount++;
    }
    return g_iRelayCount;
}

/**
 * @brief 触发指定 targetname 的所有 logic_relay（与 ent_fire 行为一致）。
 *
 * @param[in] relayName relay 的 targetname（忽略大小写）。
 * @return              true 表示找到并触发了至少一个 relay，false 表示未找到。
 */
bool STR_TriggerRelay(const char[] relayName)
{
    if (relayName[0] == '\0')
        return false;

    bool found = false;
    int ent = -1;
    char name[STR_RELAY_NAME_LEN];
    while ((ent = FindEntityByClassname(ent, "logic_relay")) != -1)
    {
        if (!IsValidEntity(ent))
            continue;
        GetEntPropString(ent, Prop_Data, "m_iName", name, sizeof(name));
        if (StrEqual(name, relayName, false))
        {
            AcceptEntityInput(ent, "Trigger");
            found = true;
        }
    }
    return found;
}

//=============================================================================
// 游戏内菜单（随机路线主菜单 / 分支选择菜单 / 全部 Relay 调试菜单）
//=============================================================================

/**
 * @brief 获取控制器类型的简短展示名。
 *
 * @param[in]  type   控制器类型枚举。
 * @param[out] buffer 输出名称缓冲。
 * @param[in]  maxLen 缓冲最大长度。
 */
void STR_Route_GetCtrlTypeLabel(RouteCtrlType type, char[] buffer, int maxLen)
{
    switch (type)
    {
        case ROUTE_CTRL_CASE:          strcopy(buffer, maxLen, "case");
        case ROUTE_CTRL_COMPARE:       strcopy(buffer, maxLen, "compare");
        case ROUTE_CTRL_VERSUS_RANDOM: strcopy(buffer, maxLen, "vs_rand");
        case ROUTE_CTRL_BRANCH:        strcopy(buffer, maxLen, "branch");
        default:                       strcopy(buffer, maxLen, "route");
    }
}

/**
 * @brief 获取客户端点击模式的简短展示文本。
 *
 * @param[in]  mode   点击模式枚举。
 * @param[out] buffer 输出文本缓冲。
 * @param[in]  maxLen 缓冲最大长度。
 */
void STR_Route_GetClickModeLabel(RouteClickMode mode, char[] buffer, int maxLen)
{
    switch (mode)
    {
        case ROUTE_MODE_FIRE_AND_PIN: strcopy(buffer, maxLen, "立即触发 + 开局固定");
        case ROUTE_MODE_PIN_ONLY:     strcopy(buffer, maxLen, "仅开局固定(重开生效)");
        case ROUTE_MODE_FIRE_ONLY:    strcopy(buffer, maxLen, "仅立即触发");
        default:                      strcopy(buffer, maxLen, "立即触发 + 开局固定");
    }
}

/**
 * @brief 打开随机路线控制器列表菜单。
 * 打开时确保当前地图 BSP 实体图谱已解析，并在聊天框输出检测到的随机路线控制器摘要。
 *
 * @param[in] client 客户端索引。
 */
void STR_OpenRelayRouteMenu(int client)
{
    int count = STR_Route_EnsureScanned();

    if (count == 0)
    {
        STR_PrintMessageToClient(client, "当前地图(%s)未检测到随机路线控制器", g_sRouteCachedMap);
    }
    else
    {
        STR_PrintMessageToClient(client, "当前地图(%s)检测到 %d 个随机路线控制器:", g_sRouteCachedMap, count);
        for (int i = 0; i < count; i++)
        {
            char typeStr[16];
            STR_Route_GetCtrlTypeLabel(g_eRouteCtrlType[i], typeStr, sizeof(typeStr));
            if (g_iRouteCtrlPinned[i] >= 0)
            {
                int pb = g_iRouteCtrlPinned[i];
                STR_PrintMessageToClient(client, "[%d] %s (%s, %d分支) [已固定: %s -> %s]",
                    i + 1, g_sRouteCtrlName[i], typeStr, g_iRouteCtrlBranchCount[i],
                    g_sRouteBranchOut[i][pb], g_sRouteBranchLabel[i][pb]);
            }
            else
            {
                STR_PrintMessageToClient(client, "[%d] %s (%s, %d分支)",
                    i + 1, g_sRouteCtrlName[i], typeStr, g_iRouteCtrlBranchCount[i]);
            }
        }
    }

    Menu menu = CreateMenu(MenuHandler_RouteMain);
    SetMenuTitle(menu, "随机路线控制 [%s] (共 %d 个)", g_sRouteCachedMap, count);

    char info[32];
    char display[128];
    for (int i = 0; i < count; i++)
    {
        FormatEx(info, sizeof(info), "ctrl:%d", i);
        if (g_iRouteCtrlPinned[i] >= 0)
        {
            int pb = g_iRouteCtrlPinned[i];
            FormatEx(display, sizeof(display), "%s [固定: %s]",
                g_sRouteCtrlName[i], g_sRouteBranchOut[i][pb]);
        }
        else
        {
            FormatEx(display, sizeof(display), "%s (%d分支)",
                g_sRouteCtrlName[i], g_iRouteCtrlBranchCount[i]);
        }
        AddMenuItem(menu, info, display);
    }

    if (g_bRouteHasAnyPin)
    {
        AddMenuItem(menu, "unpin_all", "解除全部路线固定");
    }
    AddMenuItem(menu, "all_relays", "查看全部 Relay (调试)");
    AddMenuItem(menu, "close", "< 返回");
    DisplayMenu(menu, client, MENU_TIME_FOREVER);
}

/**
 * @brief 随机路线主菜单（控制器列表）处理器。
 *
 * @param[in] menu   菜单句柄。
 * @param[in] action 菜单动作。
 * @param[in] param1 客户端索引。
 * @param[in] param2 选中项索引或取消原因。
 * @return           0。
 */
public int MenuHandler_RouteMain(Menu menu, MenuAction action, int param1, int param2)
{
    int client = param1;

    if (action == MenuAction_Select)
    {
        char info[32];
        if (!GetMenuItem(menu, param2, info, sizeof(info)))
            return 0;

        if (StrEqual(info, "close"))
        {
            STR_OpenSegmentReplayMenu(client);
            return 0;
        }
        else if (StrEqual(info, "unpin_all"))
        {
            STR_Route_UnpinAll();
            STR_PrintMessageToClient(client, "已解除当前地图全部路线固定");
            STR_OpenRelayRouteMenu(client);
            return 0;
        }
        else if (StrEqual(info, "all_relays"))
        {
            STR_OpenAllRelaysDebugMenu(client);
            return 0;
        }
        else if (strncmp(info, "ctrl:", 5) == 0)
        {
            int ctrlIdx = StringToInt(info[5]);
            if (ctrlIdx >= 0 && ctrlIdx < g_iRouteCtrlCount)
            {
                STR_OpenRouteBranchMenu(client, ctrlIdx, 0);
            }
            return 0;
        }
    }
    else if (action == MenuAction_End)
    {
        delete menu;
    }
    return 0;
}

/**
 * @brief 打开单个随机路线控制器的分支选择菜单。
 *
 * @param[in] client    客户端索引。
 * @param[in] ctrlIdx   控制器索引。
 * @param[in] firstItem 起始分页项索引（用于操作后停留在当前页）。
 */
void STR_OpenRouteBranchMenu(int client, int ctrlIdx, int firstItem = 0)
{
    if (ctrlIdx < 0 || ctrlIdx >= g_iRouteCtrlCount)
    {
        STR_OpenRelayRouteMenu(client);
        return;
    }

    g_iRouteMenuCtrl[client] = ctrlIdx;

    char modeStr[48];
    STR_Route_GetClickModeLabel(g_eRouteClickMode[client], modeStr, sizeof(modeStr));

    char drvStr[64];
    if (g_eRouteCtrlDriver[ctrlIdx] == ROUTE_DRIVER_LDQ && g_iRouteCtrlLdqCount[ctrlIdx] > 0)
        FormatEx(drvStr, sizeof(drvStr), "LDQ:%s", g_sRouteCtrlLdqNames[ctrlIdx][0]);
    else
        strcopy(drvStr, sizeof(drvStr), "PickRandom");

    Menu menu = CreateMenu(MenuHandler_RouteBranch);
    SetMenuTitle(menu, "路线: %s (%s)\n模式: %s", g_sRouteCtrlName[ctrlIdx], drvStr, modeStr);

    char display[128];
    char info[32];

    FormatEx(display, sizeof(display), "切换模式: [%s]", modeStr);
    AddMenuItem(menu, "toggle_mode", display);

    int bCount = g_iRouteCtrlBranchCount[ctrlIdx];
    for (int b = 0; b < bCount; b++)
    {
        FormatEx(info, sizeof(info), "branch:%d", b);
        FormatEx(display, sizeof(display), "%s%s: %s",
            (g_iRouteCtrlPinned[ctrlIdx] == b) ? "[固定] " : "",
            g_sRouteBranchOut[ctrlIdx][b], g_sRouteBranchLabel[ctrlIdx][b]);
        AddMenuItem(menu, info, display);
    }

    if (g_hRouteCtrlAllTemplateTargets[ctrlIdx] != null
        && g_hRouteCtrlAllTemplateTargets[ctrlIdx].Length > 0)
    {
        AddMenuItem(menu, "openall", "清除全部模板阻挡 (全开)");
    }

    if (g_iRouteCtrlPinned[ctrlIdx] >= 0)
    {
        AddMenuItem(menu, "unpin", "取消此路线固定");
    }

    AddMenuItem(menu, "back", "< 返回路线列表");

    if (firstItem > 0)
        DisplayMenuAtItem(menu, client, firstItem, MENU_TIME_FOREVER);
    else
        DisplayMenu(menu, client, MENU_TIME_FOREVER);
}

/**
 * @brief 单个随机路线控制器的分支选择菜单处理器。
 *
 * @param[in] menu   菜单句柄。
 * @param[in] action 菜单动作。
 * @param[in] param1 客户端索引。
 * @param[in] param2 选中项索引或取消原因。
 * @return           0。
 */
public int MenuHandler_RouteBranch(Menu menu, MenuAction action, int param1, int param2)
{
    int client = param1;

    if (action == MenuAction_Select)
    {
        char info[32];
        if (!GetMenuItem(menu, param2, info, sizeof(info)))
            return 0;

        int ctrlIdx = g_iRouteMenuCtrl[client];
        int pageStart = (param2 / STR_ROUTE_PAGE_SIZE) * STR_ROUTE_PAGE_SIZE;

        if (StrEqual(info, "back"))
        {
            STR_OpenRelayRouteMenu(client);
            return 0;
        }
        else if (StrEqual(info, "toggle_mode"))
        {
            int nextMode = (view_as<int>(g_eRouteClickMode[client]) + 1) % 3;
            g_eRouteClickMode[client] = view_as<RouteClickMode>(nextMode);
            STR_OpenRouteBranchMenu(client, ctrlIdx, 0);
            return 0;
        }
        else if (StrEqual(info, "openall"))
        {
            int killed = STR_Route_CleanupTemplates(ctrlIdx);
            STR_PrintMessageToClient(client, "已清除 %s 的全部模板阻挡 (移除 %d 个实体)",
                g_sRouteCtrlName[ctrlIdx], killed);
            STR_OpenRouteBranchMenu(client, ctrlIdx, pageStart);
            return 0;
        }
        else if (StrEqual(info, "unpin"))
        {
            STR_Route_PinBranch(ctrlIdx, -1);
            STR_PrintMessageToClient(client, "已取消固定: %s", g_sRouteCtrlName[ctrlIdx]);
            STR_OpenRouteBranchMenu(client, ctrlIdx, 0);
            return 0;
        }
        else if (strncmp(info, "branch:", 7) == 0)
        {
            int bIdx = StringToInt(info[7]);
            if (ctrlIdx >= 0 && ctrlIdx < g_iRouteCtrlCount
                && bIdx >= 0 && bIdx < g_iRouteCtrlBranchCount[ctrlIdx])
            {
                RouteClickMode mode = g_eRouteClickMode[client];
                if (mode == ROUTE_MODE_FIRE_AND_PIN)
                {
                    STR_Route_PinBranch(ctrlIdx, bIdx);
                    bool fired = STR_Route_FireBranchNow(ctrlIdx, bIdx);
                    STR_PrintMessageToClient(client, "已%s并固定 [%s -> %s: %s] (重开将自动生效)",
                        fired ? "触发" : "设置",
                        g_sRouteCtrlName[ctrlIdx],
                        g_sRouteBranchOut[ctrlIdx][bIdx],
                        g_sRouteBranchLabel[ctrlIdx][bIdx]);
                }
                else if (mode == ROUTE_MODE_PIN_ONLY)
                {
                    STR_Route_PinBranch(ctrlIdx, bIdx);
                    STR_PrintMessageToClient(client, "已固定 [%s -> %s: %s] (重开本局后自动生效)",
                        g_sRouteCtrlName[ctrlIdx],
                        g_sRouteBranchOut[ctrlIdx][bIdx],
                        g_sRouteBranchLabel[ctrlIdx][bIdx]);
                }
                else
                {
                    if (STR_Route_FireBranchNow(ctrlIdx, bIdx))
                    {
                        STR_PrintMessageToClient(client, "已立即触发 [%s -> %s: %s]",
                            g_sRouteCtrlName[ctrlIdx],
                            g_sRouteBranchOut[ctrlIdx][bIdx],
                            g_sRouteBranchLabel[ctrlIdx][bIdx]);
                    }
                    else
                    {
                        STR_PrintMessageToClient(client, "触发失败: %s -> %s",
                            g_sRouteCtrlName[ctrlIdx], g_sRouteBranchOut[ctrlIdx][bIdx]);
                    }
                }
            }
            STR_OpenRouteBranchMenu(client, ctrlIdx, pageStart);
            return 0;
        }
    }
    else if (action == MenuAction_End)
    {
        delete menu;
    }
    return 0;
}

/**
 * @brief 打开当前地图全部具名 logic_relay 的调试菜单（保留用于手动排查非路线 Relay）。
 *
 * @param[in] client 客户端索引。
 */
void STR_OpenAllRelaysDebugMenu(int client)
{
    int count = STR_ScanMapRelays();
    STR_PrintMessageToClient(client, "[调试] 当前地图共扫描到 %d 个具名 logic_relay", count);

    Menu menu = CreateMenu(MenuHandler_AllRelaysDebug);
    SetMenuTitle(menu, "全部 logic_relay (调试, 共 %d 个)", count);
    for (int i = 0; i < count; i++)
    {
        AddMenuItem(menu, g_sRelayNames[i], g_sRelayNames[i]);
    }
    AddMenuItem(menu, "back", "< 返回随机路线菜单");
    DisplayMenu(menu, client, MENU_TIME_FOREVER);
}

/**
 * @brief 全部 logic_relay 调试菜单处理器。
 *
 * @param[in] menu   菜单句柄。
 * @param[in] action 菜单动作。
 * @param[in] param1 客户端索引。
 * @param[in] param2 选中项索引或取消原因。
 * @return           0。
 */
public int MenuHandler_AllRelaysDebug(Menu menu, MenuAction action, int param1, int param2)
{
    int client = param1;

    if (action == MenuAction_Select)
    {
        char info[STR_RELAY_NAME_LEN];
        if (!GetMenuItem(menu, param2, info, sizeof(info)))
            return 0;

        if (StrEqual(info, "back"))
        {
            STR_OpenRelayRouteMenu(client);
            return 0;
        }

        if (STR_TriggerRelay(info))
        {
            STR_PrintMessageToClient(client, "已触发 Relay: %s", info);
        }
        else
        {
            STR_PrintMessageToClient(client, "未找到 Relay: %s", info);
        }
        DisplayMenuAtItem(menu, client, (param2 / STR_ROUTE_PAGE_SIZE) * STR_ROUTE_PAGE_SIZE, MENU_TIME_FOREVER);
    }
    else if (action == MenuAction_End)
    {
        delete menu;
    }
    return 0;
}

//=============================================================================
// 控制台命令与 VScript ConVar 触发接口
//=============================================================================

/**
 * @brief sm_str_route 控制台命令处理器。
 * 支持查看随机路线、立即触发+固定、仅固定、仅触发、解除固定、清除模板阻挡。
 * 用法：
 *   sm_str_route                       — 列出当前地图所有随机路线控制器与分支
 *   sm_str_route <控制器> <分支>        — 立即触发并固定指定分支
 *   sm_str_route pin <控制器> <分支>    — 仅固定指定分支（重开生效）
 *   sm_str_route fire <控制器> <分支>   — 仅立即触发指定分支
 *   sm_str_route unpin [控制器]         — 解除指定或全部路线固定
 *   sm_str_route openall <控制器>       — 清除指定控制器的全部模板阻挡
 *
 * @param[in] client 客户端索引（0 表示服务端控制台）。
 * @param[in] args   命令参数个数。
 * @return           Plugin_Handled。
 */
public Action Cmd_STR_Route(int client, int args)
{
    int count = STR_Route_EnsureScanned();

    if (args == 0)
    {
        ReplyToCommand(client, "[STR] 地图 %s 检测到 %d 个随机路线控制器:", g_sRouteCachedMap, count);
        for (int c = 0; c < count; c++)
        {
            char typeStr[16];
            STR_Route_GetCtrlTypeLabel(g_eRouteCtrlType[c], typeStr, sizeof(typeStr));
            ReplyToCommand(client, "  [%d] %s (%s, 驱动:%s, 固定:%s)",
                c + 1, g_sRouteCtrlName[c], typeStr,
                g_eRouteCtrlDriver[c] == ROUTE_DRIVER_LDQ ? "LDQ" : "Random",
                g_iRouteCtrlPinned[c] >= 0 ? g_sRouteBranchOut[c][g_iRouteCtrlPinned[c]] : "无");

            for (int b = 0; b < g_iRouteCtrlBranchCount[c]; b++)
            {
                ReplyToCommand(client, "      %d) %s -> %s",
                    b + 1, g_sRouteBranchOut[c][b], g_sRouteBranchLabel[c][b]);
            }
        }
        return Plugin_Handled;
    }

    char arg1[64], arg2[64];
    GetCmdArg(1, arg1, sizeof(arg1));

    if (StrEqual(arg1, "unpin", false))
    {
        if (args >= 2)
        {
            GetCmdArg(2, arg2, sizeof(arg2));
            int cIdx = STR_Route_FindCtrl(arg2);
            if (cIdx == -1)
            {
                ReplyToCommand(client, "[STR] 未找到路线控制器: %s", arg2);
                return Plugin_Handled;
            }
            STR_Route_PinBranch(cIdx, -1);
            ReplyToCommand(client, "[STR] 已解除路线固定: %s", g_sRouteCtrlName[cIdx]);
        }
        else
        {
            STR_Route_UnpinAll();
            ReplyToCommand(client, "[STR] 已解除当前地图全部路线固定");
        }
        return Plugin_Handled;
    }

    if (StrEqual(arg1, "openall", false))
    {
        if (args < 2)
        {
            ReplyToCommand(client, "[STR] 用法: sm_str_route openall <控制器>");
            return Plugin_Handled;
        }
        GetCmdArg(2, arg2, sizeof(arg2));
        int cIdx = STR_Route_FindCtrl(arg2);
        if (cIdx == -1)
        {
            ReplyToCommand(client, "[STR] 未找到路线控制器: %s", arg2);
            return Plugin_Handled;
        }
        int killed = STR_Route_CleanupTemplates(cIdx);
        ReplyToCommand(client, "[STR] 已清除 %s 全部模板阻挡 (移除 %d 个实体)", g_sRouteCtrlName[cIdx], killed);
        return Plugin_Handled;
    }

    bool doPin = true;
    bool doFire = true;
    char ctrlTok[64], branchTok[64];

    if (StrEqual(arg1, "pin", false))
    {
        if (args < 3)
        {
            ReplyToCommand(client, "[STR] 用法: sm_str_route pin <控制器> <分支>");
            return Plugin_Handled;
        }
        doPin = true;
        doFire = false;
        GetCmdArg(2, ctrlTok, sizeof(ctrlTok));
        GetCmdArg(3, branchTok, sizeof(branchTok));
    }
    else if (StrEqual(arg1, "fire", false))
    {
        if (args < 3)
        {
            ReplyToCommand(client, "[STR] 用法: sm_str_route fire <控制器> <分支>");
            return Plugin_Handled;
        }
        doPin = false;
        doFire = true;
        GetCmdArg(2, ctrlTok, sizeof(ctrlTok));
        GetCmdArg(3, branchTok, sizeof(branchTok));
    }
    else
    {
        if (args < 2)
        {
            ReplyToCommand(client, "[STR] 用法: sm_str_route [pin|fire] <控制器> <分支> | unpin | openall <控制器>");
            return Plugin_Handled;
        }
        strcopy(ctrlTok, sizeof(ctrlTok), arg1);
        GetCmdArg(2, branchTok, sizeof(branchTok));
    }

    int cIdx = STR_Route_FindCtrl(ctrlTok);
    if (cIdx == -1)
    {
        ReplyToCommand(client, "[STR] 未找到路线控制器: %s", ctrlTok);
        return Plugin_Handled;
    }
    int bIdx = STR_Route_FindBranch(cIdx, branchTok);
    if (bIdx == -1)
    {
        ReplyToCommand(client, "[STR] 控制器 %s 中未找到分支: %s", g_sRouteCtrlName[cIdx], branchTok);
        return Plugin_Handled;
    }

    if (doPin)  STR_Route_PinBranch(cIdx, bIdx);
    if (doFire) STR_Route_FireBranchNow(cIdx, bIdx);

    ReplyToCommand(client, "[STR] 路线 %s -> %s (%s) [%s%s]",
        g_sRouteCtrlName[cIdx],
        g_sRouteBranchOut[cIdx][bIdx],
        g_sRouteBranchLabel[cIdx][bIdx],
        doFire ? "已触发" : "",
        doPin ? (doFire ? "+已固定" : "已固定") : "");
    return Plugin_Handled;
}

/**
 * @brief VScript 触发随机路线控制的 ConVar 回调（str_trigger_route，自动归零）。
 * 支持格式：
 *   "<控制器>;<分支>"       — 立即触发并固定
 *   "pin;<控制器>;<分支>"   — 仅固定（开局生效）
 *   "fire;<控制器>;<分支>"  — 仅立即触发
 *   "openall;<控制器>"      — 清除指定控制器的全部模板阻挡
 *   "unpin" / "unpin;<控制器>" — 解除全部或指定路线固定
 *
 * @param[in] convar   触发变化的 ConVar 句柄。
 * @param[in] oldValue 修改前的值。
 * @param[in] newValue 修改后的值。
 */
public void ConVarChanged_STR_TriggerRoute(ConVar convar, const char[] oldValue, const char[] newValue)
{
    if (newValue[0] == '\0' || StrEqual(newValue, "0"))
    {
        return;
    }

    STR_Route_EnsureScanned();

    char parts[3][64];
    int n = ExplodeString(newValue, ";", parts, 3, sizeof(parts[]));

    if (n >= 1 && StrEqual(parts[0], "unpin", false))
    {
        if (n >= 2 && parts[1][0] != '\0')
        {
            int cIdx = STR_Route_FindCtrl(parts[1]);
            if (cIdx != -1)
                STR_Route_PinBranch(cIdx, -1);
        }
        else
        {
            STR_Route_UnpinAll();
        }
    }
    else if (n >= 2 && StrEqual(parts[0], "openall", false))
    {
        int cIdx = STR_Route_FindCtrl(parts[1]);
        if (cIdx != -1)
            STR_Route_CleanupTemplates(cIdx);
        else
            PrintToServer("[STR] Route controller not found: %s", parts[1]);
    }
    else if (n >= 3 && (StrEqual(parts[0], "pin", false) || StrEqual(parts[0], "fire", false)))
    {
        int cIdx = STR_Route_FindCtrl(parts[1]);
        int bIdx = (cIdx != -1) ? STR_Route_FindBranch(cIdx, parts[2]) : -1;
        if (cIdx != -1 && bIdx != -1)
        {
            if (StrEqual(parts[0], "pin", false))
                STR_Route_PinBranch(cIdx, bIdx);
            else
                STR_Route_FireBranchNow(cIdx, bIdx);
        }
        else
        {
            PrintToServer("[STR] Route target not found: %s;%s", parts[1], parts[2]);
        }
    }
    else if (n == 2)
    {
        int cIdx = STR_Route_FindCtrl(parts[0]);
        int bIdx = (cIdx != -1) ? STR_Route_FindBranch(cIdx, parts[1]) : -1;
        if (cIdx != -1 && bIdx != -1)
        {
            STR_Route_PinBranch(cIdx, bIdx);
            STR_Route_FireBranchNow(cIdx, bIdx);
        }
        else
        {
            PrintToServer("[STR] Route target not found: %s;%s", parts[0], parts[1]);
        }
    }

    SetConVarString(convar, "0");
}

/**
 * @brief VScript 触发指定 logic_relay 的 ConVar 回调（str_trigger_relay，自动归零）。
 * 保持向后兼容，供 VScript 调用 ST_STR_Relay() 同步触发单个 Relay。
 *
 * @param[in] convar   触发变化的 ConVar 句柄。
 * @param[in] oldValue 修改前的值。
 * @param[in] newValue 修改后的值（目标 Relay 的 targetname）。
 */
public void ConVarChanged_STR_TriggerRelay(ConVar convar, const char[] oldValue, const char[] newValue)
{
    if (newValue[0] != '\0' && !StrEqual(newValue, "0"))
    {
        if (!STR_TriggerRelay(newValue))
        {
            PrintToServer("[STR] Relay not found: %s", newValue);
        }
    }
    SetConVarString(convar, "0");
}

/**
 * @brief sm_str_fire 命令处理器。
 * 向任意实体（包括非网络化逻辑实体，支持末尾 '*' 通配符）发送任意 Input。
 * 格式：sm_str_fire <targetname> <input> [param]
 *
 * @param[in] client 客户端索引（0 表示服务端控制台）。
 * @param[in] args   命令参数个数。
 * @return           Plugin_Handled。
 */
public Action Cmd_STR_Fire(int client, int args)
{
    if (args < 2)
    {
        ReplyToCommand(client, "[STR] 用法: sm_str_fire <targetname> <input> [param]");
        return Plugin_Handled;
    }

    char target[64];
    char input[64];
    char param[128];
    GetCmdArg(1, target, sizeof(target));
    GetCmdArg(2, input, sizeof(input));
    if (args >= 3)
    {
        GetCmdArg(3, param, sizeof(param));
    }

    if (STR_FireInput(target, input, param))
    {
        ReplyToCommand(client, "[STR] EntFire %s %s %s", target, input, param);
    }
    else
    {
        ReplyToCommand(client, "[STR] 未找到实体: %s", target);
    }
    return Plugin_Handled;
}
