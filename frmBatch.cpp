#include "resource.h"
#include "BForm.h"          // 图形界面通用模块基本包含文件
#include "mdlOpenSaveDlg.h" // 支持打开/另存为对话框
#include "mdlFileSys.h"     // 支持列出目录下的所有文件 FMListFilesAPI 等
#include "mdlPathDlg.h"     // 支持浏览文件夹对话框
#include "mdlShellExec.h"   // 支持运行外部程序
#include "GLCM.h"           // 支持计算 GLCM 特征值
#include "mdlSvmRun.h"      // 支持调用 LibSVM
#include "BADO.h"           // 数据库功能：保持 "BADO.h" 在所有其他包含文件的最后

// 全局变量定义
CBForm frmBatch(ID_frmBatch);
bool m_fCancelSign = false; // 是否中途取消标志

// 函数声明
void EventsMapfrmBatch();

// ===========================================================================
// 事件处理函数
// ===========================================================================

void UpdateClassList()
{
    // 从数据库中获取所有类别标签，更新 ID_cboPosi ID_cboNega
    CBAdoRecordset rs;
    if (!rs.Open(TEXT("SELECT DISTINCT ClassLabel FROM Samples"))) return;

    CBControl cboPosi(ID_cboPosi), cboNega(ID_cboNega);
    // 更新 ID_cboPosi 中的列表
    cboPosi.ListClear();
    while (!rs.EOFRs())
    {
        cboPosi.AddItem(rs.GetField(TEXT("ClassLabel")));
        rs.MoveNext();
    }
    // 更新 ID_cboNega 中的列表
    cboNega.ListClear();
    rs.MoveFirst();
    while (!rs.EOFRs())
    {
        cboNega.AddItem(rs.GetField(TEXT("ClassLabel")));
        rs.MoveNext();
    }
    rs.Close();
}


void cmdBrowImgPath_Click()
{
    // 浏览选择各图像所位于的文件夹
    TCHAR* path = BrowPath(frmBatch.hWnd(), TEXT("请选择一类图像文件所在的文件夹"),
        true, frmBatch.Control(ID_cboImgPath).Text(), false, true);

    if (*path)
    {
        frmBatch.Control(ID_cboImgPath).TextSet(path);
    }
}

void cmdBrowDataFile_Click()
{
    // 浏览选择特征文件要保存到的位置和文件名
    OsdSetFilter(TEXT("文本文件(*.txt)|*.txt"));
    TCHAR* file = OsdSaveDlg(frmBatch.hWnd(), 0, TEXT("请指定要保存的特征文件"));

    if (*file)
    {
        frmBatch.Control(ID_cboDataFile).TextSet(file);
    }
}

void frmBatch_Load()
{
    // 美化 ID_lblVS “v.s.”
    frmBatch.Control(ID_lblVS).FontNameSet(TEXT("华文新魏"));
    frmBatch.Control(ID_lblVS).FontSizeSet(30);
    frmBatch.Control(ID_lblVS).ForeColorSet(RGB(255, 0, 0));
    frmBatch.Control(ID_lblVS).FontItalicSet(true);

    // 向控件 ID_cboKernels （核函数）中添加选项
    CBControl cboKernels(ID_cboKernels);
    cboKernels.AddItem(TEXT("线性核(Linear, t=0)"));
    cboKernels.AddItem(TEXT("多项式核(Polynomial, t=1)"));
    cboKernels.AddItem(TEXT("高斯径向基核(Radial Basis Function, t=2)"));
    cboKernels.AddItem(TEXT("二层神经网络核(Sigmoid, t=3)"));
    cboKernels.ListIndexSet(3); // 默认选中第3个条目（RBF）

    // 向控件 ID_cboFold （交叉验证）中添加选项
    CBControl cboFold(ID_cboFold);
    cboFold.AddItem(TEXT("2"));
    cboFold.AddItem(TEXT("3"));
    cboFold.AddItem(TEXT("4"));
    cboFold.AddItem(TEXT("5"));
    cboFold.AddItem(TEXT("6"));
    cboFold.AddItem(TEXT("8"));
    cboFold.AddItem(TEXT("10"));
    cboFold.TextSet(TEXT("5"));     // 默认选择：5-折交叉验证

    // 隐藏进度条
    frmBatch.Control(ID_proBatch).VisibleSet(false);

    // 校验 LibSVM 可执行文件是否存在
    VerifyLibSVMFiles();

    // 更新类别标签列表
    UpdateClassList();
}

