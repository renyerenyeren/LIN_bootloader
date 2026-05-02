/*
 * TP_cfg.h
 *
 *  Created on: 2026年4月30日
 *      Author: redmiX
 */

#ifndef UNIFIED_STACK_UDS_STACK_TP_INC_TP_CFG_H_
#define UNIFIED_STACK_UDS_STACK_TP_INC_TP_CFG_H_

#if defined (__cplusplus)
extern "C" {
#endif

//******************************** Includes *********************************//
#include "includes.h"
//******************************** Includes *********************************//
//---------------------------------------------------------------------------//
//******************************** Defines **********************************//

/** @brief 单帧消息缓冲最大长度 */
#define MAX_MESSAGE_LEN          (64u)

/** @brief TP 接收 FIFO 队列标识 */
#define RX_TP_QUEUE_ID           ('R')

/** @brief TP 发送 FIFO 队列标识 */
#define TX_TP_QUEUE_ID           ('T')

/**
 * @brief UDS 层向 TP 发送消息的最大缓冲数量
 * @note  实际 FIFO 深度
 */
#define TX_TP_QUEUE_LEN          (50u)

/** @brief UDS 层从 TP 读取消息的最大缓冲数量 */
#define RX_TP_QUEUE_LEN          (150u)

//******************************** Defines **********************************//
//---------------------------------------------------------------------------//
//******************************** Typedefs *********************************//
/** @brief 发送消息回调函数类型 */
typedef void (*tpfUDSTxMsgCallBack)(uint8_t);

/**
 * @brief 发送消息状态枚举
 */
typedef enum
{
    TX_MSG_SUCCESSFUL = 0u,             ///< 发送成功
    TX_MSG_FAILD,                       ///< 发送失败
    TX_MSG_TIMEOUT                      ///< 发送超时
} tTxMsgStatus;

/**
 * @brief 底层收到的消息信息
 */
typedef struct
{
    uint32_t rxDataLen;                           ///< 接收数据长度
    uint32_t rxDataId;                            ///< 接收数据 ID
    uint8_t  aucDataBuf[MAX_MESSAGE_LEN];         ///< 接收数据缓冲区
} tRxMsgInfo;

/**
 * @brief UDS 与 TP 层间消息交换信息
 */
typedef struct
{
    uint32_t               msgID;                 ///< 消息 ID
    uint32_t               dataLen;               ///< 数据长度
    tpfUDSTxMsgCallBack  pfCallBack;            ///< 发送完成回调
} tUDSAndTPExchangeMsgInfo;

/**
 * @brief TP 发送帧头部信息
 */
typedef struct
{
    uint32_t TxMsgID;                             ///< 发送消息 ID
    uint32_t TxMsgLength;                         ///< 发送消息长度
    uint32_t TxMsgCallBack;                       ///< 发送消息回调（预留）
} tTPTxMsgHeader;
//******************************** Typedefs *********************************//
//---------------------------------------------------------------------------//
//**************************** Interface Structs ****************************//
//**************************** Interface Structs ****************************//
//---------------------------------------------------------------------------//
//******************************** Classes **********************************//
//******************************** Classes **********************************//
//---------------------------------------------------------------------------//
//**************************** extern  Variables ****************************//
//**************************** extern  Variables ****************************//
//---------------------------------------------------------------------------//
//******************************** 函数声明 ***********************************//
/**
 * @brief  获取当前 TP 配置的发送消息 ID
 * @return 发送消息 ID
 */
extern uint32_t TP_GetConfigTxMsgID(void);
/**
 * @brief  获取当前 TP 配置的接收功能 ID
 * @return 接收功能 ID
 */
extern uint32_t TP_GetConfigRxMsgFUNID(void);
/**
 * @brief  获取当前 TP 配置的接收物理 ID
 * @return 接收物理 ID
 */
extern uint32_t TP_GetConfigRxMsgPHYID(void);
#ifdef EN_LIN_TP
/**
 * @brief  获取当前 TP 配置的接收广播 ID（仅 LIN 有效）
 * @return 接收广播 ID
 */
extern uint32_t TP_GetConfigRxMsgBoardcastID(void);
#endif
/**
 * @brief 注册单帧发送完成回调函数
 * @param i_pfTxMsgCallBack 需注册的回调函数指针
 */
extern void TP_RegisterTransmittedAFrmaeMsgCallBack(
                         const tpfUDSTxMsgCallBack i_pfTxMsgCallBack);
/**
 * @brief 执行单帧发送完成回调（并清除回调）
 * @param i_result 发送结果状态码
 */
extern void TP_DoTransmittedAFrameMsgCallBack(const uint8_t i_result);
/**
 * @brief 将驱动层收到的数据写入对应 TP 模块
 * @param i_RxID      接收消息 ID
 * @param i_RxDataLen 接收数据长度
 * @param i_pRxDataBuf接收数据缓冲区指针
 * @return TRUE: 写入成功， FALSE: 写入失败
 */
extern bool TP_DriverWriteDataInTP(const uint32_t i_RxID,
                                   const uint32_t i_RxDataLen,
                                   const uint8_t *i_pRxDataBuf);
/**
 * @brief  从对应 TP 模块读取待发送数据
 * @param  i_readDataLen   期望读取的数据长度
 * @param  o_pReadDatabuf  输出数据缓冲区指针
 * @param  o_pTxMsgID      输出发送消息 ID
 * @param  o_pTxMsgLength  输出发送消息长度
 * @return TRUE: 读取成功， FALSE: 无数据或失败
 */
extern bool TP_DriverReadDataFromTP(const uint32_t i_readDataLen,
                                    uint8_t *o_pReadDatabuf,
                                    uint32_t *o_pTxMsgID,
                                    uint32_t *o_pTxMsgLength);
/**
 * @brief 注册中止发送消息的回调函数
 * @param i_pfAbortTxMsg 中止发送的回调函数指针
 */
extern void TP_RegisterAbortTxMsg(void (*i_pfAbortTxMsg)(void));
/**
 * @brief 执行 TP 发送成功回调（通知 UDS 层）
 */
extern void TP_DoTxMsgSuccesfulCallback(void);
//******************************** 函数声明 ***********************************//

#if defined (__cplusplus)
}
#endif

#endif /* UNIFIED_STACK_UDS_STACK_TP_INC_TP_CFG_H_ */
