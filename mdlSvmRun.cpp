
// mdlSvmRun.cpp
// 支持自动运行SVM程序
#include "mdlSvmRun.h"			// 包含本通用模块的头文件
#include "mdlFileSys.h"			// 调用判断文件是否存在函数 FMFileExist 等
#include "mdlShellExec.h"		// 支持运行外部程序

LPCTSTR mc_szScaleExeFile = TEXT("svm-scale.exe");		// 模块级常量
LPCTSTR mc_szTrainExeFile = TEXT("svm-train.exe");		// 给出LibSVM的各
LPCTSTR mc_szTestExeFile = TEXT("svm-predict.exe");		// 可执行文件名

// 测试一个文件是否存在，若存在返回 true
// 如不存在返回 false 并给出提示 szPromptIfNotExist
// & 表示按引用方式传递，减少开销
bool TestFileExist(tstring &sFile, TCHAR * szPromptIfNotExist)
{
	// FMFileExist 是通用模块 mdlFileSys 中的函数
	if (FMFileExist(sFile.c_str())==1)	// 用 .c_str() 获得字符串首地址
		return true;
	else
	{
		tstring sPrompt = sFile + TEXT("\r\n") + szPromptIfNotExist;
		MsgBox(sPrompt, TEXT("文件不存在"), mb_OK, mb_IconExclamation);
		return false;
	}
}