void cmdCalcBatch_Click()
{
    // -----------------------------------------------------------------------
    // 1. 取消逻辑处理
    // -----------------------------------------------------------------------
    if (_tcscmp(frmBatch.Control(ID_cmdCalcBatch).Text(), TEXT("取消")) == 0)
    {
        if (MsgBox(TEXT("计算尚未完成，确实要取消吗？"), TEXT("取消操作"),
            mb_YesNoCancel, mb_IconQuestion) == idNo) return;
        m_fCancelSign = true;
        return;
    }

    // -----------------------------------------------------------------------
    // 2. 输入校验
    // -----------------------------------------------------------------------
    TCHAR* szPath = frmBatch.Control(ID_cboImgPath).Text();
    if (*szPath == TEXT('\0'))
    {
        MsgBox(TEXT("请选择图像文件所在文件夹！"), TEXT("未选择文件夹"), mb_OK, mb_IconExclamation);
        return;
    }

    TCHAR* szLabel = frmBatch.Control(ID_txtClassLabel).Text();
    if (*szLabel == TEXT('\0'))
    {
        MsgBox(TEXT("请输入这批图像文件的类别标签！"), TEXT("未输入类别标签"), mb_OK, mb_IconExclamation);
        return;
    }

    // -----------------------------------------------------------------------
    // 3. 检查重复标签并清理旧数据
    // -----------------------------------------------------------------------
    CBAdoRecordset rs, rsSamples;
    tstring sSQL, sPrompt;

    sSQL = TEXT("SELECT * FROM Features, Samples ");
    sSQL += TEXT(" WHERE Features.SampleID=Samples.SampleID AND ClassLabel='");
    sSQL = sSQL + szLabel + TEXT("'");

    if (!rs.Open(sSQL, ADOConn)) return;

    if (!rs.EOFRs())
    {
        sPrompt = TEXT("数据库中已存在类别标签 [");
        sPrompt = sPrompt + szLabel + TEXT("]。\r\n");
        sPrompt += TEXT("再次计算同名类别的图像特征将首先从");
        sPrompt += TEXT("数据库中删除属于该类别的已有数据，是否继续？");

        if (MsgBox(sPrompt, TEXT("删除已有重复标签"),
            mb_OkCancel, mb_IconQuestion) == idCancel) return;

        // 这里的删除操作也建议放在事务中，但为了代码结构简单，保持原样
        sSQL = TEXT("DELETE FROM Features WHERE SampleID IN ");
        sSQL += TEXT("(SELECT SampleID FROM Samples WHERE ClassLabel='");
        sSQL = sSQL + szLabel + TEXT("')");
        ADOConn.Execute(sSQL.c_str());

        sSQL = TEXT("DELETE FROM Samples WHERE ClassLabel='");
        sSQL = sSQL + szLabel + TEXT("'");
        ADOConn.Execute(sSQL.c_str());
    }
    rs.Close();

    // -----------------------------------------------------------------------
    // 4. 准备计算
    // -----------------------------------------------------------------------
    int idSample = 0;
    // 获取当前最大ID，如果为空则默认为0
    if (rs.Open(TEXT("SELECT MAX(SampleID) FROM Samples"))) {
        if (!rs.EOFRs()) {
            tstring val = rs.GetField((long)0);
            idSample = _ttoi(rs.GetField((long)0));
        }
        rs.Close();
    }

    // 打开表结构 (WHERE 1=0 技巧：只获取结构不查数据，速度快)
    if (!rs.Open(TEXT("SELECT * FROM Features WHERE 1=0"))) return;
    if (!rsSamples.Open(TEXT("SELECT * FROM Samples WHERE 1=0"))) return;

    m_fCancelSign = false;
    frmBatch.Control(ID_cmdCalcBatch).TextSet(TEXT("取消"));

    TCHAR** files = NULL, ** subFolders = NULL;
    int ctFiles = 0, ctSubFolders = 0;
    CGLCM glcm;
    int i, j;

    FMListFilesAPI(szPath, files, subFolders, &ctFiles, &ctSubFolders);

    // 初始化进度条
    frmBatch.Control(ID_proBatch).MinSet(0);
    frmBatch.Control(ID_proBatch).MaxSet(ctFiles);
    frmBatch.Control(ID_proBatch).ValueSet(0);
    frmBatch.Control(ID_proBatch).VisibleSet(true);

    // =======================================================================
    // 5. 批量计算 (包含事务优化)
    // =======================================================================

    // 【优化点】开启事务：将大量插入操作合并提交，减少磁盘I/O
    bool hasTransaction = false;
    try {
        // 尝试开启事务，如果你的 BADO 封装不支持，请移除下面一行
        ADOConn.Execute(TEXT("BEGIN TRANSACTION"));
        hasTransaction = true;
    }
    catch (...) { hasTransaction = false; }

    for (i = 1; i <= ctFiles; i++)
    {
        // 【优化点】限制 UI 刷新频率：每10个文件或最后一个文件刷新一次
        // 避免界面重绘占用过多 CPU 资源
        if (i % 10 == 0 || i == ctFiles) {
            frmBatch.Control(ID_lblStatusBatch).TextSet(TEXT("正在计算 "));
            frmBatch.Control(ID_lblStatusBatch).TextAdd(FMTrimFileName(files[i]));
            frmBatch.Control(ID_proBatch).ValueSet(i);
            DoEvents(); // 响应界面事件（如点击取消）
        }

        if (m_fCancelSign) break;

        if (!glcm.SetBitmapFile(files[i]))
        {
            // 失败时不弹窗中断，建议记录日志，这里仅跳过
            continue;
        }
        else
        {
            // A. 向 Samples 表添加记录
            if (rsSamples.AddNew())
            {
                rsSamples.SetField(TEXT("SampleID"), ++idSample);
                rsSamples.SetField(TEXT("ClassLabel"), szLabel);
                rsSamples.SetField(TEXT("ImageFile"), files[i]);
                rsSamples.Update();
            }

            // B. 向 Features 表添加 20 个特征
            int featCount = glcm.GetGLCMFeatCount();
            for (j = 1; j <= featCount; j++)
            {
                if (rs.AddNew())
                {
                    rs.SetField(TEXT("SampleID"), idSample);
                    rs.SetField(TEXT("FeatureID"), j);
                    rs.SetField(TEXT("FeatureValue"), glcm.GetGLCMFeat((EGLCMFeatType)j));
                    rs.Update();
                }
            }
        }
    }

    // 提交或回滚事务
    if (hasTransaction) {
        if (!m_fCancelSign) {
            ADOConn.Execute(TEXT("COMMIT TRANSACTION")); // 成功完成，提交
        }
        else {
            ADOConn.Execute(TEXT("ROLLBACK TRANSACTION")); // 用户取消，回滚
        }
    }

    // -----------------------------------------------------------------------
    // 6. 收尾工作
    // -----------------------------------------------------------------------
    rsSamples.Close();
    rs.Close();

    frmBatch.Control(ID_proBatch).VisibleSet(false);
    UpdateClassList();
    frmBatch.Control(ID_cmdCalcBatch).TextSet(TEXT("批量计算GLCM特征值"));

    if (m_fCancelSign)
        frmBatch.Control(ID_lblStatusBatch).TextSet(TEXT("用户终止。"));
    else
        frmBatch.Control(ID_lblStatusBatch).TextSet(TEXT("完成。"));
}

