/*
 * TP_cfg.c
 *
 *  Created on: 2026年4月30日
 *      Author: redmiX
 */

//******************************** Includes *********************************//

#include "TP_cfg.h"

#ifdef EN_CAN_TP
#include "can_tp_cfg.h"
#endif

#ifdef EN_LIN_TP
#include "LIN_tp_cfg.h"
#endif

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
/** @brief 全局发送完成回调函数指针，播报后即清除 */
static tpfUDSTxMsgCallBack gs_pfUDSTxMsgCallBack = NULL_PTR;
//******************************** Variables ********************************//
//---------------------------------------------------------------------------//
//******************************** Functions ********************************//

/**
 * @brief  获取当前 TP 配置的发送消息 ID
 * @return 发送消息 ID
 */
uint32_t TP_GetConfigTxMsgID(void)
{
    uint32_t txMsgID = 0u;

#ifdef EN_CAN_TP
    txMsgID = CANTP_GetConfigTxMsgID();
#endif

#ifdef EN_LIN_TP
    txMsgID = LINTP_GetConfigTxMsgID();
#endif

    return txMsgID;
}

/**
 * @brief  获取当前 TP 配置的接收功能 ID
 * @return 接收功能 ID
 */
uint32_t TP_GetConfigRxMsgFUNID(void)
{
    uint32_t rxMsgFUNID = 0u;

#ifdef EN_CAN_TP
    rxMsgFUNID = CANTP_GetConfigRxMsgFUNID();
#endif

#ifdef EN_LIN_TP
    rxMsgFUNID = LINTP_GetConfigRxMsgFUNID();
#endif

    return rxMsgFUNID;
}

/**
 * @brief  获取当前 TP 配置的接收物理 ID
 * @return 接收物理 ID
 */
uint32_t TP_GetConfigRxMsgPHYID(void)
{
    uint32_t rxMsgPHYID = 0u;

#ifdef EN_CAN_TP
    rxMsgPHYID = CANTP_GetConfigRxMsgPHYID();
#endif

#ifdef EN_LIN_TP
    rxMsgPHYID = LINTP_GetConfigRxMsgPHYID();
#endif

    return rxMsgPHYID;
}

#ifdef EN_LIN_TP
/**
 * @brief  获取当前 TP 配置的接收广播 ID（仅 LIN TP 有效）
 * @return 接收广播 ID
 */
uint32_t TP_GetConfigRxMsgBoardcastID(void)
{
    uint32_t rxMsgBoardcastID = 0u;

    rxMsgBoardcastID = LINTP_GetConfigRxMsgBroadcastID();

    return rxMsgBoardcastID;
}
#endif

/**
 * @brief 注册单帧发送完成回调函数
 * @param i_pfTxMsgCallBack 需注册的回调函数指针
 */
void TP_RegisterTransmittedAFrmaeMsgCallBack(
    const tpfUDSTxMsgCallBack i_pfTxMsgCallBack)
{
    gs_pfUDSTxMsgCallBack = (tpfUDSTxMsgCallBack)i_pfTxMsgCallBack;
}

/**
 * @brief 执行单帧发送完成回调（并清除回调）
 * @param i_result 发送结果状态码
 */
void TP_DoTransmittedAFrameMsgCallBack(const uint8_t i_result)
{
    if(NULL_PTR != gs_pfUDSTxMsgCallBack)
    {
        (gs_pfUDSTxMsgCallBack)(i_result);
        gs_pfUDSTxMsgCallBack = NULL_PTR;
    }
}

/**
 * @brief 将驱动层收到的数据写入对应 TP 模块
 * @param i_RxID        接收消息 ID
 * @param i_RxDataLen   接收数据长度
 * @param i_pRxDataBuf  接收数据缓冲区指针
 * @return TRUE: 写入成功， FALSE: 写入失败
 */
bool TP_DriverWriteDataInTP(const uint32_t i_RxID,
                            const uint32_t i_RxDataLen,
                            const uint8_t *i_pRxDataBuf)
{
    bool result = FALSE;

    ASSERT(NULL_PTR == i_pRxDataBuf);
    ASSERT(0u == i_RxDataLen);

#ifdef EN_CAN_TP
    result = CANTP_DriverWriteDataInCANTP(i_RxID, i_RxDataLen, i_pRxDataBuf);
#endif

#ifdef EN_LIN_TP
    result = LINTP_DriverWriteDataInLINTP(i_pRxDataBuf[0u],
                                          i_RxDataLen - 1u,
                                          &i_pRxDataBuf[1u]);
#endif

    return result;
}

/**
 * @brief  从对应 TP 模块读取待发送数据
 * @param  i_readDataLen    期望读取的数据长度
 * @param  o_pReadDatabuf   输出数据缓冲区指针
 * @param  o_pTxMsgID       输出发送消息 ID
 * @param  o_pTxMsgLength   输出发送消息长度
 * @return TRUE: 读取成功， FALSE: 无数据或失败
 */
bool TP_DriverReadDataFromTP(const uint32_t i_readDataLen,
                             uint8_t *o_pReadDatabuf,
                             uint32_t *o_pTxMsgID,
                             uint32_t *o_pTxMsgLength)
{
    bool        result = FALSE;
    tTPTxMsgHeader TPTxMsgHeader;

    ASSERT(0u == i_readDataLen);
    ASSERT(NULL_PTR == o_pReadDatabuf);
    ASSERT(NULL_PTR == o_pTxMsgID);
    ASSERT(NULL_PTR == o_pTxMsgLength);

#ifdef EN_LIN_TP
    result = LINTP_DriverReadDataFromLINTP(i_readDataLen,
                                           o_pReadDatabuf,
                                           &TPTxMsgHeader);
#endif

#ifdef EN_CAN_TP
    result = CANTP_DriverReadDataFromCANTP(i_readDataLen,
                                           o_pReadDatabuf,
                                           &TPTxMsgHeader);
#endif

    if(TRUE == result)
    {
        *o_pTxMsgID     = TPTxMsgHeader.TxMsgID;
        *o_pTxMsgLength = TPTxMsgHeader.TxMsgLength;
    }

    return result;
}

/**
 * @brief 注册中止发送消息的回调函数
 * @param i_pfAbortTxMsg 中止发送的回调函数指针
 */
void TP_RegisterAbortTxMsg(void (*i_pfAbortTxMsg)(void))
{
#ifdef EN_CAN_TP
    CANTP_RegisterAbortTxMsg((const tpfAbortTxMsg)i_pfAbortTxMsg);
#endif

#ifdef EN_LIN_TP
    LINTP_RegisterAbortTxMsg((const tpfAbortTxMsg)i_pfAbortTxMsg);
#endif
}

/**
 * @brief 执行 TP 发送成功回调（通知 UDS 层）
 */
void TP_DoTxMsgSuccesfulCallback(void)
{
#ifdef EN_LIN_TP
    LINTP_DoTxMsgSuccessfulCallBack();
#endif

#ifdef EN_CAN_TP
    CANTP_DoTxMsgSuccessfulCallBack();
#endif
}
