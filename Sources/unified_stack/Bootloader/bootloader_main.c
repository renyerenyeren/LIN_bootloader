/*
 * bootloader_main.c
 *
 *  Created on: 2026年5月11日
 *      Author: redmiX
 */

//******************************** Includes *********************************//
#include "bootloader_main.h"
#include "bootloader_debug.h"
#include "CRC_HAL.h"
#include "watchdog_hal.h"
#include "timer_hal.h"
#include "TP.h"
#include "fls_app.h"
#include "uds_app.h"
#include "boot.h"
//******************************** Includes *********************************//
//---------------------------------------------------------------------------//
//******************************** Defines **********************************//
//******************************** Defines **********************************//
//---------------------------------------------------------------------------//
//******************************** Macros ***********************************//
//******************************** Macros ***********************************//
//---------------------------------------------------------------------------//
//******************************** 函数声明   *********************************//
static void BOOTLOADER_MAIN_PrintVersion(void);
//******************************** 函数声明   *********************************//
//---------------------------------------------------------------------------//
//******************************** Variables ********************************//
//******************************** Variables ********************************//
//---------------------------------------------------------------------------//
//******************************** Functions ********************************//

/**
 * @brief Bootloader 主模块初始化
 * @param[in] pfBSP_Init   BSP 初始化函数指针
 * @param[in] pfAbortTxMsg 中止发送回调函数指针
 * @note  严格按顺序执行：跳转判断 -> 外设初始化 -> 协议栈启动
 */
void BOOTLOADER_MAIN_Init(void (*pfBSP_Init)(void),
                          void (*pfAbortTxMsg)(void))
{
    //1. 检查是否为电源上电复位，若是则清除 RAM 标志区
    if(true == Boot_IsPowerOnTriggerReset())
    {
        Boot_PowerONClearAllFlag();
    }

    //2. 跳转判断（必须在 BSP 初始化前执行，避免外设配置干扰 APP）
    Boot_JumpToAppOrNot();

    //3. BSP 外设初始化（时钟、LIN/CAN、GPIO 等）
    if(NULL_PTR != pfBSP_Init)
    {
        (*pfBSP_Init)();
    }

    //4. 调试口初始化
    BOOTLOADER_DEBUG_Init();

    //5. CRC 硬件模块初始化
    if(true != CRC_HAL_Init())
    {
        APP_DebugPrintf("CRC_HAL_Init failed!\n");
    }

    //6. 看门狗初始化
    WATCHDOG_HAL_Init();

    //7. 定时器初始化（提供 1ms / 100ms 节拍）
    TIMER_HAL_Init();

    //8. TP 传输层初始化
    TP_Init();

    //9. Flash APP 地址合法性检查
    if(true != FLASH_HAL_APPAddrCheck())
    {
        APP_DebugPrintf("\n FLASH_HAL_APPAddrCheck check error!\n");
    }

    //10. UDS 诊断层初始化
    UDS_Init();

    //11. 检查是否有 APP 请求进入 Bootloader，并发送确认消息
    Boot_CheckReqBootloaderMode();

    //12. 注册 TP 层中止发送回调（用于诊断仪断开时取消发送）
    TP_RegisterAbortTxMsg(pfAbortTxMsg);

    //13. Flash 应用层初始化
    FLASH_APP_Init();

    //14. 打印 Bootloader 版本信息
    BOOTLOADER_MAIN_PrintVersion();
}

/**
 * @brief Bootloader 主循环
 * @note  需在主循环中周期性调用，不可阻塞
 */
void BOOTLOADER_MAIN(void)
{
#ifdef EN_DEBUG_IO
    static uint16_t timerCnt1Ms = 0u;
#endif

    //1. 1ms 节拍任务
    if(true == TIMER_HAL_Is1msTickTimeout())
    {
        //1.1 TP 层定时器管理（N_Cr / N_Bs / N_As 等超时递减）
        TP_SystemTickCtl();

        //1.2 UDS 层定时器管理（S3server / SecurityLock / DelayJump 递减）
        UDS_SystemTickCtl();

#ifdef EN_DEBUG_IO
        //1.3 调试 LED 翻转（每 250ms 一次）
        timerCnt1Ms++;
        if(250u == timerCnt1Ms)
        {
            timerCnt1Ms = 0u;
            ToggleDebugIO();
        }
#endif
    }

    //2. 100ms 节拍任务
    if(true == TIMER_HAL_Is100msTickTimeout())
    {
        //2.1 喂看门狗
        WATCHDOG_HAL_Fed();
    }

    //3. 轮询式主任务（每次循环均执行）
    //3.1 TP 层收发处理（LIN/CAN 帧解析、流控、组包）
    TP_MainFun();

    //3.2 UDS 层服务处理（请求路由、会话管理、安全访问）
    UDS_MainFun();

    //3.3 Flash 异步操作状态机（擦除/编程状态推进）
    Flash_OperateMainFunction();
}

/**
 * @brief Bootloader 主模块反初始化
 * @note  当前实现为空，保留接口供后续扩展
 */
void BOOTLOADER_MAIN_Deinit(void)
{
}

/**
 * @brief 打印 Bootloader 软件版本号
 * @note  通过调试口输出，格式：Bootloader SW version:x.x.x
 */
static void BOOTLOADER_MAIN_PrintVersion(void)
{
    uint8_t aBootloaderSWVersion[] = BOOTLOADER_SW_VERSION;

    APP_DebugPrintf("\nBootloader SW version:%d.%d.%d\n",
                    aBootloaderSWVersion[1u],
                    aBootloaderSWVersion[2u],
                    aBootloaderSWVersion[3u]);
}