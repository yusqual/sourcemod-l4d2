#if defined MENUS_INCLUDED
    #endinput
#endif
#define MENUS_INCLUDED

/**
 * @file STR/Menus.inc
 * @brief STR 主菜单枚举项定义与菜单项辅助添加函数。
 */

/**
 * @brief 主菜单操作枚举。
 */
enum
{
    // 录制前/录制中菜单项
    SEG_Start = 0,
    SEG_Resume,
    SEG_Resume_Now,
    SEG_Pause,
    SEG_GoBack,
    SEG_Play,
    SEG_Stop,
    SEG_EXIT,
    SEG_LoadFromFile,
    Step_Back,
    Step_Forward,
    Rewind,
    Fastforward,
    SEG_Play_Trace,
    SEG_Play_Trace_Close,
    SEG_Play_Trace_PosMap,

    // 回放与编辑菜单项
    MOV_Resume,
    MOV_Resume_Close,
    MOV_NewFrom,
    MOV_Stop,
    MOV_Pause,
    MOV_ContinueFrom,
    MOV_SaveToFile,
    JumpToStart,
    JumpToEnd,
    RewindSpeed_All,
    MOV_Replay2Record,

    // 子菜单与联动入口
    Menu_Debug,
    Menu_RelayRoute
};

/**
 * @brief 将菜单枚举值序列化为字符串 info 并追加到菜单中。
 *
 * @param[in] menu        目标菜单句柄。
 * @param[in] data        菜单项对应的整数枚举值。
 * @param[in] displaystr  菜单项展示给玩家的文本。
 */
public void Menu_AddEnumEntry(Menu menu, any data, const char[] displaystr)
{
    char buf[16];
    IntToString(view_as<int>(data), buf, sizeof(buf));
    menu.AddItem(buf, displaystr);
}
