/*
 * LIN_tp_cfg.c
 *
 *  Created on: 2026年4月30日
 *      Author: redmiX
 */

//******************************** Includes *********************************//
#include "includes.h"
#ifdef EN_LIN_TP
#include "LIN_tp_cfg.h"
#include "multi_cyc_fifo.h"
//******************************** Includes *********************************//
//---------------------------------------------------------------------------//
//******************************** Defines **********************************//
//******************************** Defines **********************************//
//---------------------------------------------------------------------------//
//******************************** Macros ***********************************//
//******************************** Macros ***********************************//
//---------------------------------------------------------------------------//
//******************************** 函数声明   *********************************//
static uint8_t LINTP_TxMsg(const tUdsId i_xTxId,
                           const uint16_t i_DataLen, 
                           const uint8_t* i_pDataBuf, 
                           const tpfNetTxCallBack i_pfNetTxCallBack,
                           const uint32_t txBlockingMaxtime);
static uint8_t LINTP_RxMsg(tUdsId * o_pxRxId,
                           uint8_t * o_pRxDataLen,
                           uint8_t *o_pRxBuf);
static bool LINTP_ClearTXBUSFIFO(void);
static void LINTP_AbortTxMsg(void);
//******************************** 函数声明   *********************************//
//---------------------------------------------------------------------------//
//******************************** Variables ********************************//
/**
 * @brief 发送成功回调函数（静态全局）
 */
static tpfNetTxCallBack gs_pfTxMsgSuccessfulCallBack = NULL_PTR;

/**
 * @brief 中止发送消息回调函数（静态全局）
 */
static tpfAbortTxMsg gs_pfLINTPAbortTxMsg = NULL_PTR;

/**
 * @brief LIN TP 网络层配置信息初始化
 */
const tUdsLINNetLayerCfg g_stUdsLINNetLayerCfgInfo = 
{
    .ucCalledPeriod       = 1u,                    ///< LIN TP主函数调用周期(ms)
    .xRxBoardcastId       = RX_BOARD_ID,           ///< 接收广播ID
    .xRxFunId             = RX_FUN_ID,             ///< 接收功能ID
    .xRxPhyId             = RX_PHY_ID,             ///< 接收物理ID
    .xTxId                = TX_ID,                 ///< 发送ID
    .xBlockSize           = 0u,                    ///< 块大小(BS)=0
    .xSTmin               = 0u,                    ///< STmin=0ms
    .xNAs                 = 300u,                  ///< N_As=300ms
    .xNAr                 = 300u,                  ///< N_Ar=300ms
    .xNBs                 = 300u,                  ///< N_Bs=300ms
    .xNBr                 = 0u,                    ///< N_Br=0ms
    .xNCs                 = 300u,                  ///< N_Cs=300ms
    .xNCr                 = 500u,                  ///< N_Cr=500ms
    .txBlockingMaxTimeMs  = 0u,                    ///< 发送阻塞最大时间(0=不等待)
    .pfNetTxMsg           = LINTP_TxMsg,           ///< 发送函数绑定
    .pfNetRx              = LINTP_RxMsg,           ///< 接收函数绑定
    .pfAbortTXMsg         = LINTP_AbortTxMsg       ///< 中止发送函数绑定
};
//******************************** Variables ********************************//
//---------------------------------------------------------------------------//
//******************************** Functions ********************************//

/**
 * @brief 获取LIN TP配置的接收广播消息ID
 * @return 配置的接收广播ID
 */
tUdsId LINTP_GetConfigRxMsgBroadcastID(void)
{
    return g_stUdsLINNetLayerCfgInfo.xRxBoardcastId;
}

/**
 * @brief 获取LIN TP配置的接收功能消息ID
 * @return 配置的接收功能ID
 */
tUdsId LINTP_GetConfigRxMsgFUNID(void)
{
    return g_stUdsLINNetLayerCfgInfo.xRxFunId;
}

/**
 * @brief 获取LIN TP配置的接收物理消息ID
 * @return 配置的接收物理ID
 */
tUdsId LINTP_GetConfigRxMsgPHYID(void)
{
    return g_stUdsLINNetLayerCfgInfo.xRxPhyId;
}

/**
 * @brief 获取LIN TP配置的发送消息ID
 * @return 配置的TX ID
 */
tUdsId LINTP_GetConfigTxMsgID(void)
{
    return g_stUdsLINNetLayerCfgInfo.xTxId;
}

