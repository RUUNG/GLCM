#include "resource.h" 
#include "GLCM.h"
#include <math.h>       // log, pow
#include <memory.h>     // memset
#include <stdlib.h>     // abs
#include <vector>       // 使用 vector 管理临时内存
#include <algorithm>    // std::min, std::max

// 定义灰度级数 G=256
#define mcGLCMMatDim 256	

//////////////////////////////////////////////////////////////////////
// 构造函数
//////////////////////////////////////////////////////////////////////
CGLCM::CGLCM()
{
	ParamD = 1;       // 默认参数d=1
	// 清零特征数组
	memset(mGLCMFeats, 0, sizeof(double) * (mcGLCMFeatCount + 1));
	// 清零矩阵数组
	memset(mMat, 0, sizeof(int) * mcGLCMMatDim * mcGLCMMatDim);
}

//////////////////////////////////////////////////////////////////////
// 公有函数
//////////////////////////////////////////////////////////////////////

// 获取特征名称
TCHAR* CGLCM::GetGLCMFeatName(EGLCMFeatType featType)
{
	switch (featType)
	{
		// _tcscpy 就是 strcpy 的 支持 UNICODE 版
	case ASM:           _tcscpy(mFeatNameBuff, TEXT("ASM"));           break;
	case Contrast:      _tcscpy(mFeatNameBuff, TEXT("Contrast"));      break;
	case Correlation:   _tcscpy(mFeatNameBuff, TEXT("Correlation"));   break;
	case Variance:      _tcscpy(mFeatNameBuff, TEXT("Variance"));      break;
	case Homogeneity:   _tcscpy(mFeatNameBuff, TEXT("Homogeneity"));   break;
	case SumAverage:    _tcscpy(mFeatNameBuff, TEXT("SumAverage"));    break;
	case SumVar:        _tcscpy(mFeatNameBuff, TEXT("SumVar"));        break;
	case SumEntropy:    _tcscpy(mFeatNameBuff, TEXT("SumEntropy"));    break;
	case Entropy:       _tcscpy(mFeatNameBuff, TEXT("Entropy"));       break;
	case DiffVar:       _tcscpy(mFeatNameBuff, TEXT("DiffVar"));       break;
	case DiffEntropy:   _tcscpy(mFeatNameBuff, TEXT("DiffEntropy"));   break;
	case Dissimilarity: _tcscpy(mFeatNameBuff, TEXT("Dissimilarity")); break;
	case Mean:          _tcscpy(mFeatNameBuff, TEXT("Mean"));          break;
	case ClusterShade:  _tcscpy(mFeatNameBuff, TEXT("ClusterShade"));  break;
	case ClusterProm:   _tcscpy(mFeatNameBuff, TEXT("ClusterProm"));   break;
	case MaxProb:       _tcscpy(mFeatNameBuff, TEXT("MaxProb"));       break;
	case MinProb:       _tcscpy(mFeatNameBuff, TEXT("MinProb"));       break;
	case Strength:      _tcscpy(mFeatNameBuff, TEXT("Strength"));      break;
	case MassX:         _tcscpy(mFeatNameBuff, TEXT("MassX"));         break;
	case MassY:         _tcscpy(mFeatNameBuff, TEXT("MassY"));         break;
	default:
		_tcscpy(mFeatNameBuff, TEXT("")); // 无此特征，返回空字符串
		break;
	}
	return mFeatNameBuff;
}

// 获取图像宽度
int CGLCM::Width()
{
	return mBMPLoad.Width();
}

// 获取图像高度
int CGLCM::Height()
{
	return mBMPLoad.Height();
}

bool CGLCM::SetBitmapFile(TCHAR* bmpFile)
{
	// 1. 打开 bmp 文件
	bool bl;
	bl = mBMPLoad.LoadBitmapFile(bmpFile);
	if (!bl) return false;

	// 清空特征值，防止多次计算叠加
	memset(mGLCMFeats, 0, sizeof(double) * (mcGLCMFeatCount + 1));

	// 2. 计算 GLCM 矩阵 (统计像素对 + 基础图像统计)
	// 注意：优化后的 CalcGlcmMats 会同时计算 Strength, MassX, MassY
	if (!CalcGlcmMats()) return false;

	// 3. 计算 GLCM 特征 (基于矩阵计算统计量)
	if (!CalcFeatures()) return false;

	return true;
}

double CGLCM::GetGLCMFeat(EGLCMFeatType featType)
{
	// 保留6位小数，四舍五入
	return floor(mGLCMFeats[featType] * 1e6 + 0.5) / 1e6;
}

int CGLCM::GetGLCMFeatCount()
{
	return mcGLCMFeatCount;
}

TCHAR* CGLCM::ErrDesp()
{
	return mBMPLoad.GetErrDesp();
}

//////////////////////////////////////////////////////////////////////
// 私有函数 (已优化部分)
//////////////////////////////////////////////////////////////////////