// 校验 LibSVM 可执行文件是否存在
// 存在返回 true；如不存在，弹出提示信息并返回 false
bool VerifyLibSVMFiles()
{
	// 用 pApp->Path 获得本程序运行所在文件夹，用 FMAddBackSlash 在文件夹字符串后加'\'
	tstring sAppPath = FMAddBackSlash(pApp->Path());	
	if (! TestFileExist(sAppPath + mc_szScaleExeFile, 
		TEXT("归一化可执行文件忘拷啦，请将 svm-scale.exe 拷到本程序运行文件夹中！")) ) 
		return false;
	if (! TestFileExist(sAppPath + mc_szTrainExeFile, 
		TEXT("SVM训练可执行文件忘拷啦，请将 svm-train.exe 拷到本程序运行文件夹中！")) ) 
		return false;
	if (! TestFileExist(sAppPath + mc_szTestExeFile, 
		TEXT("SVM测试可执行文件忘拷啦，请将 svm-predict.exe 拷到本程序运行文件夹中！")) ) 
		return false;

	return true;
}

 
 // 在 szPath 目录下创建一个批处理文件，文件名为 szBatFileName
 // 在批处理文件中写入命令行 sCmdLine，再自动运行此批处理文件，并等待运行结束
 // 成功且批处理运行完返回 true，无法创建批处理文件返回 false
 bool RunBat(TCHAR * szPath, TCHAR * szBatFileName, tstring &sCmdLine)
 {
 	// 构造批处理文件名含全路径 => sBatFile
	tstring sBatFile;
	sBatFile = FMAddBackSlash(szPath);
	sBatFile = sBatFile + szBatFileName;
 	// 向批处理文件中写入命令行 szCmdLine
 	HANDLE hFileBat = EFOpen(sBatFile.c_str(), EF_OpStyle_Output);	
 	if (hFileBat==INVALID_HANDLE_VALUE)	return false;
 	EFPrint(hFileBat, sCmdLine.c_str());	// 写入命令行
 	EFClose(hFileBat);						// 关闭批处理文件
 
 	// 运行批处理文件并等待运行结束
 	// 如在运行时不希望弹出黑屏运行窗口，或使黑屏窗口最大化、最小化、正常显示等
 	// 则请继续为 SERunWaitTerminate 设置第3个参数
 	SERunWaitTerminate(sBatFile.c_str(), true);
 
 	// ***********************************************************************
 	// 如运行后无结果，或运行有问题，请在此处（删除批处理文件前）设置断点，
 	//   然后到对应文件夹中检查此批处理文件和批处理文件中的内容
 	// ***********************************************************************
 	// 删除批处理文件
 	// FMDeleteFiles 是通用模块 mdlFileSys 中的函数
 	FMDeleteFiles(sBatFile.c_str(), true, true, false);
 	return true;
 }
 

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
					tstring &sRetString)
 {
	 // 准备 SVM 可执行文件名（含全路径）
	 tstring sAppPath = FMAddBackSlash(pApp->Path());
	 tstring sSVMExeScale = sAppPath + mc_szScaleExeFile;

	// 准备文件名
	// 将数据文件的文件名部分(不含路径不含扩展名) => szFileNameOnly
	// 路径部分 => szPath，扩展名部分 => szExp
	// FMTrimFileName 是通用模块 mdlFileSys 中的函数
	TCHAR * szPath = NULL, *szExp = NULL;	// szDataFile 中的路径部分、扩展名部分
	TCHAR * szFileNameOnly = FMTrimFileName(szFileData, true, true, &szPath, &szExp);
	tstring sFileDataScale;
	tstring sCmdLine;

	if (szFileDataScaleParam)	// szFileDataScaleParam!=NULL
	{
		// =======================================================================
		// 调用 归一化程序归一化数据
		// svm-scale fileData > fileDataScale

		// 文件名中加 scale 拼接构造出归一化后的文件名 => sFileDataScale
		//  如：C:\\data.txt 变为 C:\\data.scale.txt
		sFileDataScale = szPath;
		sFileDataScale += TEXT("\\");
		sFileDataScale += szFileNameOnly;
		sFileDataScale += TEXT(".scale.");
		sFileDataScale += szExp;		
		// 如果归一化参数文件 szFileDataScaleParam 与此文件名相同，改名（加.data）
		if (_tcscmp(sFileDataScale.c_str(), szFileDataScaleParam)==0)
		{
			sFileDataScale = szPath;
			sFileDataScale += TEXT("\\");
			sFileDataScale += szFileNameOnly;
			sFileDataScale += TEXT(".scale.data.");
			sFileDataScale += szExp;
		}
		// 如果 sFileDataScale 文件已存在，删除此文件
		FMDeleteFiles(sFileDataScale.c_str(), true, true, false);
		// 删除后检查，如果文件仍然存在，说明未删除成功
		if (FMFileExist(sFileDataScale.c_str())==1)	
		{	
			sRetString = TEXT("不能删除之前残留的归一化数据结果文件: ")
				+ sFileDataScale;	// 错误说明
			return false;
		}

		// 准备归一化参数保存到的文件
		if (! fParamReadOrWrite)
		{
			// 重新写新的参数文件
			// 如果 szFileDataScaleParam 已存在，删除此文件
			FMDeleteFiles(szFileDataScaleParam, true, true, false);
			// 删除后检查，如果文件仍然存在，说明未删除成功
			if (FMFileExist(szFileDataScaleParam)==1)	
			{	
				sRetString = TEXT("不能删除以前残留的归一化参数文件: ");
				sRetString = sRetString + szFileDataScaleParam;	// 错误说明
				return false;
			}

			// 生成归一化的命令行，\" 转义表示普通引号；注意空格
			sCmdLine = TEXT("\"") + sSVMExeScale + TEXT("\"  -s  ");
		}
		else
		{
			// 读已有的参数文件
			// 生成归一化的命令行，\" 转义表示普通引号；注意空格
			sCmdLine = TEXT("\"") + sSVMExeScale + TEXT("\"  -r  ");
		}

		// 继续生成归一化的命令行
		sCmdLine = sCmdLine + TEXT("\"") + szFileDataScaleParam + TEXT("\"  ");
		sCmdLine = sCmdLine + TEXT("\"") + szFileData + TEXT("\"  ");
		sCmdLine = sCmdLine + TEXT("> \"") + sFileDataScale + TEXT("\"");

		// 通过批处理文件的方式，运行此命令行，并等待运行结束
		// 批处理文件设为同一目录下的 svmscale.bat （文件名设置为其他名也可）
		if ( ! RunBat(szPath, TEXT("svmscale.bat"), sCmdLine) )
		{	sRetString = TEXT("数据归一化失败！无法在文件夹 ");
			sRetString = sRetString + szPath
				+ TEXT(" 中创建或运行批处理文件: svmscale.bat。")
				+ TEXT("请设置断点后检查此文件的内容。");
			return false;
		}

		// 检查结果文件 sFileDataScale 是否已生成
		if ( FMFileExist( sFileDataScale.c_str() ) != 1 )
		{	sRetString = TEXT("数据归一化失败！未能生成归一化后的结果数据文件: ")
				+ sFileDataScale;
			return false;
		}
	}	
	else// else of if (szFileDataScaleParam)	// szFileDataScaleParam!=NULL
	{
		// 不归一化，直接设置 sFileDataScale 为原数据文件
		sFileDataScale = szFileData;
	}	// end if (szFileDataScaleParam)		// szFileDataScaleParam!=NULL

	// 由 sRetString 返回归一化后的文件的文件名(不归一化时返回原文件名)
	sRetString = sFileDataScale;
	return true;
 }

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
			  tstring &sRetString)
{
	// 准备 SVM 可执行文件名（含全路径）
	tstring sAppPath = FMAddBackSlash(pApp->Path());
	tstring sSVMExeTrain = sAppPath + mc_szTrainExeFile;

	// 检查各文件不能相同
	if (szFileData && szFileModel && _tcscmp(szFileData, szFileModel)==0)
	{
		sRetString = TEXT("特征数据文件和要生成的model文件不能是同一文件。");
		return false;
	}
	if (szFileData && szFileDataScaleParam && _tcscmp(szFileData, szFileDataScaleParam)==0)
	{
		sRetString = TEXT("特征数据文件和归一化参数文件不能是同一文件。");
		return false;
	}
	if (szFileModel && szFileDataScaleParam && _tcscmp(szFileModel, szFileDataScaleParam)==0)
	{
		sRetString = TEXT("要生成的model文件和归一化参数文件不能是同一文件。");
		return false;
	}

	// 准备文件名
	// 将数据文件的文件名部分(不含路径不含扩展名) => szFileNameOnly
	// 路径部分 => szPath，扩展名部分 => szExp
	// FMTrimFileName 是通用模块 mdlFileSys 中的函数
	TCHAR * szPath = NULL, *szExp = NULL;	// szDataFile 中的路径部分、扩展名部分
	TCHAR * szFileNameOnly = FMTrimFileName(szFileData, true, true, &szPath, &szExp);

	tstring sFileDataScale, sCmdLine;
	// 归一化数据，如成功，sFileDataScale 中保存了归一化后的结果数据文件名
	if ( ! SVMScaleData(szFileData, szFileDataScaleParam, false, sFileDataScale) )
	{
		sRetString = sFileDataScale;	// 如失败，sFileDataScale 为出错信息
		return false;
	}

	// =======================================================================
	// 调用 SVM 训练程序训练模型
	// svm-train -v 5 -t 0 fileDataScale
	// svm-train -t 0 fileDataScale fileModel

	// 准备SVM训练的命令行。\" 转义表示普通引号；注意空格
	sCmdLine = TEXT("\"") + sSVMExeTrain + TEXT("\"  ");
	// 在命令行中加 -t 参数：选择核函数
	sCmdLine = sCmdLine + TEXT(" -t ") + Str(iKernelFunc);
	// 若不生成 model 文件，则执行 n-折交叉验证：在命令行中加 -v 参数
	if (szFileModel==NULL)
		sCmdLine = sCmdLine + TEXT(" -v ") + Str(iFold);	// 注意空格
	// 在命令行中加其他参数
	sCmdLine = sCmdLine + TEXT(" ") + szOtherParams + TEXT("  ");
	// 在命令行中加 数据文件文件名：sFileDataScale
	sCmdLine = sCmdLine + TEXT("  \"") + sFileDataScale + TEXT("\"  ");
	// 若生成 model 文件，在命令行中加 model 文件的文件名
	if ( szFileModel != NULL)
		sCmdLine = sCmdLine + TEXT("  \"") + szFileModel + TEXT("\"");

	// 通过批处理文件的方式，运行此命令行，并等待运行结束
	// 批处理文件设为同一目录下的 svmtrain.bat （文件名设置为其他名也可）
	if ( ! RunBat(szPath, TEXT("svmtrain.bat"), sCmdLine) )
	{
		sRetString = TEXT("SVM训练失败！无法在文件夹 ");
		sRetString = sRetString + szPath
			+ TEXT(" 中创建或运行批处理文件: svmtrain.bat。")
			+ TEXT("请设置断点后检查此文件的内容。");
		return false;
	}

	// =======================================================================
	// 显示结果
	tstring sFileResult;
	if (szFileModel==NULL)
	{
		// 不生成 model 文件：检查训练结果文件是否已生成 szFileResult 
		// 例如：data.scale.txt(t=0).training_result
		sFileResult = sFileDataScale + TEXT("(t=") + Str(iKernelFunc)
			+ TEXT( ").training_result" );
		if ( FMFileExist( sFileResult.c_str() ) != 1 )
		{	sRetString = TEXT("SVM训练失败！未能生成训练结果文件: ")
				+ sFileResult;
			return false;
		}
		// 成功：结果文件已生成，由 sRetString 返回结果文件名
		sRetString = sFileResult;
	}
	else	// if (szModelFile==NULL)
	{
		// 检查 model 文件是否已生成
		if ( FMFileExist( szFileModel ) != 1 )
		{	sRetString = TEXT("model文件生成失败！未能生成model文件: ");
			sRetString = sRetString + szFileModel;
			return false;
		}
		// 成功：model 文件已生成，由 sRetString 返回 model 文件名
		sRetString = szFileModel;
	}	// end if (szModelFile==NULL)

	return true;
}