/**
 * @brief 获取LIN TP配置的发送函数句柄
 * @return 发送函数指针
 */
tNetTxMsg LINTP_GetConfigTxHandle(void)
{
    return g_stUdsLINNetLayerCfgInfo.pfNetTxMsg;
}

/**
 * @brief 获取LIN TP配置的接收函数句柄
 * @return 接收函数指针
 */
tNetRx LINTP_GetConfigRxHandle(void)
{
    return g_stUdsLINNetLayerCfgInfo.pfNetRx;
}

/**
 * @brief 检查接收消息ID是否有效
 * @param i_receiveMsgID 待检查的接收ID
 * @return TRUE-有效，FALSE-无效
 */
bool LINTP_IsReceivedMsgIDValid(const uint32_t i_receiveMsgID)
{
    //1. 变量初始化
    bool result = FALSE;
	
    //2. 检查ID匹配性
    if((i_receiveMsgID == LINTP_GetConfigRxMsgFUNID()) || 
       (i_receiveMsgID == LINTP_GetConfigRxMsgPHYID()) || 
       (i_receiveMsgID == LINTP_GetConfigRxMsgBroadcastID()))
    {
        result = TRUE;
    }

    //3. 返回检查结果
    return result;
}

/**
 * @brief 向LIN TP写入数据
 * @param i_RxNAD 接收节点地址
 * @param i_dataLen 写入数据长度
 * @param i_pDataBuf 写入数据缓冲区
 * @return TRUE-成功，FALSE-失败
 */
bool LINTP_DriverWriteDataInLINTP(const uint32_t i_RxNAD, 
                                  const uint32_t i_dataLen, 
                                  const uint8_t *i_pDataBuf)
{
    //1. 变量初始化
    tLen xCanWriteDataLen = 0u;
    tErrorCode eStatus;
    tRxMsgInfo stRxCanMsg;
    const uint32_t headerLen = sizeof(stRxCanMsg.rxDataId) + sizeof(stRxCanMsg.rxDataLen);

    //2. 参数安全检查
    ASSERT(NULL_PTR == i_pDataBuf);
    if(i_dataLen > 7u)
    {
        return FALSE;
    }

    //3. 检查FIFO可写入长度
    GetCanWriteLen(RX_BUS_FIFO, &xCanWriteDataLen, &eStatus);
    if((ERRO_NONE == eStatus) && ((i_dataLen + headerLen) <= xCanWriteDataLen))
    {
        //3.1 填充消息头
        stRxCanMsg.rxDataId = i_RxNAD;
        stRxCanMsg.rxDataLen = i_dataLen;

        //3.2 写入消息头到FIFO
        WriteDataInFifo(RX_BUS_FIFO, (uint8_t *)&stRxCanMsg, headerLen, &eStatus);
        if(ERRO_NONE != eStatus)
        {
            return FALSE;
        }

        //3.3 写入消息数据到FIFO
        WriteDataInFifo(RX_BUS_FIFO, (uint8_t *)i_pDataBuf, stRxCanMsg.rxDataLen, &eStatus);
        if(ERRO_NONE != eStatus)
        {
            return FALSE;
        }		
    }

    //4. 返回写入结果
    return TRUE;	
}

/**
 * @brief 从LIN TP读取数据
 * @param i_readDataLen 期望读取的数据长度
 * @param o_pReadDataBuf 输出数据缓冲区
 * @param o_pstTxMsgHeader 输出消息头信息
 * @return TRUE-成功，FALSE-失败
 */
