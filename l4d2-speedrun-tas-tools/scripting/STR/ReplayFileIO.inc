#if defined REPLAYFILEIO_INCLUDED
    #endinput
#endif
#define REPLAYFILEIO_INCLUDED

#include "STAPlayer.inc"
#include "ReplayFrame.inc"

/**
 * @brief 从文件路径中提取纯文件名（不含目录前缀，兼容 / 与 \）。
 *
 * @param[in]  filepath  完整文件路径。
 * @param[out] output    输出文件名缓冲区。
 * @param[in]  maxlen    缓冲区最大长度。
 */
static void ExtractBaseFileName(const char[] filepath, char[] output, int maxlen)
{
    int lastSlash = FindCharInString(filepath, '/', true);
    int lastBackslash = FindCharInString(filepath, '\\', true);
    int splitPos = (lastSlash > lastBackslash) ? lastSlash : lastBackslash;

    if (splitPos != -1)
    {
        strcopy(output, maxlen, filepath[splitPos + 1]);
    }
    else
    {
        strcopy(output, maxlen, filepath);
    }
}

/**
 * @brief 写入 .STR v2 的 16 字节文件头。
 *
 * 布局：[magic:4][version:4][frameLen:4][frameCount:4]。
 *
 * @param[in] file        已以二进制写入模式打开的文件句柄。
 * @param[in] framecount  即将写入的总帧数。
 * @return                true 表示文件头写入成功，false 表示写入失败。
 */
static bool WriteReplayHeaderV2(File file, int framecount)
{
    if (!file.WriteInt32(STR_FILE_MAGIC))
    {
        return false;
    }
    if (!file.WriteInt32(STR_FILE_VERSION))
    {
        return false;
    }
    if (!file.WriteInt32(FRAME_Length))
    {
        return false;
    }
    if (!file.WriteInt32(framecount))
    {
        return false;
    }
    return true;
}

/**
 * @brief 读取并校验 .STR v2 文件头与文件字节完整性。
 *
 * @param[in]  file        已以二进制读取模式打开的文件句柄。
 * @param[in]  filepath    .STR 文件路径（用于 FileSize 字节数校验与日志输出）。
 * @param[out] framecount  校验通过后输出文件内记录的帧数。
 * @param[out] errReason   校验失败时输出中文错误原因说明。
 * @param[in]  errMaxlen   错误原因缓冲区大小。
 * @return                 true 表示文件头与字节长度均合法，false 表示不兼容或损坏。
 */
static bool ReadAndValidateReplayHeaderV2(File file, const char[] filepath, int &framecount, char[] errReason, int errMaxlen)
{
    framecount = 0;
    errReason[0] = '\0';

    int fileSize = FileSize(filepath);
    if (fileSize < STR_FILE_HEADER_BYTES)
    {
        FormatEx(errReason, errMaxlen, "文件长度不足 16 字节或格式版本不兼容（需要 .STR v%d）", STR_FILE_VERSION);
        return false;
    }

    int magic = 0;
    int version = 0;
    int frameLen = 0;
    int count = 0;

    if (!file.ReadInt32(magic) || !file.ReadInt32(version) || !file.ReadInt32(frameLen) || !file.ReadInt32(count))
    {
        FormatEx(errReason, errMaxlen, "读取 .STR 文件头失败");
        return false;
    }

    if (magic != STR_FILE_MAGIC || version != STR_FILE_VERSION || frameLen != FRAME_Length)
    {
        FormatEx(errReason, errMaxlen, "文件格式版本不兼容（需要 .STR v%d、帧长 %d，实际 magic=0x%08X ver=%d len=%d）",
            STR_FILE_VERSION, FRAME_Length, magic, version, frameLen);
        return false;
    }

    if (count <= 0)
    {
        FormatEx(errReason, errMaxlen, "文件帧数无效（framecount=%d）", count);
        return false;
    }

    int bytesPerFrame = FRAME_Length * 4;
    int payloadBytes = fileSize - STR_FILE_HEADER_BYTES;
    if (payloadBytes / bytesPerFrame < count)
    {
        FormatEx(errReason, errMaxlen, "文件数据不完整或已损坏（期望至少 %d 字节，实际 %d 字节）",
            STR_FILE_HEADER_BYTES + count * bytesPerFrame, fileSize);
        return false;
    }

    framecount = count;
    return true;
}

