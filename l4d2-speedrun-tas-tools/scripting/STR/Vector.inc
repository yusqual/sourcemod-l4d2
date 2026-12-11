#if defined VECTOR_INCLUDED
    #endinput
#endif
#define VECTOR_INCLUDED

/**
 * @file STR/Vector.inc
 * @brief 二维/三维向量拷贝、帧数组提取、线性插值与速度分解工具函数。
 */

/**
 * @brief 从帧数据数组的指定偏移处读取三维浮点向量。
 *
 * @param[in]  array   源帧数据数组。
 * @param[in]  index   起始槽位索引（连续读取 3 个 cell）。
 * @param[out] outvec  输出三维向量。
 */
public void GetArrayVector3(const any[] array, int index, float outvec[3])
{
    outvec[0] = view_as<float>(array[index]);
    outvec[1] = view_as<float>(array[index + 1]);
    outvec[2] = view_as<float>(array[index + 2]);
}

/**
 * @brief 从帧数据数组的指定偏移处读取二维浮点向量（如 Pitch / Yaw）。
 *
 * @param[in]  array   源帧数据数组。
 * @param[in]  index   起始槽位索引（连续读取 2 个 cell）。
 * @param[out] outvec  输出二维向量。
 */
public void GetArrayVector2(const any[] array, int index, float outvec[2])
{
    outvec[0] = view_as<float>(array[index]);
    outvec[1] = view_as<float>(array[index + 1]);
}

/**
 * @brief 对两个角度分量执行最短弧度路径的线性插值（自动处理 ±180° 跨越）。
 *
 * @param[in] vecang1  起始角度（度）。
 * @param[in] vecang2  目标角度（度）。
 * @param[in] index    当前步进索引（0 .. points）。
 * @param[in] points   总插值步数（须 > 0）。
 * @return             插值后的角度值（度）。
 */
public float LinearInterPolation(float vecang1, float vecang2, int index, int points)
{
    if (points <= 0)
    {
        return vecang2;
    }

    if (FloatAbs(vecang1 - vecang2) > 180.0)
    {
        if (vecang1 > vecang2)
        {
            vecang2 += 360.0;
        }
        else
        {
            vecang1 += 360.0;
        }
    }

    float unit = (vecang2 - vecang1) / float(points);
    return unit * float(index) + vecang1;
}

/**
 * @brief 对单个坐标分量执行线性插值。
 *
 * @param[in] pos1    起始坐标值。
 * @param[in] pos2    目标坐标值。
 * @param[in] index   当前步进索引（0 .. points）。
 * @param[in] points  总插值步数（须 > 0）。
 * @return            插值后的坐标值。
 */
public float LinearInterPolation_Pos(float pos1, float pos2, int index, int points)
{
    if (points <= 0)
    {
        return pos2;
    }

    float unit = (pos2 - pos1) / float(points);
    return unit * float(index) + pos1;
}

/**
 * @brief 将三维浮点向量写入帧数据数组的指定起始偏移。
 *
 * @param[in]  vector  源三维向量。
 * @param[out] array   目标帧数据数组。
 * @param[in]  index   目标起始槽位索引。
 */
public void CopyVector3ToArray(const float vector[3], any[] array, int index)
{
    array[index] = vector[0];
    array[index + 1] = vector[1];
    array[index + 2] = vector[2];
}

/**
 * @brief 将二维浮点向量写入帧数据数组的指定起始偏移。
 *
 * @param[in]  vector  源二维向量。
 * @param[out] array   目标帧数据数组。
 * @param[in]  index   目标起始槽位索引。
 */
public void CopyVector2ToArray(const float vector[2], any[] array, int index)
{
    array[index] = vector[0];
    array[index + 1] = vector[1];
}

/**
 * @brief 将二维视角（Pitch / Yaw）扩展为三维视角（Roll 置 0.0）。
 *
 * @param[in]  vec2  源二维向量。
 * @param[out] vec3  输出三维向量。
 */
public void CopyVector2ToVector3(const float vec2[2], float vec3[3])
{
    vec3[0] = vec2[0];
    vec3[1] = vec2[1];
    vec3[2] = 0.0;
}