bool OutputDataFile(HANDLE hFile, unsigned int idCboControl, int iPosiNega)
{
    CBAdoRecordset rs;
    tstring sSql;

    // 获取当前要导出的类别标签
    tstring sClassLabel = frmBatch.Control(idCboControl).Text();

    if (iPosiNega > 0)
        frmBatch.Control(ID_lblStatusSVM).TextSet(TEXT("正在获得阳性样本..."));
    else
        frmBatch.Control(ID_lblStatusSVM).TextSet(TEXT("正在获得阴性样本..."));
    DoEvents();

    // =======================================================================
    // 【优化点】使用 SQL JOIN 一次性查出所有数据
    // 替代了原来的两层循环（N+1次查询），极大提高了导出速度
    // =======================================================================

    // 逻辑：连接 Samples(S), Features(F), UseFeatures(U)
    // 条件：标签匹配，且特征是被 UseFeatures 选中的
    // 排序：必须按 SampleID 排序，以便在循环中区分不同样本
    sSql = TEXT("SELECT S.SampleID, F.FeatureValue ");
    sSql += TEXT("FROM Samples S, Features F, UseFeatures U ");
    sSql += TEXT("WHERE S.SampleID = F.SampleID ");
    sSql += TEXT("AND F.FeatureID = U.FeatureID ");
    sSql += TEXT("AND S.ClassLabel = '") + sClassLabel + TEXT("' ");
    sSql += TEXT("ORDER BY S.SampleID, F.FeatureID"); // 确保特征按顺序排列

    if (!rs.Open(sSql, ADOConn)) return false;

    if (rs.EOFRs()) {
        rs.Close();
        return true; // 没有数据也算成功，只是不写入
    }

    // 遍历结果集
    int currentSampleID = -1;
    bool isFirstLine = true;
    int svmIndex = 0; // LibSVM 格式要求的特征索引 (1:xx 2:xx ...)

    while (!rs.EOFRs())
    {
        int dbSampleID = (int)Val(rs.GetField(TEXT("SampleID")));

        // 检测到新样本 (SampleID 变化)
        if (dbSampleID != currentSampleID)
        {
            // 如果不是第一行，先给上一行换行
            if (!isFirstLine) {
                if (EFPrint(hFile, TEXT("")) < 0) return false;
            }

            // 写入新行的标签 ( +1 或 -1 )
            if (EFPrint(hFile, Str(iPosiNega), EF_LineSeed_None) < 0) return false;
            if (EFPrint(hFile, TEXT(" "), EF_LineSeed_None) < 0) return false;

            //以此类推，开始处理该样本的特征
            currentSampleID = dbSampleID;
            isFirstLine = false;
            svmIndex = 0; // 重置特征序号
        }

        // 写入特征值 "Index:Value "
        // 注意：这里假设 UseFeatures 里的特征是按顺序导出的，我们用自增索引
        svmIndex++;
        tstring sVal = rs.GetField(TEXT("FeatureValue"));
        tstring sOut = tstring(Str(svmIndex)) + TEXT(":") + sVal + TEXT(" ");

        if (EFPrint(hFile, (TCHAR*)sOut.c_str(), EF_LineSeed_None) < 0) return false;

        rs.MoveNext();
    }

    // 循环结束后，给最后一行换行
    if (!isFirstLine) {
        EFPrint(hFile, TEXT(""));
    }

    rs.Close();

    if (iPosiNega > 0)
        frmBatch.Control(ID_lblStatusSVM).TextSet(TEXT("阳性样本写入完成。"));
    else
        frmBatch.Control(ID_lblStatusSVM).TextSet(TEXT("阴性样本写入完成。"));

    return true;
}