// 计算灰度共生矩阵 + 图像统计量 (Strength/Mass)
// 优化策略：一次遍历完成所有方向统计和图像矩计算
bool CGLCM::CalcGlcmMats()
{
	unsigned char** pixels = mBMPLoad.GetBMPBytes();
	if (pixels == 0) return false;

	// 1. 初始化 GLCM 矩阵
	memset(mMat, 0, sizeof(int) * mcGLCMMatDim * mcGLCMMatDim);

	// 2. 初始化图像统计变量 (用于 Strength, MassX, MassY)
	double pxlSum = 0;
	double xSum = 0;
	double ySum = 0;

	int bmpWidth = mBMPLoad.Width();
	int bmpHeight = mBMPLoad.Height();
	int d = ParamD; // 缓存步长

	// 3. 单次遍历图像，同时处理4个方向和图像矩
	for (int i = 0; i < bmpHeight; i++)
	{
		unsigned char* rowPtr = pixels[i]; // 缓存行指针，减少解引用

		for (int j = 0; j < bmpWidth; j++)
		{
			unsigned char pxl = rowPtr[j];

			// --- A. 累加图像统计量 (替换原 CalcFeatures 中的最后一部分) ---
			pxlSum += pxl;
			xSum += pxl * (j + 1); // 坐标从1开始
			ySum += pxl * (i + 1);

			// --- B. 计算 GLCM (四个方向) ---
			unsigned char pxlNear;

			// 1. 0度方向 (i, j+d)
			if (j + d < bmpWidth) {
				pxlNear = rowPtr[j + d];
				if (pxl <= pxlNear) mMat[pxl][pxlNear]++;
				else mMat[pxlNear][pxl]++;
			}

			// 2. 90度方向 (i+d, j)
			if (i + d < bmpHeight) {
				pxlNear = pixels[i + d][j];
				if (pxl <= pxlNear) mMat[pxl][pxlNear]++;
				else mMat[pxlNear][pxl]++;
			}

			// 3. 135度方向 (i+d, j+d)
			if (i + d < bmpHeight && j + d < bmpWidth) {
				pxlNear = pixels[i + d][j + d];
				if (pxl <= pxlNear) mMat[pxl][pxlNear]++;
				else mMat[pxlNear][pxl]++;
			}

			// 4. 45度方向 (i+d, j-d)
			if (i + d < bmpHeight && j - d >= 0) {
				pxlNear = pixels[i + d][j - d];
				if (pxl <= pxlNear) mMat[pxl][pxlNear]++;
				else mMat[pxlNear][pxl]++;
			}
		}
	}

	// 4. 处理对角线元素 (因为是对称存储，i==j 时只被加了一次，为了与原逻辑（非对角线被访问两次）权重匹配，需*2)
	// 原代码逻辑：非对角线 if(pxl!=pxlNear) 两次进入分支，对角线 else +=2。
	// 上面的逻辑是对角线只 +1，所以这里补充乘以 2。
	for (int k = 0; k < mcGLCMMatDim; k++) {
		mMat[k][k] *= 2;
	}

	// 5. 存储图像统计特征结果
	mGLCMFeats[Strength] = pxlSum;
	if (pxlSum != 0) {
		mGLCMFeats[MassX] = xSum / pxlSum;
		mGLCMFeats[MassY] = ySum / pxlSum;
	}
	else {
		mGLCMFeats[MassX] = 0;
		mGLCMFeats[MassY] = 0;
	}

	return true;
}

