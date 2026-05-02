/*
 * LIN_tp.c
 *
 *  Created on: 2026年4月30日
 *      Author: redmiX
 */

//******************************** Includes *********************************//
#include "includes.h"

#ifdef EN_LIN_TP
#include "LIN_tp.h"
#include "TP_cfg.h"
//******************************** Includes *********************************//
//---------------------------------------------------------------------------//
//******************************** Typedefs *********************************//
/*********************************************************
**	SF	--	单帧（Single Frame）
**	FF	--	首帧（First Frame）
**	FC	--	流控帧（Flow Control） LIN TP（ISO 17987-2）中实际没有流控帧
**	CF	--	连续帧（Consecutive Frame）
*********************************************************/

/**
 * @brief LIN TP 工作状态枚举
 */
typedef enum
{
    LINTP_IDLE,        ///< 空闲状态
    LINTP_RX_SF,       ///< 等待单帧接收
    LINTP_RX_FF,       ///< 等待首帧接收
    LINTP_RX_CF,       ///< 等待连续帧接收
    LINTP_TX_SF,       ///< 发送单帧
    LINTP_TX_FF,       ///< 发送首帧
    LINTP_TX_CF,       ///< 发送连续帧
    LINTP_WAITTING_TX, ///< 等待发送
    WAIT_CONFIRM       ///< 等待确认 
} tLINTpWorkStatus;

/**
 * @brief 网络帧类型
 */
typedef enum
{
    SF, ///< 单帧
    FF, ///< 首帧
    CF  ///< 连续帧
} tNetWorkFrameType;

/**
 * @brief 流控状态
 */
typedef enum
{
    CONTINUE_TO_SEND, ///< 继续发送
    WAIT_FC,          ///< 等待流控
    OVERFLOW_BUF      ///< 缓冲区溢出 
} tFlowStatus;

/**
 * @brief 网络结果代码
 */
typedef enum
{
    N_OK = 0,         ///< 成功完成
    N_TIMEOUT_A,      ///< N_Ar/N_As 超时
    N_TIMEOUT_Bs,     ///< N_Bs 超时
    N_TIMEOUT_Cr,     ///< N_Cr 超时
    N_WRONG_SN,       ///< 非预期的序列号
    N_INVALID_FS,     ///< 收到无效的流控状态
    N_UNEXP_PDU,      ///< 收到非预期的 PDU
    N_WTF_OVRN,       ///< 流控等待计数器溢出
    N_BUFFER_OVFLW,   ///< 接收端缓冲区溢出
    N_ERROR           ///< 通用错误
} tN_Result;

/**
 * @brief LIN TP 发送消息状态
 */
typedef enum
{
    LINTP_TX_MSG_IDLE = 0, ///< 发送消息空闲
    LINTP_TX_MSG_SUCC,     ///< 发送消息成功
    LINTP_TX_MSG_FAIL,     ///< 发送消息失败
    LINTP_TX_MSG_WAITTING  ///< 等待发送消息
} tLINTPTxMsgStatus;

/**
 * @brief LIN TP 数据信息
 */
typedef struct
{
    tUdsId xLINTpId;                    ///< 报文 ID
    tLINTpDataLen xPduDataLen;          ///< PDU 数据长度 (接收/发送)
    tLINTpDataLen xFFDataLen;           ///< 首帧数据长度
    uint8_t aDataBuf[MAX_CF_DATA_LEN];  ///< 数据缓冲区
} tLINTpDataInfo;

/**
 * @brief LIN TP 信息
 */
typedef struct
{
    uint8_t ucSN;                    ///< 序列号
    uint8_t ucBlockSize;             ///< 块大小
    tNetTime xSTmin;                 ///< STmin 时间
    tNetTime xMaxWatiTimeout;        ///< 超时值
    tLINTpDataInfo stLINTpDataInfo;  ///< 数据信息
} tLINTpInfo;

/**
 * @brief LIN TP 消息结构
 */
typedef struct
{
    uint8_t isFree;               ///< 消息状态 (TRUE = 空闲)
    tUdsId xMsgId;                ///< 收到的消息 ID
    uint8_t msgLen;               ///< 收到的消息长度
    uint8_t aMsgBuf[DATA_LEN];    ///< 消息数据缓冲区
} tLINTpMsg;

/**
 * @brief LIN TP 处理函数指针类型
 * @param i_pLINTpMsg LIN TP 消息结构体指针（包含收发数据、地址、长度、NAD等信息）
 * @param i_pLINTpWorkStatus LIN TP 运行状态指针（记录当前状态机、超时计数、序列号SN、错误码等）
 * @return 执行结果（N_OK/N_TIMEOUT_A/N_TIMEOUT_Cr/N_WRONG_SN等网络层标准结果）
 */
typedef tN_Result (*tpfLINTpFun)(tLINTpMsg *, tLINTpWorkStatus *);

/**
 * @brief LIN TP 函数信息
 */
typedef struct
{
    tLINTpWorkStatus eLINTpStaus;  ///< LIN TP 状态
    tpfLINTpFun pfLINTpFun;        ///< 函数指针
} tLINTpFunInfo;
//******************************** Typedefs *********************************//
//---------------------------------------------------------------------------//
//******************************** Defines **********************************//
//******************************** Defines **********************************//
//---------------------------------------------------------------------------//
//******************************** Macros ***********************************//
//===========================================================================
//=========================== 时间转换宏 ====================================
//===========================================================================
/** @brief 将时间值转换为 tick 次数 */
#define LINTpTimeToCount(xTime)                    \
((xTime) / g_stUdsLINNetLayerCfgInfo.ucCalledPeriod)

//===========================================================================
//=========================== 帧类型判断宏 ==================================
//===========================================================================

/** @brief 检查帧是否为单帧 */
#define IsSF(xNetWorkFrameType)                    \
((((xNetWorkFrameType) >> 4u) == SF) ? TRUE : FALSE)

/** @brief 检查帧是否为首帧 */
#define IsFF(xNetWorkFrameType)                    \
((((xNetWorkFrameType) >> 4u) == FF) ? TRUE : FALSE)

/** @brief 检查帧是否为连续帧 */
#define IsCF(xNetWorkFrameType)                    \
((((xNetWorkFrameType) >> 4u) == CF) ? TRUE : FALSE)

/** @brief 检查帧是否为流控帧 */
#define IsFC(xNetWorkFrameType)                    \
((((xNetWorkFrameType) >> 4u) == FC) ? TRUE : FALSE)

//===========================================================================
//=========================== 序列号管理宏 ==================================
//===========================================================================
/** @brief 检查收到的序列号是否有效 */
#define IsRevSNValid(xSN)                                     \
((gs_stLINTPRxDataInfo.ucSN == ((xSN) & 0x0Fu)) ? TRUE : FALSE)

/** @brief 递增并翻转接收序列号 */
#define AddWaitSN()                                           \
do{                                                           \
    gs_stLINTPRxDataInfo.ucSN++;                              \
    if(gs_stLINTPRxDataInfo.ucSN > 0x0Fu)                     \
    {                                                         \
        gs_stLINTPRxDataInfo.ucSN = 0u;                       \
    }                                                         \
}while(0u)

/** @brief 设置期望的序列号 */
#define SetWaitSN(xSN)                                        \
    (gs_stLINTPRxDataInfo.ucSN = xSN)

/** @brief 在消息缓冲区中设置发送序列号 */
#define SetTxSN(pucSNBuf)                                     \
    (*(pucSNBuf) = gs_stLINTPTxDataInfo.ucSN | (*(pucSNBuf) & 0xF0u))

/** @brief 递增并翻转发送序列号 */
#define AddTxSN()                                             \
do{                                                           \
    gs_stLINTPTxDataInfo.ucSN++;                              \
    if(gs_stLINTPTxDataInfo.ucSN > 0x0Fu)                     \
    {                                                         \
        gs_stLINTPTxDataInfo.ucSN = 0u;                       \
    }                                                         \
}while(0u)

