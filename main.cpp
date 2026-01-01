#include "resource.h"
#include "BForm.h"
#include "mdlOpenSaveDlg.h" // 支持打开/另存为对话框
#include "mdlFileSys.h"     // 支持文件操作（如判定文件存在）
#include "BBMPLoad.h"       // 支持位图读取
#include "GLCM.h"
#include "BADO.h"

CBForm form1(ID_form1);

extern CBForm frmBatch;        // 声明其他文件中定义的全局对象变量
extern void EventsMapfrmBatch();// 声明其他文件中的函数

void cmdGLCMBat_Click()
{
    // 显示 frmBatch 窗体，并设置其父窗体为 form1
    frmBatch.Show(0, form1.hWnd());
}


// 浏览按钮点击事件
void cmdBrow_Click()
{
    LPTSTR file;
    OsdSetFilter(TEXT("位图文件(*.bmp)|*.bmp"));
    file = OsdOpenDlg(form1.hWnd(), TEXT("请选择一个位图文件"));
    if (*file) // file 所指向的字符串不为 ""
    {
        form1.Control(ID_cboFile).AddItem(file);
        form1.Control(ID_cboFile).TextSet(file);

        // 将图片显示到控件 ID_pic1 上
        form1.Control(ID_pic1).PictureSet(file);
        form1.Control(ID_pic1).Refresh(); // 刷新控件的显示
    }
}

// 缩放图片复选框点击事件
void chkStretch_Click()
{
    if (form1.Control(ID_chkStretch).ValueChecked())
        form1.Control(ID_pic1).StretchSet(true);
    else
        form1.Control(ID_pic1).StretchSet(false);
    form1.Control(ID_pic1).Refresh(); // 刷新控件的显示
}

// 计算按钮点击事件
void cmdGLCM_Click()
{
    TCHAR* file;
    CGLCM glcm;

    file = form1.Control(ID_cboFile).Text();

    if (*file == 0)
    {
        MsgBox(TEXT("请输入要计算GLCM特征的位图文件的文件名。"),
            TEXT("未输入文件名"), mb_OK, mb_IconExclamation);
        return;
    }

    // [重要补充] 根据对话框中文本框的值，设置参数 d
    // 这一步如果不加，glcm.ParamD 默认为1，用户在界面修改 d 值将无效
    glcm.ParamD = form1.Control(ID_txtD).TextInt();

    // 使用 glcm 对象设置图像文件并计算 20 个特征值
    if (!glcm.SetBitmapFile(file))
        MsgBox(glcm.ErrDesp(), TEXT("打开图像文件失败"), mb_OK, mb_IconExclamation);
    else
    {
        // 显示20个特征值
        // 注意：此处依赖 resource.h 中 ID 的连续性（ID_txtASM + i - 1）
        int i;
        for (i = 1; i <= glcm.GetGLCMFeatCount(); i++)
            form1.Control(ID_txtASM + i - 1).TextSet(glcm.GetGLCMFeat((EGLCMFeatType)i));
    }
}


int main()
{
    form1.EventAdd(ID_cmdBrow, eCommandButton_Click, cmdBrow_Click);
    form1.EventAdd(ID_chkStretch, eCheck_Click, chkStretch_Click);
    form1.EventAdd(ID_cmdGLCM, eCommandButton_Click, cmdGLCM_Click);
    form1.EventAdd(ID_cmdGLCMBat, eCommandButton_Click, cmdGLCMBat_Click);

    EventsMapfrmBatch();    // 关联frmBatch窗体的事件

    // 连接数据库
    if (!ADOConn.Open(TEXT("glcm.accdb")))
        MsgBox(ADOConn.ErrorLastStr(), TEXT("数据库连接失败"), mb_OK, mb_IconExclamation);

    form1.IconSet(IDI_ICON1);
    form1.Control(ID_txtD).TextSet(1);  // 设置文本框中默认输入的参数为1
    
    form1.Show();

    return 0;
}