bool GenSVMDataFile(TCHAR* szFile)
{
    // 检验数据
    bool blRet;
    if (*szFile == TEXT('\0'))
    {
        MsgBox(TEXT("请指定特征文件的文件名和保存位置！"), TEXT("未指定特征文件"), mb_OK, mb_IconExclamation);
        return false;
    }

    TCHAR* szClassLabel = frmBatch.Control(ID_cboPosi).Text();
    if (*szClassLabel == TEXT('\0'))
    {
        MsgBox(TEXT("请选择阳性样本的类别标签！"), TEXT("未选择阳性样本类别标签"), mb_OK, mb_IconExclamation);
        return false;
    }

    szClassLabel = frmBatch.Control(ID_cboNega).Text();
    if (*szClassLabel == TEXT('\0'))
    {
        MsgBox(TEXT("请选择阴性样本的类别标签！"), TEXT("未选择阴性样本类别标签"), mb_OK, mb_IconExclamation);
        return false;
    }

    // 打开文件 szFile
    HANDLE hFile = EFOpen(szFile, EF_OpStyle_Output);
    if (hFile == INVALID_HANDLE_VALUE) return false;

    // 写入阳性样本
    blRet = OutputDataFile(hFile, ID_cboPosi, 1);
    if (!blRet)
    {
        MsgBox(TEXT("写入阳性样本特征值到文件失败！"), TEXT("写入阳性样本失败"), mb_OK, mb_IconExclamation);
        EFClose(hFile);
        return false;
    }

    // 写入阴性样本
    blRet = OutputDataFile(hFile, ID_cboNega, -1);
    if (!blRet)
    {
        MsgBox(TEXT("写入阴性样本特征值到文件失败！"), TEXT("写入阴性样本失败"), mb_OK, mb_IconExclamation);
        EFClose(hFile);
        return false;
    }

    EFClose(hFile);
    return true;
}