/**
 * @brief 提取三维向量的前两个分量（Pitch / Yaw）至二维向量。
 *
 * @param[in]  vec3  源三维向量。
 * @param[out] vec2  输出二维向量。
 */
public void CopyVector3ToVector2(const float vec3[3], float vec2[2])
{
    vec2[0] = vec3[0];
    vec2[1] = vec3[1];
}

/**
 * @brief 复制三维浮点向量。
 *
 * @param[in]  source  源三维向量。
 * @param[out] dest    目标三维向量。
 */
public void CopyVector3ToVector3(const float source[3], float dest[3])
{
    dest[0] = source[0];
    dest[1] = source[1];
    dest[2] = source[2];
}

/**
 * @brief 将三维浮点向量清零。
 *
 * @param[out] vec3  待清零的三维向量。
 */
public void ZeroVector3(float vec3[3])
{
    vec3[0] = 0.0;
    vec3[1] = 0.0;
    vec3[2] = 0.0;
}

/**
 * @brief 将单轴坐标值按指定网格步长就近对齐。
 *
 * @param[in] pos       原始坐标值。
 * @param[in] gridsize  网格步长（须 > 0）。
 * @return              对齐后的浮点坐标值。
 */
public float SnapValueTo(float pos, int gridsize)
{
    if (gridsize <= 0)
    {
        return pos;
    }

    int roundpos = RoundToNearest(pos);
    int closest = roundpos - (roundpos % gridsize);
    int offset = roundpos - closest;

    if (offset > (gridsize / 2))
    {
        closest += gridsize;
    }
    else if (offset < (-gridsize / 2))
    {
        closest -= gridsize;
    }

    return float(closest);
}

/**
 * @brief 将三维向量各分量按指定网格步长对齐。
 *
 * @param[in,out] pos       待对齐的三维向量。
 * @param[in]     gridsize  网格步长。
 */
public void SnapVectorTo(float pos[3], int gridsize)
{
    pos[0] = SnapValueTo(pos[0], gridsize);
    pos[1] = SnapValueTo(pos[1], gridsize);
    pos[2] = SnapValueTo(pos[2], gridsize);
}

/**
 * @brief 按分量求两个三维向量的逐项最小值。
 *
 * @param[in]  vec1    第一个三维向量。
 * @param[in]  vec2    第二个三维向量。
 * @param[out] output  输出逐分量最小值向量。
 */
public void MinVector(const float vec1[3], const float vec2[3], float output[3])
{
    for (int i = 0; i < 3; ++i)
    {
        output[i] = (vec1[i] < vec2[i]) ? vec1[i] : vec2[i];
    }
}

/**
 * @brief 按分量求两个三维向量的逐项最大值。
 *
 * @param[in]  vec1    第一个三维向量。
 * @param[in]  vec2    第二个三维向量。
 * @param[out] output  输出逐分量最大值向量。
 */
public void MaxVector(const float vec1[3], const float vec2[3], float output[3])
{
    for (int i = 0; i < 3; ++i)
    {
        output[i] = (vec1[i] > vec2[i]) ? vec1[i] : vec2[i];
    }
}

/**
 * @brief 计算三维向量的水平模长（XY）与垂直分量（Z）。
 *
 * @param[in]  vec      输入三维向量。
 * @param[out] xyvalue  水平面 XY 模长。
 * @param[out] zvalue   垂直轴 Z 分量。
 */
public void VectorLength(const float vec[3], float &xyvalue, float &zvalue)
{
    float veccopy[3];
    CopyVector3ToVector3(vec, veccopy);

    zvalue = veccopy[2];
    veccopy[2] = 0.0;

    xyvalue = GetVectorLength(veccopy);
}

/**
 * @brief 获取客户端当前绝对速度的水平模长（XY）与垂直分量（Z）。
 *
 * @param[in]  client   客户端索引。
 * @param[out] xyvalue  水平速度模长。
 * @param[out] zvalue   垂直速度分量。
 */
public void ClientVelocityLength(int client, float &xyvalue, float &zvalue)
{
    float velocity[3];
    GetEntPropVector(client, Prop_Data, "m_vecAbsVelocity", velocity);

    VectorLength(velocity, xyvalue, zvalue);
}