//===========================================================================
//=========================== 帧长度解析宏 ==================================
//===========================================================================
/** @brief 从接收数据中提取帧数据长度 */
#define GetFrameLen(pucRevData, pxDataLen)                         \
do{                                                                \
    if(TRUE == IsFF(pucRevData[0u]))                               \
    {                                                              \
        *(pxDataLen) = ((uint16_t)(pucRevData[0u] & 0x0fu) << 8u) |\
                       (uint16_t)pucRevData[1u];                   \
    }                                                              \
    else                                                           \
    {                                                              \
        *(pxDataLen) = (uint8_t)(pucRevData[0u] & 0x0fu);          \
    }                                                              \
}while(0u)

/** @brief 保存接收到的首帧数据长度 */
#define SaveFFDataLen(i_xRevFFDataLen)                             \
    (gs_stLINTPRxDataInfo.stLINTpDataInfo.xFFDataLen = i_xRevFFDataLen)

/** @brief 设置发送的单帧数据长度 */
#define SetTxSFDataLen(pucSFDataLenBuf, xTxSFDataLen)              \
do{                                                                \
    *(pucSFDataLenBuf) &= 0xF0u;                                   \
    (*(pucSFDataLenBuf) |= (xTxSFDataLen));                        \
}while(0u)

/** @brief 设置发送的首帧数据长度 */
#define SetTxFFDataLen(pucTxFFDataLenBuf, xTxFFDataLen)            \
do{                                                                \
    *(pucTxFFDataLenBuf + 0u) &= 0xF0u;                            \
    *(pucTxFFDataLenBuf + 0u) |= (uint8_t)((xTxFFDataLen) >> 8u);  \
    *(pucTxFFDataLenBuf + 1u) |= (uint8_t)(xTxFFDataLen);          \
}while(0u)

//===========================================================================
//=========================== 流控与块大小宏 ================================
//===========================================================================
/** @brief 在流控中设置块大小 */
#define SetBlockSize(pucBSBuf, xBlockSize)            \
    (*(pucBSBuf) = (uint8_t)(xBlockSize))

/** @brief 块大小计数器递增 */
#define AddBlockSize()                                \
do{                                                   \
    if(0u != g_stUdsLINNetLayerCfgInfo.xBlockSize)    \
    {                                                 \
        gs_stLINTPRxDataInfo.ucBlockSize++;           \
    }                                                 \
}while(0u)

/** @brief 检查块大小是否超出 */
#define IsRxBlockSizeOverflow()                       \
    (((0u != g_stUdsLINNetLayerCfgInfo.xBlockSize) && \
      (gs_stLINTPRxDataInfo.ucBlockSize >= g_stUdsLINNetLayerCfgInfo.xBlockSize)) \
     ? TRUE : FALSE)

/** @brief 在流控中设置流控状态 */
#define SetFS(pucFsBuf, xFlowStatus)                  \
    (*(pucFsBuf) = (*(pucFsBuf) & 0xF0u) | (uint8_t)(xFlowStatus))

/** @brief 从接收数据中获取流控状态 */
#define GetFS(ucFlowStaus, pxFlowStatusBuf)           \
    (*(pxFlowStatusBuf) = (ucFlowStaus) & 0x0Fu)

//===========================================================================
//=========================== STmin 定时管理宏 =============================
//===========================================================================
/** @brief 在流控中设置 STmin */
#define SetSTmin(pucSTminBuf, xSTmin)                                \
    (*(pucSTminBuf) = (uint8_t)(xSTmin))

/** @brief 设置 STmin 等待定时器 */
#define SetWaitSTmin()                                               \
    (gs_stLINTPRxDataInfo.xSTmin = LINTpTimeToCount(g_stUdsLINNetLayerCfgInfo.xSTmin))

/** @brief 检查 STmin 定时器是否超时 */
#define IsSTminTimeOut()                                             \
    ((0u == gs_stLINTPRxDataInfo.xSTmin) ? TRUE : FALSE)

/** @brief 设置发送 STmin 定时器 */
#define SetTxSTmin()                                                 \
    (gs_stLINTPTxDataInfo.xSTmin = LINTpTimeToCount(gs_xLINTPTxSTmin))

/** @brief 保存发送 STmin 值 */ 
#define SaveTxSTmin(xTxSTmin)                                        \
    (gs_xLINTPTxSTmin = xTxSTmin)

/** @brief 检查发送 STmin 定时器是否超时 */
#define IsTxSTminTimeout()                                           \
    ((0u == gs_stLINTPTxDataInfo.xSTmin) ? TRUE : FALSE)

//===========================================================================
//=========================== 超时定时器管理宏 =============================
//===========================================================================
/** @brief 设置接收等待帧超时 */
#define SetRxWaitFrameTime(xWaitTimeout)                                  \
do{                                                                       \
    gs_stLINTPRxDataInfo.xMaxWatiTimeout = LINTpTimeToCount(xWaitTimeout);\
    gs_LINTPTxMsgMaxWaitTime = gs_stLINTPRxDataInfo.xMaxWatiTimeout;      \
}while(0u)

/** @brief 为接收帧设置接收消息等待时间 */
#define RXFrame_SetRxMsgWaitTime(xWaitTimeout)                            \
    SetRxWaitFrameTime(xWaitTimeout)

/** @brief 为接收帧设置发送消息等待时间 */
#define RXFrame_SetTxMsgWaitTime(xWaitTimeout)                            \
    SetRxWaitFrameTime(xWaitTimeout)

/** @brief 设置发送等待帧超时 */
#define SetTxWaitFrameTime(xWaitTime)                                     \
do{                                                                       \
    gs_stLINTPTxDataInfo.xMaxWatiTimeout = LINTpTimeToCount(xWaitTime);   \
    gs_LINTPTxMsgMaxWaitTime = gs_stLINTPTxDataInfo.xMaxWatiTimeout;      \
}while(0u)

/** @brief 为发送帧设置发送消息等待时间 */
#define TXFrame_SetTxMsgWaitTime(xWaitTime)                               \
    SetTxWaitFrameTime(xWaitTime)

/** @brief 为发送帧设置接收消息等待时间 */
#define TXFrame_SetRxMsgWaitTime(xWaitTime)                               \
    SetTxWaitFrameTime(xWaitTime)

/** @brief 检查等待流控超时 */
#define IsWaitFCTimeout()                                                 \
    ((0u == gs_stLINTPRxDataInfo.xMaxWatiTimeout) ? TRUE : FALSE)

/** @brief 检查等待连续帧超时 */
#define IsWaitCFTimeout()                                                 \
    ((0u == gs_stLINTPRxDataInfo.xMaxWatiTimeout) ? TRUE : FALSE)

/** @brief 检查发送等待帧超时 */
#define IsTxWaitFrameTimeout()                                            \
    ((0u == gs_stLINTPTxDataInfo.xMaxWatiTimeout) ? TRUE : FALSE)

/** @brief 检查发送消息等待超时 */
#define IsTxMsgWaittingFrameTimeout()                                     \
    ((0u == gs_LINTPTxMsgMaxWaitTime) ? TRUE : FALSE)

//===========================================================================
//=========================== 接收数据管理宏 ================================
//===========================================================================
/** @brief 清空接收数据缓冲区 */
#define ClearRevDataBuf()                                               \
do{                                                                     \
    fsl_memset(&gs_stLINTPRxDataInfo, 0u, sizeof(gs_stLINTPRxDataInfo));\
}while(0u)

/** @brief 增加接收数据长度 */
#define AddRevDataLen(xRevDataLen)                                      \
    (gs_stLINTPRxDataInfo.stLINTpDataInfo.xPduDataLen += (xRevDataLen))

/** @brief 检查是否所有连续帧已接收完毕 */
#define IsReciveCFAll(xCFDataLen)                                       \
    (((gs_stLINTPRxDataInfo.stLINTpDataInfo.xPduDataLen +               \
       (uint8_t)(xCFDataLen)) >=                                        \
      gs_stLINTPRxDataInfo.stLINTpDataInfo.xFFDataLen) ? TRUE : FALSE)