/**
 * @brief 从 .STR v2 文件中加载 Replay 帧数据到指定玩家。
 *
 * 严格校验 16 字节 v2 文件头与文件长度，防止加载旧版 v1 或损坏文件导致错读/崩溃；
 * 加载前会释放玩家原有的帧数组，加载成功后自动校准 StartFrame/EndFrame/StopFrame 边界。
 *
 * @param[in] client    要加载到的目标客户端索引。
 * @param[in] filepath  .STR 文件的完整路径。
 * @return              true 表示加载成功，false 表示打开失败、版本不兼容或数据损坏。
 */
public bool LoadReplayFromFile(int client, const char[] filepath)
{
    File file = OpenFile(filepath, "rb");
    if (file == null)
    {
        return false;
    }

    int framecount = 0;
    char errReason[256];
    if (!ReadAndValidateReplayHeaderV2(file, filepath, framecount, errReason, sizeof(errReason)))
    {
        delete file;
        char baseName[PLATFORM_MAX_PATH];
        ExtractBaseFileName(filepath, baseName, sizeof(baseName));
        LogError("[STR] 加载 \"%s\" 失败：%s", baseName, errReason);
        if (client >= 1 && client <= MaxClients && IsClientInGame(client))
        {
            STR_PrintMessageToClient(client, "加载 \"%s\" 失败：%s", baseName, errReason);
        }
        return false;
    }

    Player_CreateFrameArray(client);
    any frameinfo[FRAME_Length];

    for (int i = 0; i < framecount; ++i)
    {
        if (file.Read(frameinfo, FRAME_Length, 4) != FRAME_Length)
        {
            delete file;
            Player_DeleteRecordFrames(client);
            Player_SetIsFileLoaded(client, false);
            LogError("[STR] 读取 \"%s\" 第 %d 帧时发生意外截断", filepath, i);
            if (client >= 1 && client <= MaxClients && IsClientInGame(client))
            {
                STR_PrintMessageToClient(client, "文件数据读取中断（第 %d 帧），加载已中止", i);
            }
            return false;
        }
        Player_PushFrame(client, frameinfo);
    }

    delete file;

    // 校验 StartFrame / EndFrame / StopFrame 安全边界
    int startFrame = Player_GetStartFrame(client);
    if (startFrame < 0 || startFrame >= framecount)
    {
        Player_SetStartFrame(client, 0);
    }

    int endFrame = Player_GetEndFrame(client);
    if (endFrame <= 0 || endFrame >= framecount)
    {
        Player_SetEndFrame(client, framecount - 1);
    }

    int stopFrame = Player_GetStopFrame(client);
    if (stopFrame <= 0)
    {
        Player_SetStopFrame(client, 99999);
    }

    Player_SetIsFileLoaded(client, true);
    Player_SetPlaybackNeedsStateSync(client, true);

    char filename[PLATFORM_MAX_PATH];
    ExtractBaseFileName(filepath, filename, sizeof(filename));
    Player_SetLoadedFileName(client, filename);

    return true;
}

/**
 * @brief 将玩家的 Replay 帧数据以 .STR v2 格式保存到文件。
 *
 * 文件格式：[16字节 v2 文件头][FRAME_Length * 4 字节/帧 ...]。
 *
 * @param[in] client    数据来源客户端索引。
 * @param[in] filepath  要保存的 .STR 文件完整路径。
 * @return              true 表示保存成功，false 表示无帧数据或文件写入失败。
 */
public bool SaveReplayToFile(int client, const char[] filepath)
{
    int framecount = Player_GetRecordedFramesCount(client);
    if (framecount <= 0)
    {
        return false;
    }

    File file = OpenFile(filepath, "wb");
    if (file == null)
    {
        return false;
    }

    if (!WriteReplayHeaderV2(file, framecount))
    {
        delete file;
        return false;
    }

    any frameinfo[FRAME_Length];
    for (int i = 0; i < framecount; ++i)
    {
        Player_GetFrame(client, i, frameinfo);
        if (!file.Write(frameinfo, FRAME_Length, 4))
        {
            delete file;
            return false;
        }
    }

    delete file;
    return true;
}

/**
 * @brief 将玩家的 Replay 帧数据保存到文件，同时额外输出 X/Y/Z 坐标调试文本。
 *
 * 在调试场景下会在 dirpath 目录额外生成 Pos_x.txt / Pos_y.txt / Pos_z.txt。
 *
 * @param[in] client    数据来源客户端索引。
 * @param[in] filepath  要保存的 .STR 文件路径。
 * @param[in] dirpath   调试坐标文件输出目录。
 * @param[in] filename  文件名（不含扩展名，保留参数以兼容旧调用）。
 * @return              true 表示保存成功，false 表示保存失败。
 */
