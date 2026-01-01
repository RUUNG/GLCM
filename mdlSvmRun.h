
// mdlSvmRun.h
// 支持自动运行SVM程序

#include "BWindows.h"		// 包含基本Windows程序设计的通用模块

// 本通用模块的函数声明

// 测试一个文件是否存在，若存在返回 true
// 如不存在返回 false 并给出提示 szPromptIfNotExist
// & 表示按引用方式传递，减少开销
bool TestFileExist(tstring &sFile, TCHAR * szPromptIfNotExist);

// 校验 LibSVM 可执行文件是否存在
// 存在返回 true；如不存在，弹出提示信息并返回 false
bool VerifyLibSVMFiles();

// 在 szPath 目录下创建一个批处理文件，文件名为 szBatFileName
// 在批处理文件中写入命令行 sCmdLine，再自动运行此批处理文件，并等待运行结束
// 成功且批处理运行完返回 true，无法创建批处理文件返回 false
bool RunBat(TCHAR * szPath, TCHAR * szBatFileName, tstring &sCmdLine);

// 归一化数据文件 szFileData 并等待归一化结束
// szFileDataScaleParam 为归一化参数文件，==NULL 时不归一化
// 如归一化，fParamReadOrWrite=true 时，读参数文件
//           fParamReadOrWrite=false 时，写入新的参数文件（覆盖以前的）
// 成功函数返回 true，并由 sRetString 返回归一化后的结果的文件名；
//   不归一化时，原样返回 szFileData 的文件名
// 失败函数返回 false
bool SVMScaleData(	TCHAR * szFileData,
					TCHAR * szFileDataScaleParam, 
					bool fParamReadOrWrite,
					tstring &sRetString);


// 运行 SVM 训练并等待程序结束
// szFileData 为特征数据文件的文件名
// szFileModel 为要生成的 model 文件的文件名
//   szFileModel != NULL 时，将生成 model 文件，此时不做 n-折交叉验证
//   szFileModel == NULL 时，做 n-折交叉验证
// szFileDataScaleParam 为要保存到的归一化参数文件，==NULL 时不归一化
// iKernelFunc 为要使用的核函数（=0,1,2,3）
// iFold 为要几折交叉验证（仅在 szModelFile == NULL 时有效）
// szOtherParams 为其他参数（命令行字符串）
// 成功返回 true，并由 sRetString 返回结果文件名
//   szModelFile != NULL 时，返回 model 文件的文件名
//   szModelFile == NULL 时，返回 各评价指标结果 文件的文件名
// 失败返回 false，并由参数 sRetString 返回失败原因说明
bool SVMTrain(TCHAR * szFileData, 
			  TCHAR * szFileModel, 
			  TCHAR * szFileDataScaleParam, 
			  int iKernelFunc,
			  int iFold,
			  TCHAR * szOtherParams, 
			  tstring &sRetString);


// 运行 SVM 测试并等待程序结束
// szFileData 为特征数据文件的文件名
// szFileModel 为要读取的 model 文件的文件名
// szFileDataScaleParam 为要读取的归一化参数文件，
//   需与训练时的归一化参数文件相同；==NULL 时不归一化
// szFileResult 为测试后要生成的结果文件
// iParamB 为 -b 参数的值
// 成功返回 true，并由 sRetString 返回结果文件名
// 失败返回 false，并由参数 sRetString 返回失败原因说明
bool SVMPredict(TCHAR * szFileData, 
				TCHAR * szFileModel, 
				TCHAR * szFileDataScaleParam, 
				TCHAR * szFileResult, 
				int iParamB,
				tstring &sRetString);

