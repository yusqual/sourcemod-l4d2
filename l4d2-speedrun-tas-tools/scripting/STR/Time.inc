#if defined TIME_INCLUDED
    #endinput
#endif
#define TIME_INCLUDED

/**
 * @file STR/Time.inc
 * @brief 时间格式化辅助函数。
 */

/**
 * @brief 将秒数格式化为 "MM:SS.mmm" 字符串（如 "01:23.450"）。
 *
 * @param[out] buffer         输出时间字符串缓冲区。
 * @param[in]  buffersize     输出缓冲区大小。
 * @param[in]  timeinseconds  待格式化的时长（秒）。
 */
public void FormatTimeSpan(char[] buffer, int buffersize, float timeinseconds)
{
    int mstime = RoundFloat(timeinseconds * 1000.0);
    if (mstime < 0)
    {
        mstime = 0;
    }

    int minutes = (mstime / 1000) / 60;
    int seconds = (mstime / 1000) % 60;
    int milli = mstime % 1000;

    FormatEx(buffer, buffersize, "%02d:%02d.%03d", minutes, seconds, milli);
}
