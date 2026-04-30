/*
 * LIN_tp_cfg.h
 *
 *  Created on: 2026年4月30日
 *      Author: redmiX
 */

#ifndef UNIFIED_STACK_UDS_STACK_TP_INC_LIN_TP_LIN_TP_CFG_H_
#define UNIFIED_STACK_UDS_STACK_TP_INC_LIN_TP_LIN_TP_CFG_H_

#if defined (__cplusplus)
extern "C" {
#endif

//******************************** Includes *********************************//
#include "includes.h"

#ifdef EN_LIN_TP
#include "TP_cfg.h"
//******************************** Includes *********************************//
//---------------------------------------------------------------------------//
//******************************** Defines **********************************//
/**
 * @brief 单帧最大数据长度
 */
#define DATA_LEN                  (7u)

/**
 * @brief 单帧(SF)最大数据长度
 */
#define SF_DATA_MAX_LEN           (6u)

/**
 * @brief 首帧(FF)最小数据长度
 */
#define FF_DATA_MIN_LEN           (7u)

/**
 * @brief 连续帧(CF)最大数据长度
 */
#define CF_DATA_MAX_LEN           (6u)

/**
 * @brief 首帧(FF)最大数据总长度
 */
#define MAX_CF_DATA_LEN           (150u)
//******************************** Defines **********************************//
//---------------------------------------------------------------------------//
//******************************** Typedefs *********************************//
/**
 * @brief UDS ID 类型定义
 */
typedef uint32_t tUdsId;

/**
 * @brief UDS 数据长度类型定义
 */
typedef uint32_t tUdsLen;

/**
 * @brief 网络层时间参数类型定义
 */
typedef uint16_t tNetTime;

/**
 * @brief 块大小(BS)参数类型定义
 */
typedef uint16_t tBlockSize;

/**
 * @brief 网络层发送回调函数类型
 */
typedef void (*tpfNetTxCallBack)(void);

/**
 * @brief 网络层发送消息函数类型
 * @param i_xTxId 发送ID
 * @param i_DataLen 发送数据长度
 * @param i_pDataBuf 发送数据缓冲区
 * @param i_pfNetTxCallBack 发送完成回调
 * @param i_Timeout 发送超时时间(ms)
 * @return 发送结果（0-成功，非0-失败）
 */
typedef uint8_t (*tNetTxMsg)(const tUdsId, 
                             const uint16_t, 
                             const uint8_t *, 
                             const tpfNetTxCallBack, 
                             const uint32_t);

/**
 * @brief 网络层接收消息函数类型
 * @param o_pxRxId 输出接收ID
 * @param o_pRxDataLen 输出接收数据长度
 * @param o_pRxBuf 输出接收数据缓冲区
 * @return 接收结果（0-成功，非0-失败）
 */
typedef uint8_t (*tNetRx)(tUdsId *, 
                          uint8_t *, 
                          uint8_t *);

/**
 * @brief LIN TP 数据长度类型定义
 */
typedef uint16_t tLINTpDataLen;

/**
 * @brief 中止发送消息回调函数类型
 */
typedef void (*tpfAbortTxMsg)(void);
//******************************** Typedefs *********************************//
//---------------------------------------------------------------------------//
//**************************** Interface Structs ****************************//
//**************************** Interface Structs ****************************//
//---------------------------------------------------------------------------//
//******************************** Classes **********************************//
/**
 * @brief LIN TP 网络层配置结构体
 */
typedef struct
{
    // 1. 调度配置
    uint8_t ucCalledPeriod;          // TP 主函数调用周期（ms）
    
    // 2. 地址配置（LIN 诊断地址）
    tUdsId xRxBoardcastId;           // 接收广播 ID（如 0x7DF）
    tUdsId xRxFunId;                 // 接收功能 ID（如 0x7E0）
    tUdsId xRxPhyId;                 // 接收物理 ID（如 0x7E8）
    tUdsId xTxId;                    // 发送 ID（如 0x7E0）
    
    // 3. 协议参数（ISO 17987-2 超时时间）
    tBlockSize xBlockSize;           // 块大小(BS)：连续帧数量
    tNetTime xSTmin;                 // STmin：连续帧最小间隔
    tNetTime xNAs;                   // N_As：发送方等待响应超时
    tNetTime xNAr;                   // N_Ar：接收方等待响应超时
    tNetTime xNBs;                   // N_Bs：发送方等待流控超时
    tNetTime xNBr;                   // N_Br：接收方等待流控超时
    tNetTime xNCs;                   // N_Cs：发送方等待连续帧超时
    tNetTime xNCr;                   // N_Cr：接收方等待连续帧超时
    
    // 4. 阻塞发送配置
    uint32_t txBlockingMaxTimeMs;    // 发送阻塞最大时间（0=非阻塞）
    
    // 5. 驱动函数注入
    tNetTxMsg pfNetTxMsg;            // 网络层发送函数
    tNetRx pfNetRx;                  // 网络层接收函数
    tpfAbortTxMsg pfAbortTXMsg;      // 中止发送函数
}tUdsLINNetLayerCfg;
//******************************** Classes **********************************//
//---------------------------------------------------------------------------//
//**************************** extern  Variables ****************************//
/**
 * @brief LIN TP 网络层全局配置信息
 */
extern const tUdsLINNetLayerCfg g_stUdsLINNetLayerCfgInfo;
//**************************** extern  Variables ****************************//
//---------------------------------------------------------------------------//
//******************************** 函数声明 ***********************************//
/**
 * @brief 获取LIN TP配置的接收广播消息ID
 * @return 配置的接收广播ID
 */
extern tUdsId LINTP_GetConfigRxMsgBroadcastID(void);

/**
 * @brief 获取LIN TP配置的接收功能消息ID
 * @return 配置的接收功能ID
 */
extern tUdsId LINTP_GetConfigRxMsgFUNID(void);

/**
 * @brief 获取LIN TP配置的接收物理消息ID
 * @return 配置的接收物理ID
 */
extern tUdsId LINTP_GetConfigRxMsgPHYID(void);

/**
 * @brief 获取LIN TP配置的发送消息ID
 * @return 配置的TX ID
 */
extern tUdsId LINTP_GetConfigTxMsgID(void);

/**
 * @brief 获取LIN TP配置的发送函数句柄
 * @return 发送函数指针
 */
extern tNetTxMsg LINTP_GetConfigTxHandle(void);

/**
 * @brief 获取LIN TP配置的接收函数句柄
 * @return 接收函数指针
 */
extern tNetRx LINTP_GetConfigRxHandle(void);

/**
 * @brief 检查接收消息ID是否有效
 * @param i_receiveMsgID 待检查的接收ID
 * @return TRUE-有效，FALSE-无效
 */
extern bool LINTP_IsReceivedMsgIDValid(const uint32_t i_receiveMsgID);

/**
 * @brief 向LIN TP写入数据
 * @param i_RxNAD 接收节点地址
 * @param i_dataLen 写入数据长度
 * @param i_pDataBuf 写入数据缓冲区
 * @return TRUE-成功，FALSE-失败
 */
extern bool LINTP_DriverWriteDataInLINTP(const uint32_t i_RxNAD, 
                                         const uint32_t i_dataLen, 
                                         const uint8_t *i_pDataBuf);

/**
 * @brief 从LIN TP读取数据
 * @param i_readDataLen 期望读取的数据长度
 * @param o_pReadDataBuf 输出数据缓冲区
 * @param o_pstTxMsgHeader 输出消息头信息
 * @return TRUE-成功，FALSE-失败
 */
extern bool LINTP_DriverReadDataFromLINTP(const uint32_t i_readDataLen, 
                                          uint8_t *o_pReadDataBuf, 
                                          tTPTxMsgHeader *o_pstTxMsgHeader);

/**
 * @brief 注册中止发送消息函数到总线层
 * @param i_pfAbortTxMsg 中止发送回调函数
 */
extern void LINTP_RegisterAbortTxMsg(const tpfAbortTxMsg i_pfAbortTxMsg);

/**
 * @brief 执行发送消息成功回调
 */
extern void LINTP_DoTxMsgSuccessfulCallBack(void);
//******************************** 函数声明 ***********************************//

#if defined (__cplusplus)
}
#endif

#endif /*#ifdef EN_LIN_TP*/
#endif /* UNIFIED_STACK_UDS_STACK_TP_INC_LIN_TP_LIN_TP_CFG_H_ */
