#if defined _l4d2_route_control_included
    #endinput
#endif
#define _l4d2_route_control_included

/**
 * @brief 为指定客户端打开随机路线控制主菜单。
 *
 * @param[in] client 客户端索引（1 到 MaxClients）。
 */
native void RouteControl_OpenMenu(int client);

/**
 * @brief 固定当前地图指定随机路线控制器的目标分支（开局自动生效）。
 *
 * @param[in] controller 路线控制器 targetname 或 1-based 序号字符串。
 * @param[in] branch     目标分支标识（1-based 序号、输出名、Case 值或标签子串）。
 * @return               true 表示找到并成功固定，false 表示未找到控制器或分支。
 */
native bool RouteControl_PinBranch(const char[] controller, const char[] branch);

/**
 * @brief 立即触发当前地图指定随机路线控制器的目标分支。
 *
 * @param[in] controller 路线控制器 targetname 或 1-based 序号字符串。
 * @param[in] branch     目标分支标识（1-based 序号、输出名、Case 值或标签子串）。
 * @return               true 表示成功触发，false 表示未找到控制器或分支或触发失败。
 */
native bool RouteControl_FireBranch(const char[] controller, const char[] branch);

/**
 * @brief 清除指定路线控制器下所有 point_template 生成的阻挡实体。
 *
 * @param[in] controller 路线控制器 targetname 或 1-based 序号字符串。
 * @return               实际移除的实体数量；若控制器不存在则返回 -1。
 */
native int RouteControl_OpenAll(const char[] controller);

/**
 * @brief 解除当前地图指定控制器或全部控制器的路线固定状态。
 *
 * @param[in] controller 路线控制器 targetname 或序号字符串；为空字符串时解除全部固定。
 */
native void RouteControl_Unpin(const char[] controller = "");

public SharedPlugin __pl_l4d2_route_control =
{
    name = "l4d2_route_control",
    file = "l4d2_route_control.smx",
#if defined REQUIRE_PLUGIN
    required = 1,
#else
    required = 0,
#endif
};

#if !defined REQUIRE_PLUGIN
/**
 * @brief 声明 l4d2_route_control 的所有 Native 为可选依赖。
 */
public void __pl_l4d2_route_control_SetNTVOptional()
{
    MarkNativeAsOptional("RouteControl_OpenMenu");
    MarkNativeAsOptional("RouteControl_PinBranch");
    MarkNativeAsOptional("RouteControl_FireBranch");
    MarkNativeAsOptional("RouteControl_OpenAll");
    MarkNativeAsOptional("RouteControl_Unpin");
}
#endif