bool LINTP_DriverReadDataFromLINTP(const uint32_t i_readDataLen, 
                                   uint8_t *o_pReadDataBuf, 
                                   tTPTxMsgHeader *o_pstTxMsgHeader)
{
    //1. 变量初始化
    bool result = FALSE;
    tLen xCanRxDataLen = 0u;
    tErrorCode eStatus;
    tTPTxMsgHeader TxMsgInfo;
    const uint32_t msgInfoLen = sizeof(tTPTxMsgHeader);

    //2. 参数安全检查
    ASSERT(NULL_PTR == o_pReadDataBuf);
    ASSERT(NULL_PTR == o_pstTxMsgHeader);	
    ASSERT(8u != i_readDataLen);
	
    //3. 检查FIFO可读取长度
    GetCanReadLen(TX_BUS_FIFO, &xCanRxDataLen, &eStatus);
    if((ERRO_NONE == eStatus) && (xCanRxDataLen >= (i_readDataLen + msgInfoLen)))
    {
        //3.1 读取消息头
        ReadDataFromFifo(TX_BUS_FIFO, sizeof(tTPTxMsgHeader), 
            (uint8_t *)&TxMsgInfo, &xCanRxDataLen, &eStatus);
        if((ERRO_NONE == eStatus) && (xCanRxDataLen == sizeof(tTPTxMsgHeader)))
        {
            result = TRUE;
        }

        //3.2 读取消息数据
        if(TRUE == result)
        {
            ReadDataFromFifo(TX_BUS_FIFO, i_readDataLen, o_pReadDataBuf,
                &xCanRxDataLen, &eStatus);
            if((ERRO_NONE == eStatus) && (xCanRxDataLen == i_readDataLen))
            {
                result = TRUE;
                *o_pstTxMsgHeader = TxMsgInfo;
                
                //3.2.1 保存发送回调函数
                gs_pfTxMsgSuccessfulCallBack = (tpfNetTxCallBack)TxMsgInfo.TxMsgCallBack;
            }
        }
    }

    //4. 返回读取结果
    return result;
}

/**
 * @brief 注册中止发送消息函数到总线层
 * @param i_pfAbortTxMsg 中止发送回调函数
 */
void LINTP_RegisterAbortTxMsg(const tpfAbortTxMsg i_pfAbortTxMsg)
{	
    gs_pfLINTPAbortTxMsg = (tpfAbortTxMsg)i_pfAbortTxMsg;
}

/**
 * @brief 执行发送消息成功回调
 */
void LINTP_DoTxMsgSuccessfulCallBack(void)
{
    //1. 执行回调函数
    if(NULL_PTR != gs_pfTxMsgSuccessfulCallBack)
    {
        (gs_pfTxMsgSuccessfulCallBack)();

        //1.1 清空回调函数
        gs_pfTxMsgSuccessfulCallBack = NULL_PTR;
    }
}

/**
 * @brief LIN TP 发送消息实现
 * @param i_xTxId 发送ID
 * @param i_DataLen 发送数据长度
 * @param i_pDataBuf 发送数据缓冲区
 * @param i_pfNetTxCallBack 发送完成回调
 * @param txBlockingMaxtime 发送阻塞最大时间
 * @return TRUE-成功，FALSE-失败
 */
static uint8_t LINTP_TxMsg(const tUdsId i_xTxId,
                           const uint16_t i_DataLen, 
                           const uint8_t* i_pDataBuf, 
                           const tpfNetTxCallBack i_pfNetTxCallBack,
                           const uint32_t txBlockingMaxtime)
{
    //1. 变量初始化
    tLen xCanWriteDataLen = 0u;
    tErrorCode eStatus;
    uint8_t aMsgBuf[8] = {0};
    fsl_memset(aMsgBuf, 0xFFu, sizeof(aMsgBuf));  // 全部填 0xFF
    tTPTxMsgHeader TxMsgInfo;
    const uint32_t msgInfoLen = sizeof(tTPTxMsgHeader) + sizeof(aMsgBuf);

    //2. 参数安全检查
    ASSERT(NULL_PTR == i_pDataBuf);
    if(i_DataLen > 7u)
    {
        return FALSE;
    }

    //3. 检查FIFO可写入长度
    GetCanWriteLen(TX_BUS_FIFO, &xCanWriteDataLen, &eStatus);
    if((ERRO_NONE == eStatus) && (msgInfoLen <= xCanWriteDataLen))
    {
        //3.1 填充消息头信息
        TxMsgInfo.TxMsgID = i_xTxId;
        TxMsgInfo.TxMsgLength = sizeof(aMsgBuf);
        TxMsgInfo.TxMsgCallBack = (uint32_t)i_pfNetTxCallBack;
        
        //3.2 填充发送数据缓冲区
        // 同步间隔 + 同步场 + PID + 数据场（固定 8 字节） + 校验场
        aMsgBuf[0u] = (uint8_t)i_xTxId;
        fsl_memcpy(&aMsgBuf[1u], i_pDataBuf, i_DataLen);

        //3.3 写入消息头到FIFO
        WriteDataInFifo(TX_BUS_FIFO, (uint8_t *)&TxMsgInfo, 
            sizeof(tTPTxMsgHeader), &eStatus);
        if(ERRO_NONE != eStatus)
        {
            ClearFIFO(TX_BUS_FIFO, &eStatus);
            return FALSE;
        }

        //3.4 写入消息数据到FIFO
        WriteDataInFifo(TX_BUS_FIFO, (uint8_t *)aMsgBuf, 8, &eStatus);
        if(ERRO_NONE != eStatus)
        {
            ClearFIFO(TX_BUS_FIFO, &eStatus);
            return FALSE;
        }
    }

    //4. 返回发送结果
    return TRUE;
}

