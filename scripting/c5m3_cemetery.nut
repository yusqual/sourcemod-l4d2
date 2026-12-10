//Squirrel
// c5m3_cemetery 墓园随机路线固定工具
//
// 随机机制（来自 BSP 实体解析，无 relay 参与）:
//   logic_auto (OnMapSpawn)
//     → ldq_cemetery (logic_director_query, 查询 Director 愤怒值 1~4)
//     → OutAnger → case_maze_config (logic_case.InValue)
//     → OnCase01~04 → template_Path_A/B/C/D (point_template.ForceSpawn)
//     → 生成 Path_X_clip(玩家墙) + Path_X_navblock(nav阻挡) + Path_X_fence(铁门模型)
//   愤怒值随机 1~4 决定 A~D 哪条路线被铁门封死。
//
// 用法: IncludeScript("c5m3_cemetery"); 后按需调用:
//   MazeOpenAll()     — 清除全部阻挡, 4 条路线全开
//   MazeFixPath(2)    — 强制封堵第 2 条(B)路线, 其余全开 (1=A 2=B 3=C 4=D)
//
// 注意: 需在地图自身随机化(OnMapSpawn I/O, 即 round_start 后)完成之后调用。
//       速通脚本里可在 TimeCode/OnGameEvent 流程中调用。

/**
 * @brief 清除 c5m3_cemetery 墓园迷宫全部四条路线（A/B/C/D）的阻挡实体，使路线全开。
 */
::MazeOpenAll <- function()
{
    foreach (s in ["A", "B", "C", "D"])
    {
        EntFire("Path_" + s + "_clip", "Kill");
        EntFire("Path_" + s + "_navblock", "Kill");
        EntFire("Path_" + s + "_fence", "Kill");
    }
    printl("[c5m3] 已清除全部路线阻挡 (A/B/C/D)");
}

/**
 * @brief 强制封堵 c5m3_cemetery 墓园迷宫的指定路线，其余三条路线保持畅通。
 *
 * @param iPath 路线编号（1=A, 2=B, 3=C, 4=D）。
 */
::MazeFixPath <- function(iPath)
{
    if (iPath < 1 || iPath > 4) return;
    MazeOpenAll();
    local s = "ABCD".slice(iPath - 1, iPath);
    EntFire("template_Path_" + s, "ForceSpawn");
    printl("[c5m3] 已强制封堵路线 " + s);
}
