#pragma once
#include "BBMPLoad.h"

enum EGLCMFeatType      // 支持的GLCM特征类型
{   
    ASM = 1,            // 能量 (Angular Second Moment)
    Contrast = 2,       // 对比度
    Correlation = 3,    // 相关性
    Variance = 4,       // 方差
    Homogeneity = 5,    // 逆差距 (Homogeneity / Inverse Difference Moment)
    SumAverage = 6,     // 和平均
    SumVar = 7,         // 和方差
    SumEntropy = 8,     // 和熵
    Entropy = 9,        // 熵
    DiffVar = 10,       // 差方差
    DiffEntropy = 11,   // 差熵
    Dissimilarity = 12, // 相异性
    Mean = 13,          // 均值
    ClusterShade = 14,  // 聚类阴影
    ClusterProm = 15,   // 聚类突出 (Cluster Prominence)
    MaxProb = 16,       // 最大概率
    MinProb = 17,       // 最小概率
    Strength = 18,      // 强度 (具体定义视算法实现而定)
    MassX = 19,         // 概率矩阵X方向质量
    MassY = 20          // 概率矩阵Y方向质量
};

#define mcGLCMFeatCount 20 // 支持的GLCM特征总数

#define mcGLCMMatDim 256	// GLCM 矩阵总行数（也是总列数）

class CGLCM
{
public:
    int ParamD;      // 参数 d (默认为1)
    CGLCM();         // 构造函数
    bool SetBitmapFile(TCHAR* bmpFile);
    double GetGLCMFeat(EGLCMFeatType featType);

    // 返回共支持的特征数，即常量 mcGLCMFeatCount;
    // 可基于此限制调用 GetGLCMFeat() 时的参数的最大值
    int GetGLCMFeatCount();

    // 返回某种特征的名称字符串首地址（字符串空间为本类的
    // mFeatNameBuff[] 数组，本类自动维护）
    TCHAR* GetGLCMFeatName(EGLCMFeatType featType);
    int Width();        // 获得图像宽度，在调用 SetBitmapFile 之后有效
    int Height();       // 获得图像高度，在调用 SetBitmapFile 之后有效
    TCHAR* ErrDesp();  // 返回错误信息

private:
    CBBMPLoad mBMPLoad;
    double mGLCMFeats[mcGLCMFeatCount + 1];
    int mMat[mcGLCMMatDim][mcGLCMMatDim];   // GLCM 矩阵结果
    // 数组下标两维均是 0-255，但只使用其中的上三角 + 主对角线的元素
    // ( 行号<=列号，即 第一维 <= 第二维)
    TCHAR mFeatNameBuff[256];               // 用于 GetGLCMFeatName 返回字符串用的空间

    bool CalcGlcmMats();    // 计算GLCM矩阵,存入成员 mMat
    bool CalcFeatures();    // 计算GLCM特征
};