/**
 * @brief LIN TP 接收消息实现
 * @param o_pxRxId 输出接收ID
 * @param o_pRxDataLen 输出接收数据长度
 * @param o_pRxBuf 输出接收数据缓冲区
 * @return TRUE-成功，FALSE-失败
 */
static uint8_t LINTP_RxMsg(tUdsId * o_pxRxId,
                           uint8_t * o_pRxDataLen,
                           uint8_t *o_pRxBuf)
{
    //1. 变量初始化
    tLen xCanRxDataLen = 0u;
    tLen xReadDataLen = 0u;
    tErrorCode eStatus;
    tRxMsgInfo stRxCanMsg = {0u};
    uint8_t ucIndex = 0u;
    const uint32_t headerLen = sizeof(stRxCanMsg.rxDataId) + sizeof(stRxCanMsg.rxDataLen);

    //2. 参数安全检查
    ASSERT(NULL_PTR == o_pxRxId);
    ASSERT(NULL_PTR == o_pRxBuf);
    ASSERT(NULL_PTR == o_pRxDataLen);

    //3. 检查FIFO可读取长度
    GetCanReadLen(RX_BUS_FIFO, &xCanRxDataLen, &eStatus);
    if((ERRO_NONE == eStatus) && (headerLen <= xCanRxDataLen))
    {
        //3.1 读取消息头（ID+长度）
        ReadDataFromFifo(RX_BUS_FIFO, headerLen, (uint8_t *)&stRxCanMsg,
            &xReadDataLen, &eStatus);

        if((ERRO_NONE == eStatus) && (headerLen <= xCanRxDataLen))
        {
            //3.2 读取消息数据
            ReadDataFromFifo(RX_BUS_FIFO, stRxCanMsg.rxDataLen, 
                (uint8_t *)&stRxCanMsg.aucDataBuf, &xCanRxDataLen, &eStatus);

            //3.3 检查接收ID有效性
            if(TRUE != LINTP_IsReceivedMsgIDValid(stRxCanMsg.rxDataId))
            {
                return FALSE;
            }
        
            //3.4 填充输出参数
            *o_pxRxId = stRxCanMsg.rxDataId;
            *o_pRxDataLen = stRxCanMsg.rxDataLen;

            //3.5 拷贝接收数据到输出缓冲区
            for(ucIndex = 0u; ucIndex < stRxCanMsg.rxDataLen; ucIndex++)
            {
                o_pRxBuf[ucIndex] = stRxCanMsg.aucDataBuf[ucIndex];
            }

            return TRUE;
         }
    }

    //4. 接收失败返回
    return FALSE;
}

/**
 * @brief 清空LIN TP TX总线FIFO
 * @return TRUE-成功，FALSE-失败
 */
static bool LINTP_ClearTXBUSFIFO(void)
{
    //1. 变量初始化
    bool result = FALSE;
    tErrorCode eStatus = ERRO_NONE;

    //2. 执行FIFO清空
    ClearFIFO(TX_BUS_FIFO, &eStatus);
    if(ERRO_NONE == eStatus)
    {
        result = TRUE;
    }

    //3. 返回清空结果
    return result;
}

/**
 * @brief LIN TP 中止发送消息实现
 */
static void LINTP_AbortTxMsg(void)
{
    //1. 执行中止发送回调
    if(NULL_PTR != gs_pfLINTPAbortTxMsg)
    {
        (gs_pfLINTPAbortTxMsg)();

        //1.1 清空回调函数
        gs_pfTxMsgSuccessfulCallBack = NULL_PTR;
    }

    //2. 清空TX总线FIFO
    if(TRUE != LINTP_ClearTXBUSFIFO())
    {
        TP_DebugPrintf("AbortTxMsg: Clear TX BUS FIFO failed!\n");
    }
}

#endif /*#ifdef EN_LIN_TP*/
