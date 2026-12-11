#if defined REPLAYFRAME_INCLUDED
    #endinput
#endif
#define REPLAYFRAME_INCLUDED

/**
 * @file STR/ReplayFrame.inc
 * @brief .STR v2 二进制文件头常量、自定义标志位及 20-cell 逐帧数据结构定义。
 */

// .STR v2 二进制文件头魔数与版本（16 字节头：magic + version + frameLen + frameCount）
#define STR_FILE_MAGIC          0x32525453  // "STR2" (Little-Endian)
#define STR_FILE_VERSION        2
#define STR_FILE_HEADER_BYTES   16

// 复用高位的自定义事件标志（与 MR 对齐，注入引擎前剥离）
#define STR_BTN_IDLE            (1 << 26)
#define STR_BTN_TAKEOVER        (1 << 27)
#define STR_BTN_FREE_ANGLE      (1 << 28)
#define STR_BTN_CUSTOM_MASK     (STR_BTN_IDLE | STR_BTN_TAKEOVER | STR_BTN_FREE_ANGLE)

// L4D2 蹲伏状态机位打包（FRAME_DuckState）
#define STR_DUCK_DUCKED         (1 << 0)    // m_bDucked
#define STR_DUCK_DUCKING        (1 << 1)    // m_bDucking
#define STR_DUCK_UNTIL_ONGROUND (1 << 2)    // m_duckUntilOnGround

/**
 * @brief .STR v2 单帧数据槽位枚举（每帧共 FRAME_Length = 20 个 4 字节 cell）。
 */
enum
{
    FRAME_Buttons = 0,
    FRAME_Impulse,
    FRAME_PosX,
    FRAME_PosY,
    FRAME_PosZ,
    FRAME_AngX,
    FRAME_AngY,
    FRAME_VelX,
    FRAME_VelY,
    FRAME_VelZ,
    FRAME_WishVelX,
    FRAME_WishVelY,
    FRAME_WishVelZ,
    FRAME_Seed,
    FRAME_Flags,
    FRAME_DuckState,
    FRAME_DuckTimeMsecs,
    FRAME_MoveType,
    FRAME_ActiveSlot,
    FRAME_Weapon,

    FRAME_Length
};
