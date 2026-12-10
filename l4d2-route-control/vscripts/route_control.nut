//Squirrel
// L4D2 Route Control VScript API 封装。完整文档见 l4d2-route-control/docs/guide.md

//====================================================================
// 随机路线控制（同步 — Convars.SetValue → HookConVarChange）
//====================================================================

/**
 * @brief 触发指定 targetname 的地图 logic_relay（同步执行）。
 *
 * @param sRelayName 目标 logic_relay 的 targetname。
 */
::RouteControl_Relay <- function(sRelayName)
{
    if (sRelayName == null || sRelayName == "") return;
    Convars.SetValue("route_trigger_relay", sRelayName);
}

/**
 * @brief 立即触发并固定当前地图指定的随机路线控制器分支（重开后同样自动生效）。
 *
 * @param sController 路线控制器 targetname（如 "case_maze_config"）或 1-based 序号。
 * @param xBranch     分支标识：1-based 序号、输出名（如 "Case02"/"OnLessThan"）、Case 值或标签子串。
 */
::RouteControl_Route <- function(sController, xBranch)
{
    if (sController == null || xBranch == null) return;
    Convars.SetValue("route_trigger_route", sController.tostring() + ";" + xBranch.tostring());
}

/**
 * @brief 仅固定当前地图指定的随机路线分支（不立即触发，下一次重开或到达判定点时自动生效）。
 *
 * @param sController 路线控制器 targetname 或 1-based 序号。
 * @param xBranch     分支标识（序号 / 输出名 / Case 值 / 标签子串）。
 */
::RouteControl_Pin <- function(sController, xBranch)
{
    if (sController == null || xBranch == null) return;
    Convars.SetValue("route_trigger_route", "pin;" + sController.tostring() + ";" + xBranch.tostring());
}

/**
 * @brief 仅立即触发指定随机路线分支（不设置开局固定）。
 *
 * @param sController 路线控制器 targetname 或 1-based 序号。
 * @param xBranch     分支标识（序号 / 输出名 / Case 值 / 标签子串）。
 */
::RouteControl_Fire <- function(sController, xBranch)
{
    if (sController == null || xBranch == null) return;
    Convars.SetValue("route_trigger_route", "fire;" + sController.tostring() + ";" + xBranch.tostring());
}

/**
 * @brief 清除指定路线控制器下所有 point_template 生成的路线阻挡实体（全开路线）。
 *
 * @param sController 路线控制器 targetname 或 1-based 序号。
 */
::RouteControl_OpenAll <- function(sController)
{
    if (sController == null || sController == "") return;
    Convars.SetValue("route_trigger_route", "openall;" + sController.tostring());
}

/**
 * @brief 解除当前地图指定控制器或全部控制器的路线固定状态。
 *
 * @param sController 控制器 targetname 或序号；传 null 或空串表示解除全部固定。
 */
::RouteControl_Unpin <- function(sController = null)
{
    if (sController == null || sController == "")
        Convars.SetValue("route_trigger_route", "unpin");
    else
        Convars.SetValue("route_trigger_route", "unpin;" + sController.tostring());
}

//====================================================================
// 向后兼容旧版 STR VScript 命名别名
//====================================================================

::ST_STR_Relay        <- ::RouteControl_Relay;
::ST_STR_Route        <- ::RouteControl_Route;
::ST_STR_RoutePin     <- ::RouteControl_Pin;
::ST_STR_RouteFire    <- ::RouteControl_Fire;
::ST_STR_RouteOpenAll <- ::RouteControl_OpenAll;
::ST_STR_RouteUnpin   <- ::RouteControl_Unpin;