/** @brief 保存收到的消息 ID */
#define SaveRxMsgId(xMsgId)                                             \
    (gs_stLINTPRxDataInfo.stLINTpDataInfo.xLINTpId = (xMsgId))

//===========================================================================
//=========================== 发送数据管理宏 ================================
//===========================================================================
/** @brief 增加已发送数据长度 */
#define AddTxDataLen(xTxDataLen)                                           \
    (gs_stLINTPTxDataInfo.stLINTpDataInfo.xPduDataLen += (xTxDataLen))

/** @brief 检查所有数据是否已发送完毕 */
#define IsTxAll()                                                          \
    ((gs_stLINTPTxDataInfo.stLINTpDataInfo.xPduDataLen >=                  \
      gs_stLINTPTxDataInfo.stLINTpDataInfo.xFFDataLen) ? TRUE : FALSE)

/** @brief 检查发送数据长度是否超过单帧最大值 */
#define IsTxDataLenOverflowSF()                                            \
    ((gs_stLINTPTxDataInfo.stLINTpDataInfo.xFFDataLen > SF_DATA_MAX_LEN) ? TRUE : FALSE)

/** @brief 检查发送数据长度是否为零 */
#define IsTxDataLenLessSF()                                                \
    ((0u == gs_stLINTPTxDataInfo.stLINTpDataInfo.xFFDataLen) ? TRUE : FALSE)

//===========================================================================
//=========================== 状态机管理宏 ==================================
//===========================================================================
/** @brief 获取当前 LIN TP 状态 */
#define GetCurLINTpStatus()         \
    (gs_eLINTpWorkStatus)

/** @brief 设置当前 LIN TP 状态 */
#define SetCurLINTpSatus(status)    \
do{                                 \
    gs_eLINTpWorkStatus = status;   \
}while(0u)

/** @brief 获取当前 LIN TP 状态指针 */
#define GetCurLINTpStatusPtr()      \
    (&gs_eLINTpWorkStatus)

//===========================================================================
//=========================== 消息缓冲区管理宏 ==============================
//===========================================================================
/** @brief 清空 LIN TP 接收消息缓冲区 */
#define ClearLINTpRxMsgBuf(pMsgInfo)\
do{                                 \
    (pMsgInfo)->isFree = TRUE;      \
    (pMsgInfo)->msgLen = 0u;        \
    (pMsgInfo)->xMsgId = 0u;        \
}while(0u)
//******************************** Macros ***********************************//
//---------------------------------------------------------------------------//
//******************************** 函数声明   *********************************//
static tN_Result LINTP_DoLINTPIdle          (tLINTpMsg * m_stMsgInfo, 
                                             tLINTpWorkStatus *m_peNextStatus);
static tN_Result LINTP_DoReceiveSF          (tLINTpMsg * m_stMsgInfo, 
                                             tLINTpWorkStatus *m_peNextStatus);
static tN_Result LINTP_DoReceiveFF          (tLINTpMsg * m_stMsgInfo, 
                                             tLINTpWorkStatus *m_peNextStatus);
static tN_Result LINTP_DoReceiveCF          (tLINTpMsg * m_stMsgInfo, 
                                             tLINTpWorkStatus *m_peNextStatus);
static tN_Result LINTP_DoTransmitSF         (tLINTpMsg * m_stMsgInfo, 
                                             tLINTpWorkStatus *m_peNextStatus);
static tN_Result LINTP_DoTransmitFF         (tLINTpMsg * m_stMsgInfo, 
                                             tLINTpWorkStatus *m_peNextStatus);
static tN_Result LINTP_DoTransmitCF         (tLINTpMsg * m_stMsgInfo, 
                                             tLINTpWorkStatus *m_peNextStatus);
static tN_Result LINTP_DoWaittingTxMsg      (tLINTpMsg * m_stMsgInfo, 
                                             tLINTpWorkStatus *m_peNextStatus);

static uint8_t LINTP_SetFrameType           (const tNetWorkFrameType i_eFrameType, 
                                             uint8_t *o_pucFrameType);
static uint8_t LINTP_CopyAFrameDataInRxFifo (const tUdsId i_xRxCanID, 
                                             const tLen i_xRxDataLen,
                                             const uint8_t *i_pucDataBuf);
static uint8_t LINTP_CopyAFrameFromFifoToBuf(tUdsId *o_pxTxCanID, 
                                             uint8_t *o_pucTxDataLen,
                                             uint8_t *o_pucDataBuf);

static void LINTP_SetTxMsgStatus            (const tLINTPTxMsgStatus i_eTxMsgStatus);
static void LINTP_TxMsgSuccessfulCallBack   (void);
static void LINTP_DoTransmitSFCallBack      (void);
static void LINTP_DoTransmitFFCallBack      (void);
static void LINTP_DoTransmitCFCallBack      (void);
static void LINTP_RegisterTxMsgCallBack     (const tpfNetTxCallBack i_pfNetTxCallBack);
static void LINTP_DoRegisterTxMsgCallBack   (void);
//******************************** 函数声明   *********************************//
//---------------------------------------------------------------------------//
//******************************** Variables ********************************//
///< LIN TP 发送数据信息
static tLINTpInfo gs_stLINTPTxDataInfo;   
///< 发送 STmin                 
static tNetTime gs_xLINTPTxSTmin = 0u; 
///< LIN TP 接收数据信息                    
static tLINTpInfo gs_stLINTPRxDataInfo;         
///< 发送消息最大等待时间           
static uint32_t gs_LINTPTxMsgMaxWaitTime = 0u;  
///< 当前 LIN TP 工作状态             
static tLINTpWorkStatus gs_eLINTpWorkStatus = LINTP_IDLE;  
 ///< 发送消息状态
static tLINTPTxMsgStatus gs_eLINTPTxMsStatus = LINTP_TX_MSG_IDLE;
///< 发送消息回调函数
static tpfNetTxCallBack gs_pfLINTPTxMsgCallBack = NULL_PTR;       
/**
 * @brief LIN TP 状态机处理函数映射表
 * @details 存储 LIN TP 各状态与对应处理函数的映射关系
 *          根据当前 TP 状态自动匹配执行对应的处理逻辑
 */
const static tLINTpFunInfo gs_astLINTpFunInfo[] = {
    {LINTP_IDLE,        LINTP_DoLINTPIdle},
    {LINTP_RX_SF,       LINTP_DoReceiveSF},
    {LINTP_RX_FF,       LINTP_DoReceiveFF},
    {LINTP_RX_CF,       LINTP_DoReceiveCF},
    {LINTP_TX_SF,       LINTP_DoTransmitSF},
    {LINTP_TX_FF,       LINTP_DoTransmitFF},
    {LINTP_TX_CF,       LINTP_DoTransmitCF},
    {LINTP_WAITTING_TX, LINTP_DoWaittingTxMsg}
};
//******************************** Variables ********************************//
//---------------------------------------------------------------------------//
//******************************** Functions ********************************//
/**
 * @brief 初始化 LIN TP 链表和 FIFO
 */
void LINTP_Init(void)
{
    //1. 定义错误码变量
    tErrorCode eStatus;

    //2. 申请TP层接收FIFO，失败则打印错误并卡死
    ApplyFifo(RX_TP_QUEUE_LEN, RX_TP_QUEUE_ID, &eStatus);
    if(ERRO_NONE != eStatus)
    {
        TP_DebugPrintf("申请接收 FIFO 出错！\n");
        while(1);
    }

    //3. 申请TP层发送FIFO，失败则打印错误并卡死
    ApplyFifo(TX_TP_QUEUE_LEN, TX_TP_QUEUE_ID, &eStatus);
    if(ERRO_NONE != eStatus)
    {
        TP_DebugPrintf("申请发送 FIFO 出错！\n");
        while(1);
    }

    //4. 申请总线接收FIFO，失败则打印错误并卡死
    ApplyFifo(RX_BUS_FIFO_LEN, RX_BUS_FIFO, &eStatus);
    if(ERRO_NONE != eStatus)
    {
        TP_DebugPrintf("申请总线接收 FIFO 出错！\n");
        while(1);
    }

    //5. 申请总线发送FIFO，失败则打印错误并卡死
    ApplyFifo(TX_BUS_FIFO_LEN, TX_BUS_FIFO, &eStatus);
    if(ERRO_NONE != eStatus)
    {
        TP_DebugPrintf("申请总线发送 FIFO 出错！\n");
        while(1);
    }
}