// 计算特征
// 优化策略：合并循环，使用 std::vector 替代 new/delete
bool CGLCM::CalcFeatures()
{
	// 备份 Strength/Mass (这些已经在 CalcGlcmMats 算好了，不要清零)
	double savedStrength = mGLCMFeats[Strength];
	double savedMassX = mGLCMFeats[MassX];
	double savedMassY = mGLCMFeats[MassY];

	// 清零其他特征
	memset(mGLCMFeats, 0, sizeof(double) * (mcGLCMFeatCount + 1));

	// 还原备份
	mGLCMFeats[Strength] = savedStrength;
	mGLCMFeats[MassX] = savedMassX;
	mGLCMFeats[MassY] = savedMassY;

	// 【一】计算总和与极值
	long long sum = 0; // 防止溢出
	int maxVal = -2147483647, minVal = 2147483647;

	for (int i = 0; i < mcGLCMMatDim; i++) {
		for (int j = i; j < mcGLCMMatDim; j++) {
			int count = mMat[i][j];
			if (count == 0) continue;

			int actualCount = (i == j) ? count : count * 2;
			sum += actualCount;

			if (count > maxVal) maxVal = count;
			if (count < minVal) minVal = count;
		}
	}
	if (sum == 0) return false;

	mGLCMFeats[MaxProb] = (double)maxVal / sum;
	mGLCMFeats[MinProb] = (double)minVal / sum;

	// 【二】归一化与主要特征计算
	std::vector<double> matNorm(mcGLCMMatDim * mcGLCMMatDim, 0.0);
	std::vector<double> pXYPlus(2 * mcGLCMMatDim, 0.0); // i+j
	std::vector<double> pXYMinus(mcGLCMMatDim, 0.0);    // |i-j|

	double invSum = 1.0 / sum;

	for (int i = 0; i < mcGLCMMatDim; i++)
	{
		for (int j = i; j < mcGLCMMatDim; j++)
		{
			int count = mMat[i][j];
			if (count == 0) continue;



			double p = (double)count / sum;


			matNorm[i * mcGLCMMatDim + j] = p;
			if (i != j) matNorm[j * mcGLCMMatDim + i] = p;

			// 预计算
			double k_sq = (double)(i - j) * (i - j);
			int k_abs = abs(i - j);
			double p_log = (p > 0) ? -p * log(p) : 0;

			// Pass 1: (i, j)
			mGLCMFeats[ASM] += p * p;
			mGLCMFeats[Entropy] += p_log;
			mGLCMFeats[Contrast] += k_sq * p;
			mGLCMFeats[Dissimilarity] += k_abs * p;
			mGLCMFeats[Homogeneity] += p / (1.0 + k_sq);
			mGLCMFeats[Mean] += i * p;

			pXYPlus[i + j] += p;
			pXYMinus[k_abs] += p;

			// Pass 2: (j, i) - Only if not diagonal
			if (i != j) {
				mGLCMFeats[ASM] += p * p;
				mGLCMFeats[Entropy] += p_log;
				mGLCMFeats[Contrast] += k_sq * p;
				mGLCMFeats[Dissimilarity] += k_abs * p;
				mGLCMFeats[Homogeneity] += p / (1.0 + k_sq);
				mGLCMFeats[Mean] += j * p; // 注意这里是 j * p

				pXYPlus[i + j] += p;
				pXYMinus[k_abs] += p;
			}
		}
	}

	// 【三】基于 pXY 的特征
	double mean = mGLCMFeats[Mean];

	// Sum Average, Sum Entropy
	for (int k = 0; k < 2 * mcGLCMMatDim - 1; k++) {
		if (pXYPlus[k] > 0) {
			mGLCMFeats[SumAverage] += k * pXYPlus[k];
			mGLCMFeats[SumEntropy] -= pXYPlus[k] * log(pXYPlus[k]);
		}
	}

	// Sum Variance
	double sumEnt = mGLCMFeats[SumEntropy]; // 注意：原代码这里用的是 SumEntropy 做减数
	for (int k = 0; k < 2 * mcGLCMMatDim - 1; k++) {
		if (pXYPlus[k] > 0) {
			double diff = k - sumEnt;
			mGLCMFeats[SumVar] += diff * diff * pXYPlus[k];
		}
	}

	// Diff Entropy
	for (int k = 0; k < mcGLCMMatDim; k++) {
		if (pXYMinus[k] > 0) {
			mGLCMFeats[DiffEntropy] -= pXYMinus[k] * log(pXYMinus[k]);
		}
	}

	// Diff Variance
	double constDiffMean = 1.0 / mcGLCMMatDim;
	double tempDiffVar = 0;
	for (int k = 0; k < mcGLCMMatDim; k++) {
		tempDiffVar += (pXYMinus[k] - constDiffMean) * (pXYMinus[k] - constDiffMean);
	}
	mGLCMFeats[DiffVar] = tempDiffVar / (mcGLCMMatDim - 1);

	// 【四】高级统计特征
	for (int i = 0; i < mcGLCMMatDim; i++)
	{
		for (int j = i; j < mcGLCMMatDim; j++)
		{
			double p = matNorm[i * mcGLCMMatDim + j];
			if (p == 0) continue;

			// Pass 1: (i, j)
			double term_i = i - mean;
			double cluster_term = i + j - 2.0 * mean;

			mGLCMFeats[Variance] += term_i * term_i * p;
			mGLCMFeats[ClusterShade] += pow(cluster_term, 3) * p;
			mGLCMFeats[ClusterProm] += pow(cluster_term, 4) * p;
			mGLCMFeats[Correlation] += (i * j * p);

			// Pass 2: (j, i)
			if (i != j) {
				double term_j = j - mean;
				// Variance 对于 j 也要算
				mGLCMFeats[Variance] += term_j * term_j * p;

				// ClusterShade/Prom 和 Correlation 因为 i+j 和 i*j 对称，值一样
				mGLCMFeats[ClusterShade] += pow(cluster_term, 3) * p;
				mGLCMFeats[ClusterProm] += pow(cluster_term, 4) * p;
				mGLCMFeats[Correlation] += (i * j * p);
			}
		}
	}

	// Correlation 归一化
	if (mGLCMFeats[Variance] != 0) {
		mGLCMFeats[Correlation] = (mGLCMFeats[Correlation] - mean * mean) / mGLCMFeats[Variance];
	}

	return true;
}