public bool SaveReplayToFileWithDebug(int client, const char[] filepath, const char[] dirpath, const char[] filename)
{
    if (!SaveReplayToFile(client, filepath))
    {
        return false;
    }

    int framecount = Player_GetRecordedFramesCount(client);
    any frameinfo[FRAME_Length];

    char axisNames[3][16] = { "Pos_x.txt", "Pos_y.txt", "Pos_z.txt" };
    int axisSlots[3] = { FRAME_PosX, FRAME_PosY, FRAME_PosZ };

    for (int axis = 0; axis < 3; ++axis)
    {
        char debugPath[PLATFORM_MAX_PATH];
        FormatEx(debugPath, sizeof(debugPath), "%s/%s", dirpath, axisNames[axis]);
        File debugFile = OpenFile(debugPath, "w");
        if (debugFile != null)
        {
            for (int i = 0; i < framecount; ++i)
            {
                Player_GetFrame(client, i, frameinfo);
                debugFile.WriteLine("%.03f", view_as<float>(frameinfo[axisSlots[axis]]));
            }
            delete debugFile;
        }
    }

    return true;
}

/**
 * @brief 从玩家的 Replay 帧数据中截取闭区间 [frame_start, frame_end] 保存为 .STR v2 文件。
 *
 * @param[in] client       数据来源客户端索引。
 * @param[in] filepath     要保存的目标文件路径。
 * @param[in] frame_start  起始帧索引（含，0 起算）。
 * @param[in] frame_end    结束帧索引（含，须小于总帧数）。
 * @return                 true 表示截取保存成功，false 表示参数越界或写入失败。
 */
public bool SplitReplayToFile(int client, const char[] filepath, int frame_start, int frame_end)
{
    int framecount = Player_GetRecordedFramesCount(client);
    if (frame_start < 0 || frame_end >= framecount || frame_start > frame_end)
    {
        return false;
    }

    File file = OpenFile(filepath, "wb");
    if (file == null)
    {
        return false;
    }

    int newcount = frame_end - frame_start + 1;
    if (!WriteReplayHeaderV2(file, newcount))
    {
        delete file;
        return false;
    }

    any frameinfo[FRAME_Length];
    for (int i = frame_start; i <= frame_end; ++i)
    {
        Player_GetFrame(client, i, frameinfo);
        if (!file.Write(frameinfo, FRAME_Length, 4))
        {
            delete file;
            return false;
        }
    }

    delete file;
    return true;
}

/**
 * @brief 读取并校验 .STR v2 文件头中的总帧数（不加载帧内容）。
 *
 * @param[in] filepath  .STR 文件完整路径。
 * @return              合法文件的帧数，-1 表示打开失败、版本不兼容或文件损坏。
 */
public int GetReplayFileFrameCount(const char[] filepath)
{
    File file = OpenFile(filepath, "rb");
    if (file == null)
    {
        return -1;
    }

    int framecount = 0;
    char errReason[256];
    bool ok = ReadAndValidateReplayHeaderV2(file, filepath, framecount, errReason, sizeof(errReason));
    delete file;

    return ok ? framecount : -1;
}

/**
 * @brief 构建 Replay 文件的完整路径。
 *
 * 路径格式：addons/sourcemod/data/Speedrun Tas Tools/Replays/<地图名>/<文件名>
 *
 * @param[in]  mapname   当前地图名称。
 * @param[in]  filename  文件名（不含目录路径）。
 * @param[out] output    输出完整路径缓冲区。
 * @param[in]  maxlen    缓冲区最大长度。
 */
public void BuildReplayFilePath(const char[] mapname, const char[] filename, char[] output, int maxlen)
{
    BuildPath(Path_SM, output, maxlen, "%s/%s/%s/%s", STR_RootPath, STR_ReplayFolder, mapname, filename);
}

/**
 * @brief 构建指定地图 Replay 目录的完整路径。
 *
 * 路径格式：addons/sourcemod/data/Speedrun Tas Tools/Replays/<地图名>
 *
 * @param[in]  mapname  当前地图名称。
 * @param[out] output   输出目录路径缓冲区。
 * @param[in]  maxlen   缓冲区最大长度。
 */
public void BuildReplayDirPath(const char[] mapname, char[] output, int maxlen)
{
    BuildPath(Path_SM, output, maxlen, "%s/%s/%s", STR_RootPath, STR_ReplayFolder, mapname);
}
