/*
 * TP.c
 *
 *  Created on: 2026年4月30日
 *      Author: redmiX
 */

//******************************** Includes *********************************//
#include "TP.h"

#ifdef EN_CAN_TP
#include "can_tp.h"
#endif /* EN_CAN_TP */

#ifdef EN_LIN_TP
#include "LIN_TP.h"
#endif /* EN_LIN_TP */

#include "multi_cyc_fifo.h"
//******************************** Includes *********************************//
//---------------------------------------------------------------------------//
//******************************** Defines **********************************//
//******************************** Defines **********************************//
//---------------------------------------------------------------------------//
//******************************** Macros ***********************************//
//******************************** Macros ***********************************//
//---------------------------------------------------------------------------//
//****************************** 函数声明 ***********************************//
//****************************** 函数声明 ***********************************//
//---------------------------------------------------------------------------//
//******************************** Variables ********************************//
//******************************** Variables ********************************//
//---------------------------------------------------------------------------//
//******************************** Functions ********************************//

/**
 * @brief 初始化TP模块
 *
 * 根据配置初始化CAN TP和LIN TP子模块。
 *
 * @return none
 * @note 需在系统启动阶段调用一次。
 */
void TP_Init(void)
{
    //1. 初始化CAN TP模块（如果启用）
#ifdef EN_CAN_TP
    //1.1 调用CAN TP初始化函数
    CANTP_Init();
#endif /* EN_CAN_TP */

    //2. 初始化LIN TP模块（如果启用）
#ifdef EN_LIN_TP
    //2.1 调用LIN TP初始化函数
    LINTP_Init();
#endif /* EN_LIN_TP */
}

/**
 * @brief TP模块主函数
 *
 * 周期性调用该函数以运行TP模块状态机。
 *
 * @return none
 * @note 需按固定周期调用。
 */
void TP_MainFun(void)
{
    //1. 运行CAN TP主函数（如果启用）
#ifdef EN_CAN_TP
    //1.1 调用CAN TP周期处理函数
    CANTP_MainFun();
#endif /* EN_CAN_TP */

    //2. 运行LIN TP主函数（如果启用）
#ifdef EN_LIN_TP
    //2.1 调用LIN TP周期处理函数
    LINTP_MainFun();
#endif /* EN_LIN_TP */
}

/**
 * @brief TP系统节拍控制
 *
 * 用于TP模块的系统节拍计数和超时管理。
 *
 * @return none
 * @note 通常由定时器中断周期性调用。
 */
void TP_SystemTickCtl(void)
{
    //1. 处理CAN TP系统节拍（如果启用）
#ifdef EN_CAN_TP
    //1.1 调用CAN TP节拍控制函数
    CANTP_SytstemTickControl();
#endif /* EN_CAN_TP */

    //2. 处理LIN TP系统节拍（如果启用）
#ifdef EN_LIN_TP
    //2.1 调用LIN TP节拍控制函数
    LINTP_SytstemTickControl();
#endif /* EN_LIN_TP */
}

/**
 * @brief 从TP接收FIFO读取一帧数据
 *
 * 从TP接收队列中读取完整的诊断消息，包括消息ID和数据。
 *
 * @param o_pRxMsgID    接收消息ID指针
 * @param o_pxRxDataLen 接收数据长度指针
 * @param o_pDataBuf    数据缓冲区指针
 * @return TRUE  读取成功
 * @return FALSE 读取失败或无数据
 * @note 调用前需确保缓冲区足够容纳数据。
 */