/**
 * @brief LIN TP 系统节拍控制
 *
 * 该函数应由系统周期性调用。
 */
void LINTP_SytstemTickControl(void)
{
    //1. 接收端STmin最小间隔定时器倒计时
    if(gs_stLINTPRxDataInfo.xSTmin)
    {
        gs_stLINTPRxDataInfo.xSTmin--;
    }
    
    //2. 接收端最大等待超时定时器倒计时
    if(gs_stLINTPRxDataInfo.xMaxWatiTimeout)
    {
        gs_stLINTPRxDataInfo.xMaxWatiTimeout--;
    }
    
    //3. 发送端STmin最小间隔定时器倒计时
    if(gs_stLINTPTxDataInfo.xSTmin)
    {
        gs_stLINTPTxDataInfo.xSTmin--;
    }
    
    //4. 发送端最大等待超时定时器倒计时
    if(gs_stLINTPTxDataInfo.xMaxWatiTimeout)
    {
        gs_stLINTPTxDataInfo.xMaxWatiTimeout--;
    }

    //5. 全局发送消息最大等待时间倒计时
    if(gs_LINTPTxMsgMaxWaitTime)
    {
        gs_LINTPTxMsgMaxWaitTime--;
    }
}

/**
 * @brief LIN TP 主函数
 *
 * 每周期调用一次，负责：
 * 1. 从底层读取可用的 LIN 报文（如果不是正在等待发送完成）。
 * 2. 根据当前状态查找并执行对应的状态处理函数。
 * 3. 处理意外 PDU 时的状态回退与重入。
 * 4. 处理后事后清除临时消息并检查发送完成回调。
 */
void LINTP_MainFun(void)
{
    //1. 局部变量初始化
    uint8_t index = 0u;                                                 ///< 状态表遍历索引
    const uint8_t findCnt = sizeof(gs_astLINTpFunInfo) / sizeof(gs_astLINTpFunInfo[0u]); ///< 状态表条目数
    tLINTpMsg stRxLINTpMsg = {                                         ///< 本次从底层读取的临时消息
        .isFree = true,                                                 ///< 默认无消息
        .xMsgId = 0,
        .msgLen = 0,
        .aMsgBuf = {0u}
    };
    tN_Result result = N_OK;                                           ///< 状态处理返回值

    //2. 只有在非等待发送完成状态时才尝试接收新报文
    //   原因：WAITTING_TX 状态期间读取 FIFO 可能导致报文丢失，因为底层
    //         发送完成回调可能尚未触发，此时 FIFO 中的数据尚未确认传输完成。
    if(LINTP_WAITTING_TX != GetCurLINTpStatus())
    {
        //2.1 从 LIN 驱动接收 FIFO 中读取一帧报文
        //     pfNetRx 内部会完成 FIFO 读取、ID 过滤等操作。
        if(TRUE == g_stUdsLINNetLayerCfgInfo.pfNetRx(&stRxLINTpMsg.xMsgId, 
                                                     &stRxLINTpMsg.msgLen, 
                                                     stRxLINTpMsg.aMsgBuf))
        {
            //2.1.1 检查接收到的报文 ID 是否与配置的诊断 ID 匹配
            if(TRUE == LINTP_IsReceivedMsgIDValid(stRxLINTpMsg.xMsgId))
            {
                // 有效报文：标记消息为“已占用”，后续状态函数会处理它
                stRxLINTpMsg.isFree = FALSE;
            }
            else
            {
                // 无效报文：丢弃并打印调试信息
                TP_DebugPrintf("收到无效报文 ID\n");
            }
        }
    }

    //3. 状态机调度循环
    //   遍历状态表 gs_astLINTpFunInfo，查找与当前全局状态匹配的处理函数并调用。
    //   特殊处理：若处理函数返回 N_UNEXP_PDU（意外报文），则状态已被切换到 IDLE，
    //   此时重置索引从表头开始，让同一条报文被重新处理，确保不会丢失。
    while(index < findCnt)
    {
        //3.1 查找当前状态对应的表项
        if(GetCurLINTpStatus() == gs_astLINTpFunInfo[index].eLINTpStaus)
        {
            //3.1.1 执行状态处理函数
            if(NULL_PTR != gs_astLINTpFunInfo[index].pfLINTpFun)
            {
                // 将临时消息和当前状态指针传入，函数可能修改全局状态及消息内容
                result = gs_astLINTpFunInfo[index].pfLINTpFun(&stRxLINTpMsg, GetCurLINTpStatusPtr());
            }
        }

        //3.2 根据处理结果决定后续行为
        if(N_UNEXP_PDU == result)
        {
            //3.2.1 收到意外 PDU（例如在 RX_CF 中收到新的 SF/FF）
            //       处理函数已将全局状态设置为 LINTP_IDLE，
            //       重置索引为 0，立即用当前报文重新开始状态处理
            index = 0u;
        }
        else
        {
            //3.2.2 正常处理或一般错误
            if(N_OK != result)
            {
                // 任何非 N_OK 的错误（如超时、SN 错误等）均表示当前传输无法继续，
                // 强制回到 IDLE 状态，等待下一次触发
                SetCurLINTpSatus(LINTP_IDLE);
            }
            // 继续检查下一个表项（最终在遍历完整个表后退出循环）
            index++;
        }
    }

    //4. 清除本次临时报文，避免残留影响后续周期
    ClearLINTpRxMsgBuf(&stRxLINTpMsg);

    //5. 检查并执行发送完成回调
    //   若底层已完成一次发送，且上层注册了回调，则在此处调用
    LINTP_DoRegisterTxMsgCallBack();
}

/**
 * @brief 处理空闲状态 (LINTP_IDLE)
 *
 * 当 TP 层处于空闲状态时，检查是否有到达的报文或待发送的任务，并决定下一步状态：
 * - 若有接收报文，且为单帧(SF)或首帧(FF)，则转入相应的接收状态。
 * - 若无接收报文且 TX FIFO 中有发送任务，则根据数据长度转入单帧发送或首帧发送。
 *
 * @param m_stMsgInfo     本次周期读取到的报文信息
 * @param m_peNextStatus  输出下一状态
 * @return N_OK
 */
static tN_Result LINTP_DoLINTPIdle(tLINTpMsg * m_stMsgInfo, tLINTpWorkStatus *m_peNextStatus)
{
    uint8_t TxDataLen = (uint8_t)gs_stLINTPTxDataInfo.stLINTpDataInfo.xFFDataLen;
    
    ASSERT(NULL_PTR == m_peNextStatus);

    //1. 清除 TP 层接收/发送上下文，初始化全局定时器，清空遗留的回调
    fsl_memset((void *)&gs_stLINTPRxDataInfo, 0u, sizeof(tLINTpInfo));
    fsl_memset((void *)&gs_stLINTPTxDataInfo, 0u, sizeof(tLINTpInfo));
    gs_LINTPTxMsgMaxWaitTime = 0u;
    TP_RegisterTransmittedAFrmaeMsgCallBack(NULL_PTR);
    
    //2. 如果本次周期有收到报文，判断帧类型
    if(FALSE == m_stMsgInfo->isFree)
    {
        //2.1 单帧 → 启动接收单帧流程
        if(TRUE == IsSF(m_stMsgInfo->aMsgBuf[0u]))
        {
            *m_peNextStatus = LINTP_RX_SF;
        }

        //2.2 首帧 → 启动分段接收流程
        if(TRUE == IsFF(m_stMsgInfo->aMsgBuf[0u]))
        {
            *m_peNextStatus = LINTP_RX_FF;
        }
    }
    else
    {
        //3. 没有接收到报文，检查 TX FIFO 是否有待发送的数据
        if(TRUE == LINTP_CopyAFrameFromFifoToBuf(&gs_stLINTPTxDataInfo.stLINTpDataInfo.xLINTpId, 
                                                 &TxDataLen, 
                                                 gs_stLINTPTxDataInfo.stLINTpDataInfo.aDataBuf))
        {
            gs_stLINTPTxDataInfo.stLINTpDataInfo.xFFDataLen = TxDataLen;
            
            //3.1 数据长度超过单帧上限 → 进入首帧发送
            if(TRUE == IsTxDataLenOverflowSF())
            {
                *m_peNextStatus = LINTP_TX_FF;
            }
            //3.2 否则进入单帧发送
            else
            {
                *m_peNextStatus = LINTP_TX_SF;
            }
        }
    }

    return N_OK;
}