// 训练 SVM 模型的按钮点击事件
void Train_Click()
{
    TCHAR* szFileModel = NULL;

    if (frmBatch.IDRaisingEvent() == ID_cmdGenModel)
    {
        OsdSetFilter(TEXT("模型文件(*.model)|*.model|文本文件(*.txt)|*.txt"));
        szFileModel = OsdSaveDlg(frmBatch.hWnd());
        if (*szFileModel == 0) return;
    }

    TCHAR* szFile = frmBatch.Control(ID_cboDataFile).Text();
    // 生成数据文件 (调用优化后的函数)
    if (!GenSVMDataFile(szFile)) return;

    // 自动确定缩放参数文件
    TCHAR* szPath = NULL, * szExp = NULL;
    TCHAR* szFileNameOnly = FMTrimFileName(szFile, true, true, &szPath, &szExp);
    TCHAR* szFileScaleParam = StrAppend(szPath, TEXT("\\"), szFileNameOnly, TEXT(".scale.param."), szExp);

    FMDeleteFiles(szFileScaleParam, true, true, false);

    if (FMFileExist(szFileScaleParam) == 1)
    {
        MsgBox(TEXT("不能删除以前残留的归一化参数文件！"), szFileScaleParam, mb_OK, mb_IconExclamation);
        return;
    }

    tstring sReturn;
    frmBatch.Control(ID_lblStatusSVM).TextSet(TEXT("SVM正在训练..."));
    DoEvents();

    // 调用 SVMTrain
    bool ret = SVMTrain(szFile, szFileModel, szFileScaleParam,
        frmBatch.Control(ID_cboKernels).ListIndex() - 1,
        frmBatch.Control(ID_cboFold).TextInt(),
        frmBatch.Control(ID_txtParams).Text(), sReturn);

    if (!ret)
    {
        frmBatch.Control(ID_lblStatusSVM).TextSet(TEXT("训练失败。"));
        MsgBox(sReturn, TEXT("训练失败"), mb_OK, mb_IconExclamation);
    }
    else
    {
        frmBatch.Control(ID_lblStatusSVM).TextSet(TEXT("训练成功。"));

        if (frmBatch.IDRaisingEvent() == ID_cmdGenModel)
        {
            sReturn = TEXT("model 文件生成成功：\r\n") + sReturn;
            MsgBox(sReturn, TEXT("生成model文件"), mb_OK, mb_IconInformation);
        }
        else
        {
            tstring sCmd;
            sCmd = TEXT("NotePad.exe \"") + sReturn + TEXT("\"");
            SEShellRun(sCmd.c_str(), true);
        }
    }
}

// ===========================================================================
// 事件映射注册
// ===========================================================================
void EventsMapfrmBatch()
{
    frmBatch.EventAdd(0, eForm_Load, frmBatch_Load);
    frmBatch.EventAdd(ID_cmdBrowImgPath, eCommandButton_Click, cmdBrowImgPath_Click);
    frmBatch.EventAdd(ID_cmdBrowDataFile, eCommandButton_Click, cmdBrowDataFile_Click);
    frmBatch.EventAdd(ID_cmdCalcBatch, eCommandButton_Click, cmdCalcBatch_Click);
    frmBatch.EventAdd(ID_cmdTrain, eCommandButton_Click, Train_Click);
    frmBatch.EventAdd(ID_cmdGenModel, eCommandButton_Click, Train_Click);
}