bool TP_ReadAFrameDataFromTP(uint32_t *o_pRxMsgID,
                                uint32_t *o_pxRxDataLen,
                                uint8_t  *o_pDataBuf)
{
    //1. 定义局部变量
    tErrorCode eStatus;
    tLen xReadDataLen = 0u;
    tUDSAndTPExchangeMsgInfo exchangeMsgInfo;

    //2. 参数安全检查
    //2.1 检查输出指针非空
    ASSERT(NULL_PTR == o_pRxMsgID);
    ASSERT(NULL_PTR == o_pDataBuf);
    ASSERT(NULL_PTR == o_pxRxDataLen);

    //3. 检查接收FIFO中是否有完整的消息头
    //3.1 获取当前可读数据长度
    GetCanReadLen(RX_TP_QUEUE_ID, &xReadDataLen, &eStatus);
    //3.2 判断可读长度是否满足消息头大小
    if((ERRO_NONE != eStatus) ||
       (xReadDataLen < sizeof(tUDSAndTPExchangeMsgInfo)))
    {
        return FALSE;
    }

    //4. 读取消息头信息
    //4.1 从接收FIFO读取消息头
    ReadDataFromFifo(RX_TP_QUEUE_ID, sizeof(exchangeMsgInfo), 
        (uint8_t *)&exchangeMsgInfo, &xReadDataLen, &eStatus);
    //4.2 校验消息头读取长度
    if((ERRO_NONE != eStatus) ||
       (sizeof(exchangeMsgInfo) != xReadDataLen))
    {
        TP_DebugPrintf("Read data len erro!\n");
        return FALSE;
    }

    //5. 读取TP层实际数据
    //5.1 从接收FIFO读取数据内容
    ReadDataFromFifo(RX_TP_QUEUE_ID, exchangeMsgInfo.dataLen, o_pDataBuf,
        &xReadDataLen, &eStatus);
    //5.2 校验数据读取长度
    if((ERRO_NONE != eStatus) ||
       (exchangeMsgInfo.dataLen != xReadDataLen))
    {
        TP_DebugPrintf("Read data erro!\n");
        return FALSE;
    }

    //6. 填充输出参数
    //6.1 填充接收消息ID
    *o_pRxMsgID = exchangeMsgInfo.msgID;
    //6.2 填充接收数据长度
    *o_pxRxDataLen = exchangeMsgInfo.dataLen;

    return TRUE;
}

/**
 * @brief 向TP发送FIFO写入一帧数据
 *
 * 将诊断消息写入TP发送队列，由TP层负责后续分包发送。
 *
 * @param i_TxMsgID            发送消息ID
 * @param i_pfUDSTxMsgCallBack 发送完成回调函数指针
 * @param i_xTxDataLen         发送数据长度
 * @param i_pDataBuf           数据缓冲区指针
 * @return TRUE  写入成功
 * @return FALSE 写入失败或FIFO空间不足
 * @note 仅接受配置的传输ID。
 */
bool TP_WriteAFrameDataInTP(const uint32_t i_TxMsgID,
                               const tpfUDSTxMsgCallBack 
                               i_pfUDSTxMsgCallBack,
                               const uint32_t i_xTxDataLen,
                               const uint8_t *i_pDataBuf)
{
    //1. 定义局部变量
    tErrorCode eStatus;
    tLen xCanWriteLen = 0u;
    tLen xWritDataLen = (tLen)i_xTxDataLen;
    tUDSAndTPExchangeMsgInfo exchangeMsgInfo;
    uint32_t totalWriteDataLen = i_xTxDataLen+sizeof(tUDSAndTPExchangeMsgInfo);

    //2. 准备传输消息头
    //2.1 填充消息ID
    exchangeMsgInfo.msgID = (uint32_t)i_TxMsgID;
    //2.2 填充数据长度
    exchangeMsgInfo.dataLen = (uint32_t)i_xTxDataLen;
    //2.3 填充发送完成回调函数指针
    exchangeMsgInfo.pfCallBack = (tpfUDSTxMsgCallBack)i_pfUDSTxMsgCallBack;

    //3. 参数安全检查
    //3.1 检查数据缓冲区指针非空
    ASSERT(NULL_PTR == i_pDataBuf);
    //3.2 检查传输ID是否匹配配置
    if(i_TxMsgID != TP_GetConfigTxMsgID())
    {
        return FALSE;
    }
    //3.3 检查数据长度非零
    if(0u == xWritDataLen)
    {
        return FALSE;
    }

    //4. 检查发送FIFO可写空间
    //4.1 获取当前可写数据长度
    GetCanWriteLen(TX_TP_QUEUE_ID, &xCanWriteLen, &eStatus);
    //4.2 判断空间是否满足总写入需求
    if((ERRO_NONE != eStatus) ||
       (xCanWriteLen < totalWriteDataLen))
    {
        return FALSE;
    }

    //5. 写入消息头到发送FIFO
    WriteDataInFifo(TX_TP_QUEUE_ID, (uint8_t *)&exchangeMsgInfo,
        sizeof(tUDSAndTPExchangeMsgInfo), &eStatus);
    if(ERRO_NONE != eStatus)
    {
        return FALSE;
    }

    //6. 写入数据到发送FIFO
    WriteDataInFifo(TX_TP_QUEUE_ID, (uint8_t *)i_pDataBuf, xWritDataLen,
                    &eStatus);
    if(ERRO_NONE != eStatus)
    {
        return FALSE;
    }

    return TRUE;
}

/**
 * @brief 反初始化TP模块
 *
 * 释放TP模块占用的资源。
 *
 * @return none
 * @note 当前实现为空。
 */
void TP_Deinit(void)
{
    /* 当前实现为空，预留接口 */
}