/**
 * @brief 处理单帧接收 (LINTP_RX_SF)
 *
 * 校验接收到的单帧报文的完整性，提取有效数据并写入 RX FIFO，随后返回 IDLE。
 *
 * @param m_stMsgInfo     本次接收到的报文
 * @param m_peNextStatus  输出下一状态（正常情况下为 LINTP_IDLE）
 * @return N_OK 成功，N_ERROR 失败（帧非法或写入 FIFO 错误）
 */
static tN_Result LINTP_DoReceiveSF(tLINTpMsg * m_stMsgInfo, tLINTpWorkStatus *m_peNextStatus)
{
    uint8_t SFLen = 0u;
    
    ASSERT(NULL_PTR == m_peNextStatus);

    if((0u == m_stMsgInfo->msgLen) || (TRUE == m_stMsgInfo->isFree))
    {
        return N_ERROR;
    }

    if(TRUE != IsSF(m_stMsgInfo->aMsgBuf[0u]))
    {
        return N_ERROR;
    }

    //1. 获取 SF 中声明的数据长度并校验
    GetFrameLen(m_stMsgInfo->aMsgBuf, &SFLen);
    if(SFLen > SF_DATA_MAX_LEN)
    {
        return N_ERROR;
    }

    //2. 将有效数据（跳过 PCI 字节）写入上层诊断 FIFO
    if(FALSE == LINTP_CopyAFrameDataInRxFifo(m_stMsgInfo->xMsgId, 
                                             SFLen, 
                                             &m_stMsgInfo->aMsgBuf[1u]))
    {
        TP_DebugPrintf("复制数据出错！\n");
        *m_peNextStatus = LINTP_IDLE;
        return N_ERROR;
    }

    *m_peNextStatus = LINTP_IDLE;
    return N_OK;
}

/**
 * @brief 处理首帧接收 (LINTP_RX_FF)
 *
 * 从首帧中提取消息总长度、保存初始数据段，并启动等待连续帧的定时器，
 * 随后转入 RX_CF 状态等待剩余的连续帧。
 *
 * @param m_stMsgInfo     本次接收到的首帧报文
 * @param m_peNextStatus  输出下一状态（正常情况下为 LINTP_RX_CF）
 * @return N_OK 成功，N_ERROR 失败（长度非法或帧类型错误）
 */
static tN_Result LINTP_DoReceiveFF(tLINTpMsg * m_stMsgInfo, tLINTpWorkStatus *m_peNextStatus)
{
    uint16_t FFDataLen = 0u;

    ASSERT(NULL_PTR == m_peNextStatus);

    if((0u == m_stMsgInfo->msgLen) || (TRUE == m_stMsgInfo->isFree))
    {
        return N_ERROR;
    }

    if(TRUE != IsFF(m_stMsgInfo->aMsgBuf[0u]))
    {
        TP_DebugPrintf("收到非首帧\n");
        return N_ERROR;
    }

    //1. 获取首帧数据总长度，必须大于等于 FF_DATA_MIN_LEN
    GetFrameLen(m_stMsgInfo->aMsgBuf, &FFDataLen);
    if(FFDataLen < FF_DATA_MIN_LEN)
    {
        TP_DebugPrintf("收到首帧数据长度小于最小值。\n");
#ifdef EN_TP_DEBUG
        TP_DebugPrintf("收到首帧数据长度 = %d\n", FFDataLen);
#endif
        return N_ERROR;
    }

    //2. 保存本次分段传输的 ID 及总长度
    SaveRxMsgId(m_stMsgInfo->xMsgId);
    SaveFFDataLen(FFDataLen);

    //3. 启动连续帧接收超时定时器 N_Cr
    RXFrame_SetRxMsgWaitTime(g_stUdsLINNetLayerCfgInfo.xNCr);

    //4. 将首帧中携带的第一段数据复制到全局接收缓冲区
    fsl_memcpy(gs_stLINTPRxDataInfo.stLINTpDataInfo.aDataBuf, (const void *)&m_stMsgInfo->aMsgBuf[2u], m_stMsgInfo->msgLen - 2u);
    AddRevDataLen(m_stMsgInfo->msgLen - 2u);

    //5. 更新序列号，准备接收下一个连续帧
    AddWaitSN();
    *m_peNextStatus = LINTP_RX_CF;

    ClearLINTpRxMsgBuf(m_stMsgInfo);
    return N_OK;
}

/**
 * @brief 处理连续帧接收 (LINTP_RX_CF)
 *
 * 在等待连续帧状态下，周期性检查超时、校验到来的连续帧的 ID 和 SN，
 * 将数据拼接到全局缓冲区，收齐所有数据后一次性写入 RX FIFO。
 * 若收到新的 SF/FF 则返回 N_UNEXP_PDU，由主状态机重入处理。
 *
 * @param m_stMsgInfo     本次接收到的报文
 * @param m_peNextStatus  输出下一状态
 * @return N_OK 正常（可能仍在等待或已完成），N_TIMEOUT_Cr 超时，
 *         N_WRONG_SN 序列号错误，N_UNEXP_PDU 意外报文
 */
static tN_Result LINTP_DoReceiveCF(tLINTpMsg * m_stMsgInfo, tLINTpWorkStatus *m_peNextStatus)
{
    ASSERT(NULL_PTR == m_peNextStatus);

    //1. 检查连续帧接收超时（N_Cr）
    if(TRUE == IsWaitCFTimeout())
    {
        TP_DebugPrintf("等待连续帧超时！\n");
        *m_peNextStatus = LINTP_IDLE;
        return N_TIMEOUT_Cr;
    }

    // 无线索则返回，等待下一周期
    if(0u == m_stMsgInfo->msgLen || TRUE == m_stMsgInfo->isFree)
    {
        return N_OK;
    }

    //2. 若在等待 CF 期间收到新的 SF 或 FF，则触发意外 PDU 处理
    if((TRUE == IsSF(m_stMsgInfo->aMsgBuf[0u])) || (TRUE == IsFF(m_stMsgInfo->aMsgBuf[0u])))
    {
        *m_peNextStatus = LINTP_IDLE;
        return N_UNEXP_PDU;
    }

    if(gs_stLINTPRxDataInfo.stLINTpDataInfo.xLINTpId != m_stMsgInfo->xMsgId)
    {
#ifdef EN_TP_DEBUG
        TP_DebugPrintf("连续帧中消息 ID 无效！期望 RX ID = %X，实际 RX ID = %X\n", 
        gs_stLINTPRxDataInfo.stLINTpDataInfo.xLINTpId, m_stMsgInfo->xMsgId);
#endif
        return N_ERROR;
    }

    if(TRUE != IsCF(m_stMsgInfo->aMsgBuf[0u]))
    {
#ifdef EN_TP_DEBUG
        TP_DebugPrintf("连续帧中帧类型无效 %X！\n", m_stMsgInfo->aMsgBuf[0u]);
#endif
        return N_ERROR;
    }

    //3. 校验序列号 SN 是否与期望一致
    if(TRUE != IsRevSNValid(m_stMsgInfo->aMsgBuf[0u]))
    {
        TP_DebugPrintf("连续帧中序列号无效！\n");
        return N_WRONG_SN;
    }

    //4. 判断是否已是最后一帧
    if(TRUE == IsReciveCFAll(m_stMsgInfo->msgLen - 1u))
    {
        //4.1 复制剩余数据，并将完整消息写入 RX FIFO
        fsl_memcpy(&gs_stLINTPRxDataInfo.stLINTpDataInfo.aDataBuf[gs_stLINTPRxDataInfo.stLINTpDataInfo.xPduDataLen],
                   &m_stMsgInfo->aMsgBuf[1u],
                   gs_stLINTPRxDataInfo.stLINTpDataInfo.xFFDataLen - gs_stLINTPRxDataInfo.stLINTpDataInfo.xPduDataLen);

        (void)LINTP_CopyAFrameDataInRxFifo(gs_stLINTPRxDataInfo.stLINTpDataInfo.xLINTpId,
                                           gs_stLINTPRxDataInfo.stLINTpDataInfo.xFFDataLen, 
                                           gs_stLINTPRxDataInfo.stLINTpDataInfo.aDataBuf);
        
        *m_peNextStatus = LINTP_IDLE;
    }
    else
    {
        //5. 未收完：递增 SN，重启接收超时，拼接本次数据
        AddWaitSN();
        RXFrame_SetRxMsgWaitTime(g_stUdsLINNetLayerCfgInfo.xNCr);
    
        fsl_memcpy(&gs_stLINTPRxDataInfo.stLINTpDataInfo.aDataBuf[gs_stLINTPRxDataInfo.stLINTpDataInfo.xPduDataLen],
                   &m_stMsgInfo->aMsgBuf[1u],
                   m_stMsgInfo->msgLen - 1u);

        AddRevDataLen(m_stMsgInfo->msgLen - 1u);
    }

    return N_OK;
}

