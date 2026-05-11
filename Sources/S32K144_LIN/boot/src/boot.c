/*
 * boot.c
 *
 *  Created on: 2026年5月11日
 *      Author: redmiX
 */

//******************************** Includes *********************************//
#include "boot.h"
#include "fls_app.h"
//******************************** Includes *********************************//
//---------------------------------------------------------------------------//
//******************************** Defines **********************************//
//******************************** Defines **********************************//
//---------------------------------------------------------------------------//
//******************************** Macros ***********************************//
//******************************** Macros ***********************************//
//---------------------------------------------------------------------------//
//******************************** 函数声明   *********************************//
static bool Boot_IsAPPValid(void);
//******************************** 函数声明   *********************************//
//---------------------------------------------------------------------------//
//******************************** Variables ********************************//
//******************************** Variables ********************************//
//---------------------------------------------------------------------------//
//******************************** Functions ********************************//
/**
 * @brief 判断是否跳转到 APP
 * @note  若 APP 有效且未请求进入 Bootloader，则执行跳转
 */
void Boot_JumpToAppOrNot(void)
{
    uint32_t resetHandlerAddr = 0u;

    //1. 检查 APP 有效且未请求进入 Bootloader
    if((true == Boot_IsAPPValid()) && 
       (true != Boot_IsRequestEnterBootloader()))
    {
        //2. 执行多核应用重映射
        Boot_RemapApplication();

        //3. 获取 APP ResetHandler 地址
        resetHandlerAddr = Flash_GetResetHandlerAddr();

        //4. 跳转到 APP
        Boot_JumpToApp(resetHandlerAddr);
    }
}

/**
 * @brief 检查是否有请求进入 Bootloader 模式
 * @return true-有请求并已发送确认，false-无请求或发送失败
 * @note  若 RAM 标志区请求标志有效，则清除标志并向诊断仪发送确认消息
 */
bool Boot_CheckReqBootloaderMode(void)
{
    bool ret = false;

    //1. 检查是否有请求进入 Bootloader
    if(true == Boot_IsRequestEnterBootloader())
    {
        //2. 清除请求标志，防止反复进入
        Boot_ClearRequestEnterBootloaderFlag();

        //3. 向诊断仪发送进入 Bootloader 的确认消息
        if(true == UDS_TxMsgToHost())
        {
            ret = true;
            APP_DebugPrintf("\n Enter bootloader mode\n");
        }
        else
        {
            APP_DebugPrintf("\n Enter bootloader mode and transmit confirm message failed!\n");
        }
    }

    return ret;
}

/**
 * @brief 判断 APP 是否有效
 * @return true-APP 有效，false-APP 无效
 * @note  依次检查 Flash 中 APP 信息区和 APP 代码有效性
 */
static bool Boot_IsAPPValid(void)
{
    bool bResult = false;

    //1. 检查 Flash 中 APP 信息区是否有效
    bResult = Flash_IsReadAppInfoFromFlashValid();

    //2. 若信息区有效，进一步检查 APP 代码有效性
    if(true == bResult)
    {
        bResult = Flash_IsAppInFlashValid();
    }

    return bResult;
}