/*
 * lin_if.c
 *
 *  Created on: 2026年5月12日
 *      Author: redmiX
 */

//******************************** Includes *********************************//
#include "lin_if.h"
#include "Cpu.h"
#include "DWT_delay.h"
#include "TP.h"
//******************************** Includes *********************************//
//---------------------------------------------------------------------------//
//******************************** Defines **********************************//
//******************************** Defines **********************************//
//---------------------------------------------------------------------------//
//******************************** Macros ***********************************//
//******************************** Macros ***********************************//
//---------------------------------------------------------------------------//
//******************************** 函数声明   *********************************//
//******************************** 函数声明   *********************************//
//---------------------------------------------------------------------------//
//******************************** Variables ********************************//
/**
 * @brief LIN 发送请求标志
 */
bool g_bIsNeedTxMsg = false;

/**
 * @brief LIN 接收缓冲区
 */
uint8_t g_aLINRxBuf[8u] = {0u};

/**
 * @brief LIN 发送缓冲区
 */
uint8_t g_aLINTxBuf[8u] = {0u};

/**
 * @brief 上一次 DWT 周期计数器快照
 * @note  用于计算 LIN 帧间隔时间差
 */
static uint32_t previousCountValue = 0UL;
//******************************** Variables ********************************//
//---------------------------------------------------------------------------//
//******************************** Functions ********************************//

/**
 * @brief LIN 驱动事件回调
 * @param[in] instance  LIN 实例号
 * @param[in] linState  LIN 状态结构体指针
 */
void LINCallBack(uint32_t instance, 
                 void *linState)
{
    const lin_state_t *linCurrentState = linState;
    uint8_t id = linCurrentState->currentId;
    uint8_t bytesRemaining = 0;
    status_t ret = STATUS_UNSUPPORTED;

    switch(linCurrentState->currentEventId)
    {
    case LIN_PID_OK:
        //1. 主机请求帧（0x3C）：准备接收数据
        if(0x3c == id)
        {
            LIN_DRV_SetTimeoutCounter(INST_LIN1, 8);
            ret = LIN_DRV_ReceiveFrameData(INST_LIN1, g_aLINRxBuf, 8);
        }
        //2. 从机响应帧：若 TP 层有待发数据，则启动发送
        else
        {
            if(true == g_bIsNeedTxMsg)
            {
                LIN_DRV_SetTimeoutCounter(INST_LIN1, 8);
                ret = LIN_DRV_SendFrameData(INST_LIN1, g_aLINTxBuf, sizeof(g_aLINTxBuf));
            }
        }
        break;

    case LIN_TX_COMPLETED:
        //3. 发送完成，清除标志并通知 TP 层
        g_bIsNeedTxMsg = false;
        TP_DoTxMsgSuccesfulCallback();
        break;

    case LIN_RX_COMPLETED:
        //4. 接收完成，将数据写入 TP 层
        TP_DriverWriteDataInTP(0x3Cu, 8u, g_aLINRxBuf);
        break;

    case LIN_NO_EVENT:
        //5. 超时检查
        if(true == linCurrentState->timeoutCounterFlag)
        {
            (void)LIN_DRV_GetReceiveStatus(instance, &bytesRemaining);
        }
        break;

    default:
        /* 其他事件暂不处理 */
        break;  
    }
}

/**
 * @brief 中止 LIN 发送
 */
void LINBUSAbortTxMsg(void)
{
    g_bIsNeedTxMsg = false;
    g_aLINTxBuf[0u] = 0xFFu;

    APP_DebugPrintf("%s\n", __func__);
}

/**
 * @brief LIN 时间间隔测量回调（DWT 版本）
 * @param[out] ns  计算出的时间间隔，单位：纳秒
 * @return 固定返回 0
 * @note  直接读取 DWT CYCCNT 做差值，32bit 在 48MHz 下约 89s 溢出，
 *        远超 LIN 帧间隔尺度，无需溢出补偿。
 */
uint32_t lin1TimerGetTimeIntervalCallback0(uint32_t *ns)
{
    uint32_t curr = 0u;
    uint32_t diff = 0u;

    //1. 读取当前 DWT 周期计数器
    curr = DWT->CYCCNT;

    //2. 计算差值（无符号减法自动处理 32bit 回绕）
    diff = curr - previousCountValue;

    //3. 转换为纳秒：1 CPU周期 = (1000 / CPU_FREQ_MHZ) ns
    *ns = (diff * 1000UL) / CPU_FREQ_MHZ;

    //4. 保存当前值供下次计算
    previousCountValue = curr;

    return 0UL;
}

/**
 * @brief LIN 接口主循环轮询任务
 * @note  当 LIN 总线空闲时，从 TP 层读取待发数据并置位发送标志
 */
void LINIF_PeriodicTask(void)
{
    uint32_t msgId = 0u;
    uint32_t msgLength = 0u;

    //1. 仅在空闲状态下检查 TP 层待发数据
    if(false == g_bIsNeedTxMsg)
    {
        if(true == TP_DriverReadDataFromTP(8u, g_aLINTxBuf, &msgId, &msgLength))
        {
            g_bIsNeedTxMsg = true;
        }
    }
}

/**
 * @brief LIN 接口 1ms 周期任务
 * @note  由 DWT 1ms 节拍调用，驱动 LIN 超时检测
 */
void LINIF_1msPeriodTask(void)
{
    //1. 调用 LIN 驱动超时服务
    LIN_DRV_TimeoutService(INST_LIN1);
}