/**
 * @brief 发送单帧 (LINTP_TX_SF)
 *
 * 组装一个 LIN 单帧（PCI + 数据），通过底层驱动发出，
 * 并注册回调以在发送完成后通知上层。
 *
 * @param m_stMsgInfo     未使用（发送不依赖接收报文）
 * @param m_peNextStatus  输出下一状态（通常为 LINTP_WAITTING_TX）
 * @return N_OK 发送请求成功，N_ERROR 数据长度异常或底层发送失败
 */
static tN_Result LINTP_DoTransmitSF(tLINTpMsg * m_stMsgInfo, tLINTpWorkStatus *m_peNextStatus)
{
    uint8_t aDataBuf[DATA_LEN] = {0u};
    uint8_t TxLen = 0u;

    ASSERT(NULL_PTR == m_peNextStatus);

    //1. 验证数据长度：超过 SF 上限则不应走此分支，长度为 0 则直接退出
    if(TRUE == IsTxDataLenOverflowSF())
    {
        *m_peNextStatus = LINTP_TX_FF;
        return N_ERROR;
    }

    if(TRUE == IsTxDataLenLessSF())
    {
        *m_peNextStatus = LINTP_IDLE;
        return N_ERROR;
    }
    
    //2. 构建单帧报文：PCI 字节（帧类型 + 长度） + 数据
    (void)LINTP_SetFrameType(SF, &aDataBuf[0u]);
    SetTxSFDataLen(&aDataBuf[0u], gs_stLINTPTxDataInfo.stLINTpDataInfo.xFFDataLen);
    TxLen = aDataBuf[0u] + 1u;   // PCI + 数据
    fsl_memcpy(&aDataBuf[1u],
               gs_stLINTPTxDataInfo.stLINTpDataInfo.aDataBuf,
               gs_stLINTPTxDataInfo.stLINTpDataInfo.xFFDataLen);

    //3. 设置 TX 状态为等待，并注册发送完成回调
    LINTP_SetTxMsgStatus(LINTP_TX_MSG_WAITTING);
    LINTP_RegisterTxMsgCallBack(LINTP_DoTransmitSFCallBack);

    //4. 调用底层发送函数
    if(TRUE != g_stUdsLINNetLayerCfgInfo.pfNetTxMsg(gs_stLINTPTxDataInfo.stLINTpDataInfo.xLINTpId, 
                                                    TxLen, 
                                                    aDataBuf,
                                                    LINTP_TxMsgSuccessfulCallBack,
                                                    g_stUdsLINNetLayerCfgInfo.txBlockingMaxTimeMs))
    {
        LINTP_SetTxMsgStatus(LINTP_TX_MSG_FAIL);
        LINTP_RegisterTxMsgCallBack(NULL_PTR);
        *m_peNextStatus = LINTP_IDLE;
        return N_ERROR;
    }

    //5. 开启发送等待超时定时器 N_As，跳转到等待状态
    TXFrame_SetTxMsgWaitTime(g_stUdsLINNetLayerCfgInfo.xNAs);
    *m_peNextStatus = LINTP_WAITTING_TX;

    return N_OK;
}

/**
 * @brief 发送首帧 (LINTP_TX_FF)
 *
 * 组装一个 LIN 首帧（PCI + 总长度 + 第一段数据），启动发送并注册回调。
 * 发送完成后会转入 TX_CF 状态继续发送连续帧。
 *
 * @param m_stMsgInfo     未使用
 * @param m_peNextStatus  输出下一状态（LINTP_WAITTING_TX）
 * @return N_OK 成功，N_BUFFER_OVFLW 数据长度不符合 FF 要求，N_ERROR 底层发送失败
 */
static tN_Result LINTP_DoTransmitFF(tLINTpMsg * m_stMsgInfo, tLINTpWorkStatus *m_peNextStatus)
{
    uint8_t aDataBuf[DATA_LEN] = {0u};
    
    ASSERT(NULL_PTR == m_peNextStatus);

    //1. 验证数据长度必须大于单帧上限，否则应回退到 SF 发送
    if(TRUE != IsTxDataLenOverflowSF())
    {
        *m_peNextStatus = LINTP_TX_SF;
        return N_BUFFER_OVFLW;
    }

    //2. 构建首帧：PCI + 12位长度 + 前 FF_DATA_MIN_LEN-2 字节数据
    (void)LINTP_SetFrameType(FF, &aDataBuf[0u]);
    SetTxFFDataLen(aDataBuf, gs_stLINTPTxDataInfo.stLINTpDataInfo.xFFDataLen);
    fsl_memcpy(&aDataBuf[2u], gs_stLINTPTxDataInfo.stLINTpDataInfo.aDataBuf, FF_DATA_MIN_LEN - 2);

    //3. 设置为等待发送状态，注册 FF 发送完成回调
    LINTP_SetTxMsgStatus(LINTP_TX_MSG_WAITTING);
    LINTP_RegisterTxMsgCallBack(LINTP_DoTransmitFFCallBack);

    //4. 调用底层发送
    if(TRUE != g_stUdsLINNetLayerCfgInfo.pfNetTxMsg(gs_stLINTPTxDataInfo.stLINTpDataInfo.xLINTpId, 
                                                    sizeof(aDataBuf), 
                                                    aDataBuf, 
                                                    LINTP_TxMsgSuccessfulCallBack,
                                                    g_stUdsLINNetLayerCfgInfo.txBlockingMaxTimeMs))
    {
        LINTP_SetTxMsgStatus(LINTP_TX_MSG_FAIL);
        LINTP_RegisterTxMsgCallBack(NULL_PTR);
        *m_peNextStatus = LINTP_IDLE;
        return N_ERROR;
    }

    //5. 启动 N_As 等待定时器，进入 WAITTING_TX
    TXFrame_SetTxMsgWaitTime(g_stUdsLINNetLayerCfgInfo.xNAs);
    *m_peNextStatus = LINTP_WAITTING_TX;
    
    return N_OK;
}

/**
 * @brief 发送连续帧 (LINTP_TX_CF)
 *
 * 在流控允许或 STmin 定时器到期后，组装下一个连续帧并通过底层发出。
 * 负责处理剩余数据的截取和发送，并在发送完成后注册回调。
 *
 * @param m_stMsgInfo     未使用
 * @param m_peNextStatus  输出下一状态
 * @return N_OK 发送请求已发出/等待 STmin，N_TIMEOUT_Bs 等待流控超时，
 *         N_ERROR 底层发送失败
 */
