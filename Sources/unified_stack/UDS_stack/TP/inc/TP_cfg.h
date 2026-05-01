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
/*a signle message buf len*/
#define MAX_MESSAGE_LEN (64u)
#define RX_TP_QUEUE_ID ('R')  /*TP RX  FIFO ID*/
#define TX_TP_QUEUE_ID ('T')  /*TP TX  FIFO ID*/

/*defined FIFO length*/
#define TX_TP_QUEUE_LEN (50u)  /*UDS send message to  TP max length*/
#define RX_TP_QUEUE_LEN (150)  /*UDS read message from TP max length*/
//******************************** Defines **********************************//
//---------------------------------------------------------------------------//
//******************************** Typedefs *********************************//
/*tx message call back*/
typedef void (*tpfUDSTxMsgCallBack)(uint8_t);

typedef struct
{
	uint32_t msgID;                   /*message ID*/
	uint32_t dataLen;                 /*data length*/
	tpfUDSTxMsgCallBack pfCallBack; /*call back*/
}tUDSAndTPExchangeMsgInfo;

typedef enum
{
	TX_MSG_SUCCESSFUL = 0u,
	TX_MSG_FAILD,
	TX_MSG_TIMEOUT
}tTxMsgStatus;

typedef struct
{
	uint32_t TxMsgID;       /*Tx message ID*/
	uint32_t TxMsgLength;   /*TX message length*/
	uint32_t TxMsgCallBack; /*Tx message callback*/
}tTPTxMsgHeader;

typedef struct
{
	uint32_t rxDataLen;      /*RX can harware data len*/
	uint32_t rxDataId;      /*RX data len*/
	uint8_t aucDataBuf[MAX_MESSAGE_LEN];   /*RX data buf*/
}tRxMsgInfo;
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
//******************************** 函数声明 ***********************************//

#if defined (__cplusplus)
}
#endif

#endif /* UNIFIED_STACK_UDS_STACK_TP_INC_TP_CFG_H_ */
