/*
 * TP.h
 *
 *  Created on: 2026年4月30日
 *      Author: redmiX
 */

#ifndef UNIFIED_STACK_UDS_STACK_TP_INC_TP_H_
#define UNIFIED_STACK_UDS_STACK_TP_INC_TP_H_

#if defined (__cplusplus)
extern "C" {
#endif

//******************************** Includes *********************************//
#include "includes.h"
#include "TP_cfg.h"

#ifdef EN_CAN_TP
#include "can_tp.h"
#endif /* EN_CAN_TP */

#ifdef EN_LIN_TP
#include "LIN_TP.h"
#endif /* EN_LIN_TP */
//******************************** Includes *********************************//
//---------------------------------------------------------------------------//
//******************************** Defines **********************************//
//******************************** Defines **********************************//
//---------------------------------------------------------------------------//
//******************************** Typedefs *********************************//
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
 * @brief 初始化TP模块
 *
 * 根据配置初始化CAN TP和LIN TP子模块。
 *
 * @return none
 * @note 需在系统启动阶段调用一次。
 */
extern void TP_Init(void);

/**
 * @brief TP模块主函数
 *
 * 周期性调用该函数以运行TP模块状态机。
 *
 * @return none
 * @note 需按固定周期调用。
 */
extern void TP_MainFun(void);

/**
 * @brief TP系统节拍控制
 *
 * 用于TP模块的系统节拍计数和超时管理。
 *
 * @return none
 * @note 通常由定时器中断周期性调用。
 */
extern void TP_SystemTickCtl(void);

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
extern bool TP_ReadAFrameDataFromTP(uint32_t *o_pRxMsgID,
                                    uint32_t *o_pxRxDataLen,
                                    uint8_t  *o_pDataBuf);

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
extern bool TP_WriteAFrameDataInTP(const uint32_t i_TxMsgID,
                                   const tpfUDSTxMsgCallBack i_pfUDSTxMsgCallBack,
                                   const uint32_t i_xTxDataLen,
                                   const uint8_t *i_pDataBuf);

/**
 * @brief 反初始化TP模块
 *
 * 释放TP模块占用的资源。
 *
 * @return none
 * @note 当前实现为空。
 */
extern void TP_Deinit(void);

//******************************** 函数声明 ***********************************//

#if defined (__cplusplus)
}
#endif

#endif /* UNIFIED_STACK_UDS_STACK_TP_INC_TP_H_ */