static tN_Result LINTP_DoTransmitCF(tLINTpMsg * m_stMsgInfo, tLINTpWorkStatus *m_peNextStatus)
{
    uint8_t aTxDataBuf[DATA_LEN] = {0u};
    uint8_t TxLen = 0u;
    uint8_t aTxAllLen = 0u;

    ASSERT(NULL_PTR == m_peNextStatus);

    //1. 等待 STmin 最小间隔到期，否则返回 N_OK 下周期再试
    if(FALSE == IsTxSTminTimeout())
    {
        return N_OK;
    }

    //2. 检查连续帧发送超时（N_Cs）
    if(TRUE == IsTxWaitFrameTimeout())
    {
        *m_peNextStatus = LINTP_IDLE;
        return N_TIMEOUT_Bs;
    }

    //3. 构建连续帧报文头（PCI + SN）
    (void)LINTP_SetFrameType(CF, &aTxDataBuf[0u]);
    SetTxSN(&aTxDataBuf[0u]);

    TxLen = gs_stLINTPTxDataInfo.stLINTpDataInfo.xFFDataLen - gs_stLINTPTxDataInfo.stLINTpDataInfo.xPduDataLen;

    LINTP_SetTxMsgStatus(LINTP_TX_MSG_WAITTING);
    LINTP_RegisterTxMsgCallBack(LINTP_DoTransmitCFCallBack);

    // 设置等待底层发送完成的超时 N_As
    TXFrame_SetTxMsgWaitTime(g_stUdsLINNetLayerCfgInfo.xNAs);

    //4. 根据剩余数据长度决定发送完整 CF 帧还是最后一截短帧
    if(TxLen >= (CF_DATA_MAX_LEN))
    {
        //4.1 发送完整的连续帧（6字节数据）
        fsl_memcpy(&aTxDataBuf[1u],
                   &gs_stLINTPTxDataInfo.stLINTpDataInfo.aDataBuf[gs_stLINTPTxDataInfo.stLINTpDataInfo.xPduDataLen],
                   (CF_DATA_MAX_LEN));
    
        if(TRUE != g_stUdsLINNetLayerCfgInfo.pfNetTxMsg(gs_stLINTPTxDataInfo.stLINTpDataInfo.xLINTpId, 
                                                        sizeof(aTxDataBuf), 
                                                        aTxDataBuf,
                                                        LINTP_TxMsgSuccessfulCallBack,
                                                        g_stUdsLINNetLayerCfgInfo.txBlockingMaxTimeMs))
        {
            LINTP_SetTxMsgStatus(LINTP_TX_MSG_FAIL);
            LINTP_RegisterTxMsgCallBack(NULL_PTR);
            *m_peNextStatus = LINTP_IDLE;
            return N_ERROR;
        }

        AddTxDataLen((CF_DATA_MAX_LEN));
    }
    else
    {
        //4.2 最后一帧：发送剩余数据（长度小于 CF_DATA_MAX_LEN）
        fsl_memcpy(&aTxDataBuf[1u],
                   &gs_stLINTPTxDataInfo.stLINTpDataInfo.aDataBuf[gs_stLINTPTxDataInfo.stLINTpDataInfo.xPduDataLen],
                   TxLen);
        
        aTxAllLen = TxLen + 1u; 
        
        if(TRUE != g_stUdsLINNetLayerCfgInfo.pfNetTxMsg(gs_stLINTPTxDataInfo.stLINTpDataInfo.xLINTpId, 
                                                        aTxAllLen, 
                                                        aTxDataBuf,
                                                        LINTP_TxMsgSuccessfulCallBack,
                                                        g_stUdsLINNetLayerCfgInfo.txBlockingMaxTimeMs))
        {
            LINTP_SetTxMsgStatus(LINTP_TX_MSG_FAIL);
            LINTP_RegisterTxMsgCallBack(NULL_PTR);
            *m_peNextStatus = LINTP_IDLE;
            return N_ERROR;
        }

        AddTxDataLen(TxLen);
    }
    
    *m_peNextStatus = LINTP_WAITTING_TX;
    return N_OK;
}

/**
 * @brief 等待发送消息完成 (LINTP_WAITTING_TX)
 *
 * 在发送任何帧后，状态机会进入此状态等待底层硬件发送完成。
 * 若等待超时，则中止当前发送并通知上层超时错误。
 *
 * @param m_stMsgInfo     未使用
 * @param m_peNextStatus  输出下一状态
 * @return N_OK
 */
static tN_Result LINTP_DoWaittingTxMsg(tLINTpMsg * m_stMsgInfo, tLINTpWorkStatus *m_peNextStatus)
{
    //1. 检查等待超时（由各发送函数设置的全局等待定时器）
    if(TRUE == IsTxMsgWaittingFrameTimeout())
    {
        //1.1 调用底层中止发送接口
        if(NULL_PTR != g_stUdsLINNetLayerCfgInfo.pfAbortTXMsg)
        {
            (g_stUdsLINNetLayerCfgInfo.pfAbortTXMsg)();
        }

        //1.2 通知上层：消息发送超时
        TP_DoTransmittedAFrameMsgCallBack(TX_MSG_TIMEOUT);

        LINTP_SetTxMsgStatus(LINTP_TX_MSG_FAIL);
        LINTP_RegisterTxMsgCallBack(NULL_PTR);

        *m_peNextStatus = LINTP_IDLE;
    }

    return N_OK;
}

/**
 * @brief 设置消息缓冲区中的帧类型字段 (PCI 高 4 位)
 *
 * 将指定帧类型写入 PCI 字节的高 4 位，低 4 位保持不变。
 *
 * @param i_eFrameType  帧类型枚举（SF/FF/CF）
 * @param o_pucFrameType 指向 PCI 字节的指针
 * @return TRUE 设置成功，FALSE 帧类型非法
 */
static uint8_t LINTP_SetFrameType(const tNetWorkFrameType i_eFrameType, 
                                uint8_t *o_pucFrameType)
{
    ASSERT(NULL_PTR == o_pucFrameType);

    //1. 仅处理合法的三种帧类型
    if(SF == i_eFrameType ||
       FF == i_eFrameType ||
       CF == i_eFrameType)
    {
        //1.1 清空高 4 位，写入新的帧类型
        *o_pucFrameType &= 0x0Fu;
        *o_pucFrameType |= ((uint8_t)i_eFrameType << 4u);
        return TRUE;
    }

    return FALSE;
}


/**
 * @brief 将接收到的一帧数据复制到接收 FIFO 中
 *
 * 完成一次从底层收到的单帧或分段帧数据，封装为 tUDSAndTPExchangeMsgInfo 并写入
 * RX_TP_QUEUE_ID 对应的 FIFO，供上层诊断服务读取。
 *
 * @param i_xRxCanID  接收报文 ID（LIN 帧中的标识符）
 * @param i_xRxDataLen 接收到的有效数据长度
 * @param i_pucDataBuf 指向接收数据缓冲区的指针
 * @return TRUE 写入成功，FALSE 写入失败（FIFO 空间不足或操作出错）
 */
static uint8_t LINTP_CopyAFrameDataInRxFifo(const tUdsId i_xRxCanID, 
                                          const tLen i_xRxDataLen,
                                          const uint8_t *i_pucDataBuf)
{
    tErrorCode eStatus;
    tLen xCanWriteLen = 0u;
    tUDSAndTPExchangeMsgInfo exchangeMsgInfo;

    ASSERT(NULL_PTR == i_pucDataBuf);

    if(0u == i_xRxDataLen)
    {
        return FALSE;
    }

    //1. 检查 FIFO 中可用的写入长度（需容纳消息头 + 数据）
    GetCanWriteLen(RX_TP_QUEUE_ID, &xCanWriteLen, &eStatus);
    if((ERRO_NONE != eStatus) || (xCanWriteLen < (i_xRxDataLen + sizeof(tUDSAndTPExchangeMsgInfo))))
    {
        return FALSE;
    }

    exchangeMsgInfo.msgID = i_xRxCanID;
    exchangeMsgInfo.dataLen = i_xRxDataLen;
    exchangeMsgInfo.pfCallBack = NULL_PTR;

    //2. 写入消息头（ID + 长度 + 回调指针）
    WriteDataInFifo(RX_TP_QUEUE_ID, (uint8_t *)&exchangeMsgInfo, sizeof(tUDSAndTPExchangeMsgInfo), &eStatus);
    if(ERRO_NONE != eStatus)
    {
        return FALSE;
    }

    //3. 写入消息数据
    WriteDataInFifo(RX_TP_QUEUE_ID, (uint8_t *)i_pucDataBuf, i_xRxDataLen, &eStatus);
    if(ERRO_NONE != eStatus)
    {
        return FALSE;
    }

    return TRUE;
}