// 运行 SVM 测试并等待程序结束
// szFileData 为特征数据文件的文件名
// szFileModel 为要读取的 model 文件的文件名
// szFileDataScaleParam 为要读取的归一化参数文件，
//   需与训练时的归一化参数文件相同；==NULL 时不归一化
// szFileResult 为测试后要生成的结果文件
// iParamB 为 -b 参数的值
// szOtherParams 为其他参数（命令行字符串）
// 成功返回 true，并由 sRetString 返回结果文件名
// 失败返回 false，并由参数 sRetString 返回失败原因说明
bool SVMPredict(TCHAR * szFileData, 
				TCHAR * szFileModel, 
				TCHAR * szFileDataScaleParam, 
				TCHAR * szFileResult, 
				int iParamB,
				tstring &sRetString)
{
	// 准备 SVM 可执行文件名（含全路径）
	tstring sAppPath = FMAddBackSlash(pApp->Path());
	tstring sSVMExePredict = sAppPath + mc_szTestExeFile;
	
	// 检查各文件不能相同
	if (szFileData && szFileModel && _tcscmp(szFileData, szFileModel)==0)
	{	sRetString = TEXT("特征数据文件和model文件不能是同一文件。");
		return false;
	}
	if (szFileData && szFileDataScaleParam && _tcscmp(szFileData, szFileDataScaleParam)==0)
	{	sRetString = TEXT("特征数据文件和归一化参数文件不能是同一文件。");
		return false;
	}
	if (szFileData && szFileResult && _tcscmp(szFileData, szFileResult)==0)
	{	sRetString = TEXT("特征数据文件和结果文件不能是同一文件。");
		return false;
	}
	if (szFileModel && szFileDataScaleParam && _tcscmp(szFileModel, szFileDataScaleParam)==0)
	{	sRetString = TEXT("model文件和归一化参数文件不能是同一文件。");
		return false;
	}
	if (szFileModel && szFileResult && _tcscmp(szFileModel, szFileResult)==0)
	{	sRetString = TEXT("model文件和结果文件不能是同一文件。");
		return false;
	}
	if (szFileDataScaleParam && szFileResult && _tcscmp(szFileDataScaleParam, szFileResult)==0)
	{	sRetString = TEXT("归一化参数文件和结果文件不能是同一文件。");
		return false;
	}

	// 准备文件名
	// 将数据文件的文件名部分(不含路径不含扩展名) => szFileNameOnly
	// 路径部分 => szPath，扩展名部分 => szExp
	// FMTrimFileName 是通用模块 mdlFileSys 中的函数
	TCHAR * szPath = NULL, *szExp = NULL;	// szDataFile 中的路径部分、扩展名部分
	TCHAR * szFileNameOnly = FMTrimFileName(szFileData, true, true, &szPath, &szExp);
	
	tstring sFileDataScale, sCmdLine;
	// 归一化数据，如成功，sFileDataScale 中保存了归一化后的结果数据文件名
	if ( ! SVMScaleData(szFileData, szFileDataScaleParam, true, sFileDataScale) )
	{	sRetString = sFileDataScale;	// 失败时 sFileDataScale 中为出错信息
		return false;
	}

	// =======================================================================
	// 调用 SVM 测试程序测试模型
	// svm-predict -b 1/0 fileDataScale fileModel fileResult

	// 准备SVM训练的命令行。\" 转义表示普通引号；注意空格
	sCmdLine = TEXT("\"") + sSVMExePredict + TEXT("\"  ");
	if (iParamB>0)
	{	// 在命令行中加 -b 参数：选择核函数
		sCmdLine = sCmdLine + TEXT(" -b ") + Str(iParamB);
	}
	// 在命令行中加 数据文件文件名：sFileDataScale
	sCmdLine = sCmdLine + TEXT("  \"") + sFileDataScale + TEXT("\"  ");
	// 在命令行中加 model 文件的文件名
	sCmdLine = sCmdLine + TEXT("  \"") + szFileModel + TEXT("\"");
	// 在命令行中加 结果 文件的文件名
	sCmdLine = sCmdLine + TEXT("  \"") + szFileResult + TEXT("\"");

	// 通过批处理文件的方式，运行此命令行，并等待运行结束
	// 批处理文件设为同一目录下的 svmpredict.bat （文件名设置为其他名也可）
	if ( ! RunBat(szPath, TEXT("svmpredict.bat"), sCmdLine) )
	{	sRetString = TEXT("SVM测试失败！无法在文件夹 ");
		sRetString = sRetString + szPath
			+ TEXT(" 中创建或运行批处理文件: svmpredict.bat。")
			+ TEXT("请设置断点后检查此文件的内容。");
		return false;
	}

	// =======================================================================
	// 显示结果
	// 检查 结果 文件是否已生成
	if ( FMFileExist( szFileResult ) != 1 )
	{	sRetString = TEXT("SVM测试失败！未能生成结果文件: ");
		sRetString = sRetString + szFileResult;
		return false;
	}

	// 成功：结果 文件已生成，由 sRetString 返回 结果 文件名
	sRetString = szFileResult;

	return true;
}