/**
 * @brief 从发送 FIFO 复制一帧待发送数据到本地缓冲区
 *
 * 从 TX_TP_QUEUE_ID FIFO 中读取一条完整的诊断消息（由上层写入），并解析出
 * CAN/LIN ID、数据长度、实际数据和发送完成回调，供 TP 状态机分段发送使用。
 *
 * @param o_pxTxCanID  输出参数，发送报文 ID
 * @param o_pucTxDataLen 输出参数，待发送的应用数据长度
 * @param o_pucDataBuf 输出参数，应用数据缓冲区（调用者保证至少有 MAX_CF_DATA_LEN 空间）
 * @return TRUE 读取成功，FALSE 读取失败（FIFO 空或操作出错）
 */
static uint8_t LINTP_CopyAFrameFromFifoToBuf(tUdsId *o_pxTxCanID, 
                                             uint8_t *o_pucTxDataLen,
                                             uint8_t *o_pucDataBuf)
{
    tErrorCode eStatus;
    tLen xRealReadLen = 0u;
    tUDSAndTPExchangeMsgInfo exchangeMsgInfo;

    ASSERT(NULL_PTR == o_pxTxCanID);
    ASSERT(NULL_PTR == o_pucTxDataLen);
    ASSERT(NULL_PTR == o_pucDataBuf);

    //1. 检查可读取的数据长度（至少需要读取一个消息头）
    GetCanReadLen(TX_TP_QUEUE_ID, &xRealReadLen, &eStatus);
    if((ERRO_NONE != eStatus) || (0u == xRealReadLen) || (xRealReadLen < sizeof(tUDSAndTPExchangeMsgInfo)))
    {
        return FALSE;
    }

    //2. 读取消息头
    ReadDataFromFifo(TX_TP_QUEUE_ID, 
                     sizeof(tUDSAndTPExchangeMsgInfo), 
                     (uint8_t *)&exchangeMsgInfo, 
                     &xRealReadLen, 
                     &eStatus);
    if(ERRO_NONE != eStatus || sizeof(tUDSAndTPExchangeMsgInfo) != xRealReadLen)
    {
        return FALSE;
    }

    //3. 读取实际数据
    ReadDataFromFifo(TX_TP_QUEUE_ID, 
                     exchangeMsgInfo.dataLen, 
                     o_pucDataBuf, 
                     &xRealReadLen, 
                     &eStatus);
    if(ERRO_NONE != eStatus || exchangeMsgInfo.dataLen != xRealReadLen)
    {
        return FALSE;
    }

    *o_pxTxCanID = exchangeMsgInfo.msgID;
    *o_pucTxDataLen = exchangeMsgInfo.dataLen;

    //4. 注册应用层回调（当帧传输完成后会被调用）
    TP_RegisterTransmittedAFrmaeMsgCallBack(exchangeMsgInfo.pfCallBack);

    return TRUE;
}

/**
 * @brief 设置发送消息状态
 *
 * @param i_eTxMsgStatus 新的发送状态
 */
static void LINTP_SetTxMsgStatus(const tLINTPTxMsgStatus i_eTxMsgStatus)
{
    gs_eLINTPTxMsStatus = i_eTxMsgStatus;
}

/**
 * @brief 底层发送完成的中断回调
 *
 * 由底层 LIN 驱动在发送完成后调用，设置发送成功标志。
 */
static void LINTP_TxMsgSuccessfulCallBack(void)
{
    gs_eLINTPTxMsStatus = LINTP_TX_MSG_SUCC;
}

/**
 * @brief 单帧发送成功后的回调
 *
 * 通知上层消息发送成功，并回到 IDLE 状态。
 */
static void LINTP_DoTransmitSFCallBack(void)
{
    TP_DoTransmittedAFrameMsgCallBack(TX_MSG_SUCCESSFUL);
    SetCurLINTpSatus(LINTP_IDLE);
}

/**
 * @brief 首帧发送成功后的回调
 *
 * 更新已发送数据长度，启动流控等待定时器 N_Cs，递增 SN，进入 CF 发送状态。
 */
static void LINTP_DoTransmitFFCallBack(void)
{
    AddTxDataLen(FF_DATA_MIN_LEN - 2);
    TXFrame_SetTxMsgWaitTime(g_stUdsLINNetLayerCfgInfo.xNCs);
    AddTxSN();
    SetCurLINTpSatus(LINTP_TX_CF);
}

/**
 * @brief 连续帧发送成功后的回调
 *
 * 根据发送进度决定下一步：
 * - 若全部发送完毕，则通知上层并回到 IDLE。
 * - 否则启动 STmin 间隔定时器、流控超时 N_Cs 并递增 SN，继续发送下一帧。
 */
static void LINTP_DoTransmitCFCallBack(void)
{
    //1. 检查是否所有数据已发送完成
    if(TRUE == IsTxAll())
    {
        TP_DoTransmittedAFrameMsgCallBack(TX_MSG_SUCCESSFUL);
        SetCurLINTpSatus(LINTP_IDLE);
        return;
    }

    //2. 未完成：设置帧最小间隔 STmin，重启等待超时，递增序列号
    SetTxSTmin();
    TXFrame_SetTxMsgWaitTime(g_stUdsLINNetLayerCfgInfo.xNCs);
    AddTxSN();
    SetCurLINTpSatus(LINTP_TX_CF);
}

/**
 * @brief 注册发送完成后的回调函数
 *
 * @param i_pfNetTxCallBack 回调函数指针
 */
static void LINTP_RegisterTxMsgCallBack(const tpfNetTxCallBack i_pfNetTxCallBack)
{
    gs_pfLINTPTxMsgCallBack = i_pfNetTxCallBack;
}

/**
 * @brief 在主线中检查并执行已注册的发送完成回调
 *
 * 采用关中断方式原子地读取发送状态，根据状态执行相应的回调并清理。
 */
static void LINTP_DoRegisterTxMsgCallBack(void)
{
    tLINTPTxMsgStatus LINTPTxMsgStatus = LINTP_TX_MSG_IDLE;

    //1. 关中断保护，原子读取发送状态和回调指针
    DisableAllInterrupts();
    LINTPTxMsgStatus = gs_eLINTPTxMsStatus;
    EnableAllInterrupts();

    if(LINTP_TX_MSG_SUCC == LINTPTxMsgStatus)
    {
        //1.1 发送成功，执行回调（如果已注册）
        if(NULL_PTR != gs_pfLINTPTxMsgCallBack)
        {
            (gs_pfLINTPTxMsgCallBack)();
            gs_pfLINTPTxMsgCallBack = NULL_PTR;
        }
    }
    else if(LINTP_TX_MSG_FAIL == LINTPTxMsgStatus)
    {
        //1.2 发送失败，打印调试信息并清除状态
        TP_DebugPrintf("\n 发送消息失败 callback=%X, status=%d\n", gs_pfLINTPTxMsgCallBack, gs_eLINTPTxMsStatus);
        gs_eLINTPTxMsStatus = LINTP_TX_MSG_IDLE;
        gs_pfLINTPTxMsgCallBack = NULL_PTR;
    }
    else
    {
        // 不做任何处理（IDLE 或 WAITTING）
    }
}

#endif