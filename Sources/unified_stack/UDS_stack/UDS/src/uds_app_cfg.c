/*
 * uds_app_cfg.c
 *
 *  Created on: 2026年5月6日
 *      Author: redmiX
 */

//******************************** Includes *********************************//
#include "uds_app_cfg.h"
#include "uds_alg_hal.h"
#include "fls_app.h"
#include "watchdog_hal.h"
//******************************** Includes *********************************//
//---------------------------------------------------------------------------//
//******************************** Typedefs *********************************//
/**
 * @brief UDS时间配置信息结构体
 */
typedef struct
{
    uint8_t calledPeriod;           ///< UDS调用周期
    uint8_t securityRequestCnt;     ///< 安全请求计数阈值
    tUdsTime xLockTime;             ///< 锁定时间
    tUdsTime xS3Server;             ///< S3服务器超时时间
} tUdsTimerInfo;

#ifdef EN_DELAY_TIME
/**
 * @brief 跳转APP延迟时间信息结构体
 */
typedef struct
{
    bool isReceiveUDSMsg;           ///< 是否接收到UDS消息标志
    uint32_t jumpToAPPDelayTime;    ///< 跳转到APP的延迟时间
} tJumpAppDelayTimeInfo;
#endif

/**
 * @brief UDS信息结构体
 */
typedef struct
{
    uint8_t curSessionMode;         ///< 当前会话模式
    uint8_t requsetIdMode;          ///< 当前请求ID模式
    uint8_t securityLevel;          ///< 当前安全级别
    tUdsTime xUdsS3ServerTime;      ///< S3服务器剩余时间
    tUdsTime xSecurityReqLockTime;  ///< 安全请求锁定剩余时间 
} tUdsInfo;

/**
 * @brief 下载数据信息结构体
 */
typedef struct
{
    uint32_t startAddr; ///< 数据起始地址
    uint32_t dataLen;   ///< 数据长度
} tDownloadDataInfo;

/**
 * @brief 安全访问信息结构体
 */
typedef struct
{
    uint8_t subfunctionNUmber;      ///< 子功能编号
    uint8_t requstSession;          ///< 请求的会话模式
    uint8_t requestIDMode;          ///< 请求的ID模式
    uint8_t requestSecurityLevel;   ///< 请求的安全级别
    /**
     * @brief 安全访问处理回调函数
     */
    void (*pfRoutine)(void);
} tUDS_SecurityAccessInfo;

/**
 * @brief 通过标识符写数据子功能信息结构体
 */
typedef struct
{
    uint8_t subfunction;            ///< 子功能
    uint8_t requestSession;         ///< 请求的会话模式
    uint8_t requestIdMode;          ///< 请求的ID模式
    uint8_t requestLevel;           ///< 请求级别
    /**
     * @brief 写入数据处理回调函数
     */
    void (*pfRoutine)(void);
} tUDS_WriteDataByIdentifierInfo;

/**
 * @brief 例行控制检查类型枚举
 */
typedef enum
{
    ERASE_MEMORY_ROUTINE_CONTROL,       ///< 擦除内存例行控制
    CHECK_SUM_ROUTINE_CONTROL,          ///< 校验和例行控制
    CHECK_DEPENDENCY_ROUTINE_CONTROL,   ///< 检查依赖性例行控制
    GET_VERSION,                        ///< 获取版本
} tCheckRoutineCtlInfo;

/**
 * @brief Flash操作超时回调函数类型定义
 */
typedef void (*tpfFlashOperateMoreTimecallback)(uint8_t);
//******************************** Typedefs *********************************//
//---------------------------------------------------------------------------//
//******************************** Defines **********************************//
#define DOWLOAD_DATA_ADDR_LEN (4u)      ///< 下载数据地址长度
#define DOWLOAD_DATA_LEN (4u)           ///< 下载数据长度
//******************************** Defines **********************************//
//---------------------------------------------------------------------------//
//******************************** Macros ***********************************//
/**
 * @brief UDS应用时间转换为计数
 * @param[in] xTime 时间值
 * @return 转换后的计数值
 */
#define UdsAppTimeToCount(xTime) ((xTime) / gs_stUdsAppCfg.calledPeriod)

/**
 * @brief 设置请求ID类型
 * @param[in] xRequestIDType 请求ID类型
 */
#define UDS_SetRequestIdType(xRequestIDType)      \
do{                                               \
    gs_stUdsInfo.requsetIdMode = (xRequestIDType);\
}while(0)
//******************************** Macros ***********************************//
//---------------------------------------------------------------------------//
//****************************** 函数声明 ***********************************//
/****************************** 1. 时间管理 ***********************************/
static tUdsTime UDS_GetUdsS3ServerTime(void);
static void UDS_SubUdsS3ServerTime(tUdsTime i_SubTime);
static tUdsTime UDS_GetUdsSecurityReqLockTime(void);
static void UDS_SubUdsSecurityReqLockTime(tUdsTime i_SubTime);
static bool UDS_IsSecurityRequestLockTimeout(void);

/****************************** 2. 内存操作 ***********************************/
static void UDS_AppMemcopy(const void *i_pvSource, 
                           const uint8_t i_CopyLen, 
                           void *o_pvDest);
static void UDS_AppMemset(const uint8_t i_SetValue, 
                          const uint16_t i_Len, 
                          void *m_pvSource);

/****************************** 3. 安全与校验 ********************************/
static bool UDS_IsReceivedKeyRight(const uint8_t *i_pReceivedKey,
                                   const uint8_t *i_pTxSeed, 
                                   const uint8_t KeyLen);
static bool UDS_IsCheckRoutineControlRight(const tCheckRoutineCtlInfo i_eCheckRoutineCtlId,
                                           const tUdsAppMsgInfo *m_pstPDUMsg);
static bool UDS_IsEraseMemoryRoutineControl(const tUdsAppMsgInfo *m_pstPDUMsg);
static bool UDS_IsCheckSumRoutineControl(const tUdsAppMsgInfo *m_pstPDUMsg);
static bool UDS_IsCheckProgrammingDependency(const tUdsAppMsgInfo *m_pstPDUMsg);
static bool UDS_IsGetVersion(const tUdsAppMsgInfo *m_pstPDUMsg);
static bool UDS_IsWriteFingerprintRight(const tUdsAppMsgInfo *m_pstPDUMsg);

/****************************** 4. 下载地址校验 *******************************/
static bool UDS_IsDownloadDataAddrValid(const uint32_t i_dataAddr, 
                                        const uint32_t i_dataLen);

/****************************** 5. Flash 操作回调及响应 ************************/
static void UDS_DoCheckSum(uint8_t i_TxStatus);
static void UDS_DoEraseFlash(uint8_t i_TxStatus);
static void UDS_DoResponseChecksum(uint8_t i_Status);
static void UDS_DoEraseFlashResponse(uint8_t i_Status);
static void UDS_RequestMoreTime(const uint8_t UDSServiceID, 
                                void (*pcallback)(uint8_t));
static bool UDS_DoCheckProgrammingDependency(void);
static void UDS_TXConfrimMsgCallback(uint8_t i_status);

/****************************** 6. 系统复位 ***********************************/
static void UDS_DoResetMCU(uint8_t i_Txstatus);

/****************************** 7. UDS 诊断服务处理函数 ************************/
static void UDS_DigSession(struct UDSServiceInfo *i_pstUDSServiceInfo,
                           tUdsAppMsgInfo *m_pstPDUMsg);
static void UDS_ControlDTCSetting(struct UDSServiceInfo *i_pstUDSServiceInfo,
                                  tUdsAppMsgInfo *m_pstPDUMsg);
static void UDS_CommunicationControl(struct UDSServiceInfo *i_pstUDSServiceInfo,
                                     tUdsAppMsgInfo *m_pstPDUMsg);
static void UDS_SecurityAccess(struct UDSServiceInfo *i_pstUDSServiceInfo,
                               tUdsAppMsgInfo *m_pstPDUMsg);
static void UDS_WriteDataByIdentifier(struct UDSServiceInfo *i_pstUDSServiceInfo,
                                      tUdsAppMsgInfo *m_pstPDUMsg);
static void UDS_RequestDownload(struct UDSServiceInfo *i_pstUDSServiceInfo,
                                tUdsAppMsgInfo *m_pstPDUMsg);
static void UDS_TransferData(struct UDSServiceInfo *i_pstUDSServiceInfo,
                             tUdsAppMsgInfo *m_pstPDUMsg);
static void UDS_RequestTransferExit(struct UDSServiceInfo *i_pstUDSServiceInfo,
                                    tUdsAppMsgInfo *m_pstPDUMsg);
static void UDS_RoutineControl(struct UDSServiceInfo *i_pstUDSServiceInfo,
                               tUdsAppMsgInfo *m_pstPDUMsg);
static void UDS_ResetECU(struct UDSServiceInfo *i_pstUDSServiceInfo,
                         tUdsAppMsgInfo *m_pstPDUMsg);
static void UDS_TesterPresent(struct UDSServiceInfo *i_pstUDSServiceInfo,
                              tUdsAppMsgInfo *m_pstPDUMsg);
//****************************** 函数声明 ***********************************//
//---------------------------------------------------------------------------//
//******************************** Variables ********************************//
/**
 * @brief UDS时间控制信息配置表
 * @note 用于配置UDS协议的时间参数，如调用周期、安全请求计数阈值等
 */
const static tUdsTimerInfo gs_stUdsAppCfg =
{
    .calledPeriod        = 1u,    /**< UDS调用周期：1ms */
    .securityRequestCnt  = 3u,    /**< 安全请求计数阈值：最多允许3次尝试 */
    .xLockTime           = 10000u,/**< 锁定时间：10000ms */
    .xS3Server           = 5000u  /**< S3服务器超时时间：5000ms */
};

#ifdef EN_DELAY_TIME
/**
 * @brief 跳转到APP的延迟时间信息
 * @note 用于延迟跳转到应用程序，等待UDS消息
 */
static tJumpAppDelayTimeInfo gs_stJumpAPPDelayTimeInfo =
{
    .isReceiveUDSMsg    = false,  /**< 是否接收到UDS消息标志，初始为false */
    .jumpToAPPDelayTime = 0u      /**< 跳转到APP的延迟时间，初始为0 */
};
#endif

/**
 * @brief UDS全局信息（当前会话模式、请求ID、安全级别及剩余时间）
 * @note 记录UDS服务器的实时状态
 */
static tUdsInfo gs_stUdsInfo =
{
    .curSessionMode       = DEFALUT_SESSION, /**< 当前会话模式：初始为默认会话 */
    .requsetIdMode        = ERRO_REQUEST_ID, /**< 当前请求ID模式：初始为错误/无效ID */
    .securityLevel        = NONE_SECURITY,   /**< 当前安全级别：初始无安全级别 */
    .xUdsS3ServerTime     = 0u,              /**< S3服务器剩余时间：初始为0 */
    .xSecurityReqLockTime = 0u               /**< 安全请求锁定剩余时间：初始为0 */
};

/**
 * @brief 下载数据信息（起始地址与长度）
 * @note 用于存储当前下载请求的地址和长度
 */
static tDownloadDataInfo gs_stDowloadDataInfo =
{
    .startAddr = 0u,  /**< 数据起始地址 */
    .dataLen   = 0u   /**< 数据长度 */
};

/** @brief 接收到的块序号 */
static uint8_t gs_RxBlockNum = 0u;

/* 以下为UDS服务子功能配置表 */
/** @brief 擦除内存例程控制ID */
const static uint8_t gs_aEraseMemoryRoutineControlId[] = {0x31u, 0x01u, 0xFFu, 0x00u};

/** @brief 校验和例程控制ID */
const static uint8_t gs_aCheckSumRoutineControlId[] = {0x31u, 0x01u, 0x02u, 0x02u};

/** @brief 检查编程依赖例程控制ID */
const static uint8_t gs_aCheckProgrammingDependencyId[] = {0x31u, 0x01u, 0xFFu, 0x01u};

/** @brief 获取Bootloader版本ID */
const static uint8_t gs_aGetVersion[] = {0x31u, 0x01u, 0x03u, 0xFFu};

/** @brief 写入指纹ID */
const static uint8_t gs_aWriteFingerprintId[] = {0x2Eu, 0xF1u, 0x5Au};

/**
 * @brief Flash擦除或编程超时回调函数指针
 * @note 在Flash操作耗时较长时调用，用于通知上层
 */
static tpfFlashOperateMoreTimecallback gs_pfFlashOperateMoreTimecallback = NULL_PTR;

/**
 * @brief UDS诊断服务配置表
 * @note 每个元素定义一个UDS服务，包括服务号、支持的会话/地址模式和安全级别
 */
const static tUDSService gs_astUDSService[] =
{
    /* 诊断会话控制 (0x10) */
    {
        .serNum     = 0x10u,
        .sessionMode = DEFALUT_SESSION | PROGRAM_SESSION | EXTEND_SESSION,
        .supReqMode  = SUPPORT_PHYSICAL_ADDR | SUPPORT_FUNCTION_ADDR,
        .reqLevel    = NONE_SECURITY,
        .pfSerNameFun = UDS_DigSession
    },

    /* 通讯控制 (0x28) */
    {
        .serNum      = 0x28u,
        .sessionMode = DEFALUT_SESSION | PROGRAM_SESSION | EXTEND_SESSION,
        .supReqMode  = SUPPORT_PHYSICAL_ADDR | SUPPORT_FUNCTION_ADDR,
        .reqLevel    = NONE_SECURITY,
        .pfSerNameFun = UDS_CommunicationControl
    },

    /* 控制DTC设置 (0x85) */
    {
        .serNum      = 0x85u,
        .sessionMode = DEFALUT_SESSION | PROGRAM_SESSION | EXTEND_SESSION,
        .supReqMode  = SUPPORT_PHYSICAL_ADDR | SUPPORT_FUNCTION_ADDR,
        .reqLevel    = NONE_SECURITY,
        .pfSerNameFun = UDS_ControlDTCSetting
    },

    /* 安全访问 (0x27) */
    {
        .serNum      = 0x27u,
        .sessionMode = PROGRAM_SESSION,
        .supReqMode  = SUPPORT_PHYSICAL_ADDR,
        .reqLevel    = NONE_SECURITY,
        .pfSerNameFun = UDS_SecurityAccess
    },

    /* 通过标识符写数据 (0x2E) */
    {
        .serNum      = 0x2Eu,
        .sessionMode = PROGRAM_SESSION,
        .supReqMode  = SUPPORT_PHYSICAL_ADDR,
        .reqLevel    = SECURITY_LEVEL_1,
        .pfSerNameFun = UDS_WriteDataByIdentifier
    },

    /* 请求下载数据 (0x34) */
    {
        .serNum      = 0x34u,
        .sessionMode = PROGRAM_SESSION,
        .supReqMode  = SUPPORT_PHYSICAL_ADDR,
        .reqLevel    = SECURITY_LEVEL_1,
        .pfSerNameFun = UDS_RequestDownload
    },

    /* 传输数据 (0x36) */
    {
        .serNum      = 0x36u,
        .sessionMode = PROGRAM_SESSION,
        .supReqMode  = SUPPORT_PHYSICAL_ADDR,
        .reqLevel    = SECURITY_LEVEL_1,
        .pfSerNameFun = UDS_TransferData
    },

    /* 请求退出传输 (0x37) */
    {
        .serNum      = 0x37u,
        .sessionMode = PROGRAM_SESSION,
        .supReqMode  = SUPPORT_PHYSICAL_ADDR,
        .reqLevel    = SECURITY_LEVEL_1,
        .pfSerNameFun = UDS_RequestTransferExit
    },

    /* 例行控制 (0x31) */
    {
        .serNum      = 0x31u,
        .sessionMode = PROGRAM_SESSION,
        .supReqMode  = SUPPORT_PHYSICAL_ADDR,
        .reqLevel    = SECURITY_LEVEL_1,
        .pfSerNameFun = UDS_RoutineControl
    },

    /* 复位ECU (0x11) */
    {
        .serNum      = 0x11u,
        .sessionMode = PROGRAM_SESSION,
        .supReqMode  = SUPPORT_PHYSICAL_ADDR | SUPPORT_FUNCTION_ADDR,
        .reqLevel    = SECURITY_LEVEL_1,
        .pfSerNameFun = UDS_ResetECU
    },

    /* 测试仪在线 (0x3E) */
    {
        .serNum      = 0x3Eu,
        .sessionMode = DEFALUT_SESSION | PROGRAM_SESSION | EXTEND_SESSION,
        .supReqMode  = SUPPORT_PHYSICAL_ADDR | SUPPORT_FUNCTION_ADDR,
        .reqLevel    = NONE_SECURITY,
        .pfSerNameFun = UDS_TesterPresent
    },
};
//******************************** Variables ********************************//
//---------------------------------------------------------------------------//
//******************************** Functions ********************************//

/**
 * @brief 设置当前会话模式
 * @param[in] i_setSessionMode 会话模式
 */
void UDS_SetCurrentSession(const uint8_t i_setSessionMode)
{
    //1. 设置当前会话模式
    gs_stUdsInfo.curSessionMode = i_setSessionMode;
}

/**
 * @brief 判断当前是否为默认会话
 * @return true-默认会话，false-非默认会话
 */
uint8_t UDS_IsCurDefaultSession(void)
{
    bool isCurDefaultSessionStatus = false;

    //1. 检查当前会话模式
    if(DEFALUT_SESSION == gs_stUdsInfo.curSessionMode)
    {
        isCurDefaultSessionStatus = true;
    }
    else
    {
        isCurDefaultSessionStatus = false;
    }

    return (uint8_t)isCurDefaultSessionStatus;
}

/**
 * @brief 判断S3服务器是否超时
 * @return true-已超时，false-未超时
 */
uint8_t UDS_IsS3ServerTimeout(void)
{
    bool TimeoutStatus = false;

    //1. 检查S3服务器时间是否归零
    if(0u == gs_stUdsInfo.xUdsS3ServerTime)
    {
        TimeoutStatus = true;
    }
    else
    {
        TimeoutStatus = false;
    }

    return (uint8_t)TimeoutStatus;
}

/**
 * @brief 重启S3服务器定时器
 */
void UDS_RestartS3Server(void)
{
    //1. 重新加载S3服务器时间
    gs_stUdsInfo.xUdsS3ServerTime = UdsAppTimeToCount(gs_stUdsAppCfg.xS3Server);
}

/**
 * @brief 判断当前会话模式是否在允许的会话集合中
 * @param[in] i_sessionMode 服务配置中允许的会话模式组合位掩码（可包含多个会话位）
 * @return true-当前会话被允许，false-当前会话不被允许
 */
uint8_t UDS_IsCurSessionCanRequest(uint8_t i_sessionMode)
{
    bool status = false;

    // gs_stUdsInfo.curSessionMode 中仅有一位被置位，表示当前所处的唯一会话；
    // i_sessionMode 是服务表中定义的允许会话组合位掩码。
    // 若当前会话位包含在允许集合中，则校验通过。
    if((i_sessionMode & gs_stUdsInfo.curSessionMode) == gs_stUdsInfo.curSessionMode)
    {
        status = true;
    }
    else
    {
        status = false;
    }

    return (uint8_t)status;
}

/**
 * @brief 判断当前接收ID是否可请求
 * @param[in] i_serRequestIdMode 请求ID模式
 * @return true-可请求，false-不可请求
 */
uint8_t UDS_IsCurRxIdCanRequest(uint8_t i_serRequestIdMode)
{
    bool status = false;

    //1. 检查当前ID模式是否支持
    if((i_serRequestIdMode & gs_stUdsInfo.requsetIdMode) == gs_stUdsInfo.requsetIdMode)
    {
        status = true;
    }
    else
    {
        status = false;
    }

    return (uint8_t)status;
}

/**
 * @brief 判断当前安全级别是否满足请求
 * @param[in] i_securityLevel 请求的安全级别
 * @return true-满足，false-不满足
 */
uint8_t UDS_IsCurSecurityLevelRequest(uint8_t i_securityLevel)
{
    bool status = false;

    //1. 检查安全级别是否匹配
    if(i_securityLevel & gs_stUdsInfo.securityLevel)
    {
        status = true;
    }
    else
    {
        status = false;
    }

    return (uint8_t)status;
}

/**
 * @brief 保存接收到的请求ID类型
 * @param[in] i_serRequestID 请求ID
 */
void UDS_SaveRequestIdType(const uint32_t i_serRequestID)
{
    //1. 判断请求ID类型并保存
    if(i_serRequestID == TP_GetConfigRxMsgPHYID())
    {
        UDS_SetRequestIdType(SUPPORT_PHYSICAL_ADDR);
    }
    else if(i_serRequestID == TP_GetConfigRxMsgFUNID())
    {
        UDS_SetRequestIdType(SUPPORT_FUNCTION_ADDR);
    }
    else
    {
        UDS_SetRequestIdType(ERRO_REQUEST_ID);
    }
}

/**
 * @brief 设置安全级别
 * @param[in] i_setSecurityLevel 安全级别
 */
void UDS_SetSecurityLevel(const uint8_t i_setSecurityLevel)
{
    //1. 设置当前安全级别
    gs_stUdsInfo.securityLevel = i_setSecurityLevel;
}

/**
 * @brief 获取UDS服务配置信息
 * @param[out] m_pSupServItem 支持的服务项数量
 * @return 服务配置表指针
 */
tUDSService *UDS_GetUDSServiceInfo(uint8_t *m_pSupServItem)
{
    //1. 参数安全检查
    ASSERT(NULL_PTR == m_pSupServItem);
    
    //2. 计算服务项数量
    *m_pSupServItem = sizeof(gs_astUDSService) / sizeof(gs_astUDSService[0u]);

    //3. 返回服务表首地址
    return (tUDSService *) &gs_astUDSService[0u];
}

/**
 * @brief 设置UDS消息接收标志
 * @param[in] i_setValue 设置值(true/false)
 */
void UDS_SetIsRxUdsMsg(const uint8_t i_setValue)
{
#ifdef EN_DELAY_TIME
    //1. 设置接收标志
    if(i_setValue)
    {
        gs_stJumpAPPDelayTimeInfo.isReceiveUDSMsg = true;
    }
    else
    {
        gs_stJumpAPPDelayTimeInfo.isReceiveUDSMsg = false;
    }
#endif
}

/**
 * @brief 判断是否接收到UDS消息
 * @return true-已接收，false-未接收
 */
uint8_t UDS_IsRxUdsMsg(void)
{
#ifdef EN_DELAY_TIME
    //1. 返回接收标志
    return (uint8_t)gs_stJumpAPPDelayTimeInfo.isReceiveUDSMsg;
#else
    return 1u;
#endif
}

/**
 * @brief 设置否定响应码
 * @param[in] i_UDSServiceNum 服务编号
 * @param[in] i_erroCode 错误码
 * @param[out] m_pstPDUMsg PDU消息指针
 */
void UDS_SetNegativeErroCode(const uint8_t i_UDSServiceNum,
                             const uint8_t i_erroCode,
                             tUdsAppMsgInfo *m_pstPDUMsg)
{
    //1. 参数安全检查
    ASSERT(NULL_PTR == m_pstPDUMsg);

    //2. 填充否定响应数据
    m_pstPDUMsg->aDataBuf[0u] = NEGTIVE_ID;
    m_pstPDUMsg->aDataBuf[1u] = i_UDSServiceNum;
    m_pstPDUMsg->aDataBuf[2u] = i_erroCode;
    m_pstPDUMsg->xDataLen = 3u;
}

/**
 * @brief UDS系统滴答控制，需在定时中断中周期性调用
 */
void UDS_SystemTickCtl(void)
{
    //1. 递减S3服务器时间
    if(0u != UDS_GetUdsS3ServerTime())
    {
        UDS_SubUdsS3ServerTime(1u);
    }

    //2. 递减安全请求锁定时间
    if(0u != UDS_GetUdsSecurityReqLockTime())
    {
        UDS_SubUdsSecurityReqLockTime(1u);
    }

    //3. 延迟跳转APP处理
#ifdef EN_DELAY_TIME
    if(true != UDS_IsRxUdsMsg())
    {
        //3.1 递减延迟时间
        if(0u != gs_stJumpAPPDelayTimeInfo.jumpToAPPDelayTime)
        {
            gs_stJumpAPPDelayTimeInfo.jumpToAPPDelayTime--;
        }
        else
        {
            //3.2 延迟超时，执行跳转
            Boot_JumpToAppOrNot();
        }
    }
#endif
}

/**
 * @brief 获取UDS S3水印定时器时间(ms)
 * @return 水印定时器时间(ms)
 */
uint32_t UDS_GetUDSS3WatermarkTimerMs(void)
{
    //1. 计算S3水印时间
    const uint32_t watermarkTimerMs = 
        (gs_stUdsAppCfg.xS3Server * S3_TIMER_WATERMARK_PERCENT) / 100u;

    return (uint32_t)watermarkTimerMs;
}

/**
 * @brief 向主机发送UDS消息请求进入bootloader模式
 * @return true-发送成功，false-发送失败
 */
bool UDS_TxMsgToHost(void)
{
    tUdsAppMsgInfo stUdsAppMsg = {0u, 0u, {0u}, NULL_PTR};
    bool ret = false;

    //1. 构造请求进入bootloader的消息
    stUdsAppMsg.xUdsId = TP_GetConfigTxMsgID();
    stUdsAppMsg.xDataLen = 2u;
    stUdsAppMsg.aDataBuf[0u] = 0x50u;
    stUdsAppMsg.aDataBuf[1u] = 0x02u;
    stUdsAppMsg.pfUDSTxMsgServiceCallBack = UDS_TXConfrimMsgCallback;

    //2. 发送消息
    ret = TP_WriteAFrameDataInTP(stUdsAppMsg.xUdsId,
                                 stUdsAppMsg.pfUDSTxMsgServiceCallBack,
                                 stUdsAppMsg.xDataLen,
                                 stUdsAppMsg.aDataBuf);

    return ret;
}

/**
 * @brief 获取S3服务器剩余时间
 * @return 剩余时间计数
 */
static tUdsTime UDS_GetUdsS3ServerTime(void)
{
    return (gs_stUdsInfo.xUdsS3ServerTime);
}

/**
 * @brief 递减S3服务器时间
 * @param[in] i_SubTime 要减去的时间值
 */
static void UDS_SubUdsS3ServerTime(tUdsTime i_SubTime)
{
    gs_stUdsInfo.xUdsS3ServerTime -= i_SubTime;
}

/**
 * @brief 获取安全请求锁定剩余时间
 * @return 剩余锁定时间计数
 */
static tUdsTime UDS_GetUdsSecurityReqLockTime(void)
{
    return (gs_stUdsInfo.xSecurityReqLockTime);
}

/**
 * @brief 递减安全请求锁定时间
 * @param[in] i_SubTime 要减去的时间值
 */
static void UDS_SubUdsSecurityReqLockTime(tUdsTime i_SubTime)
{
    gs_stUdsInfo.xSecurityReqLockTime -= i_SubTime;
}

/**
 * @brief 判断安全请求是否处于锁定状态
 * @return true-锁定中，false-未锁定
 */
static bool UDS_IsSecurityRequestLockTimeout(void)
{
    bool status = false;

    //1. 检查锁定时间是否非零
    if(0u != gs_stUdsInfo.xSecurityReqLockTime)
    {
        status = true;
    }
    else
    {
        status = false;
    }

    return status;
}

/**
 * @brief 应用层内存拷贝
 * @param[in] i_pvSource 源地址
 * @param[in] i_CopyLen 拷贝长度
 * @param[out] o_pvDest 目标地址
 */
static void UDS_AppMemcopy(const void *i_pvSource, 
                           const uint8_t i_CopyLen, 
                           void *o_pvDest)
{
    //1. 参数安全检查
    ASSERT(NULL_PTR == i_pvSource);
    ASSERT(NULL_PTR == o_pvDest);
    
    //2. 执行内存拷贝
    fsl_memcpy(o_pvDest, i_pvSource, i_CopyLen);
}

/**
 * @brief 应用层内存置位
 * @param[in] i_SetValue 设置值
 * @param[in] i_Len 长度
 * @param[out] m_pvSource 目标地址
 */
static void UDS_AppMemset(const uint8_t i_SetValue, 
                          const uint16_t i_Len, 
                          void *m_pvSource)
{
    //1. 参数安全检查
    ASSERT(NULL_PTR == m_pvSource);
    
    //2. 执行内存置位
    fsl_memset(m_pvSource, i_SetValue, i_Len);
}

/**
 * @brief 检查接收到的密钥是否正确
 * @param[in] i_pReceivedKey 接收到的密钥
 * @param[in] i_pTxSeed 发送的种子
 * @param[in] KeyLen 密钥长度
 * @return true-密钥正确，false-密钥错误
 */
static bool UDS_IsReceivedKeyRight(const uint8_t *i_pReceivedKey,
                                   const uint8_t *i_pTxSeed, 
                                   const uint8_t KeyLen)
{
    uint8_t index = 0u;
    uint8_t aPlainText[AES_SEED_LEN] = {0u};

    //1. 参数安全检查
    ASSERT(NULL_PTR == i_pReceivedKey);
    ASSERT(NULL_PTR == i_pTxSeed);

    //2. 解密接收到的密钥
    UDS_ALG_HAL_DecryptData(i_pReceivedKey, KeyLen, aPlainText);

    //3. 逐字节比对
    index = 0u;
    while(index < AES_SEED_LEN)
    {
        if(aPlainText[index] != i_pTxSeed[index])
        {
            return false;
        }

        index++;
    }

    return true;
}

/**
 * @brief 检查例行控制权限
 * @param[in] i_eCheckRoutineCtlId 例行控制检查类型
 * @param[in] m_pstPDUMsg PDU消息指针
 * @return true-权限匹配，false-权限不匹配
 */
static bool UDS_IsCheckRoutineControlRight(const tCheckRoutineCtlInfo i_eCheckRoutineCtlId,
                                           const tUdsAppMsgInfo *m_pstPDUMsg)
{
    uint8_t Index = 0u;
    uint8_t FindCnt = 0u;
    uint8_t *pDestRoutineCltId = NULL_PTR;

    //1. 参数安全检查
    ASSERT(NULL_PTR == m_pstPDUMsg);

    //2. 根据检查类型获取目标ID和长度
    switch(i_eCheckRoutineCtlId)
    {
        case ERASE_MEMORY_ROUTINE_CONTROL:
            pDestRoutineCltId = (uint8_t *)&gs_aEraseMemoryRoutineControlId[0u];
            FindCnt = sizeof(gs_aEraseMemoryRoutineControlId);
            break;

        case CHECK_SUM_ROUTINE_CONTROL :
            pDestRoutineCltId = (uint8_t *)&gs_aCheckSumRoutineControlId[0u];
            FindCnt = sizeof(gs_aCheckSumRoutineControlId);
            break;

        case CHECK_DEPENDENCY_ROUTINE_CONTROL :
            pDestRoutineCltId = (uint8_t *)&gs_aCheckProgrammingDependencyId[0u];
            FindCnt = sizeof(gs_aCheckProgrammingDependencyId);
            break;

        case GET_VERSION:
            pDestRoutineCltId = (uint8_t *)&gs_aGetVersion[0u];
            FindCnt = sizeof(gs_aGetVersion);
            break;

        default :
            return false;
    }

        //3. 检查数据长度和指针有效性
    if((NULL_PTR == pDestRoutineCltId) || (m_pstPDUMsg->xDataLen < FindCnt))
    {
        return false;
    }

        //4. 逐字节比对ID
    while(Index < FindCnt)
    {
        if(m_pstPDUMsg->aDataBuf[Index] != pDestRoutineCltId[Index])
        {
            return false;
        }

        Index++;
    }

    return true;
}

/**
 * @brief 判断是否为擦除内存例行控制
 * @param[in] m_pstPDUMsg PDU消息指针
 * @return true-是，false-否
 */
static bool UDS_IsEraseMemoryRoutineControl(const tUdsAppMsgInfo *m_pstPDUMsg)
{
    ASSERT(NULL_PTR == m_pstPDUMsg);
    
    return UDS_IsCheckRoutineControlRight(ERASE_MEMORY_ROUTINE_CONTROL, 
                                          m_pstPDUMsg);
}

/**
 * @brief 判断是否为校验和例行控制
 * @param[in] m_pstPDUMsg PDU消息指针
 * @return true-是，false-否
 */
static bool UDS_IsCheckSumRoutineControl(const tUdsAppMsgInfo *m_pstPDUMsg)
{
    ASSERT(NULL_PTR == m_pstPDUMsg);
    
    return UDS_IsCheckRoutineControlRight(CHECK_SUM_ROUTINE_CONTROL, 
                                          m_pstPDUMsg);
}

/**
 * @brief 判断是否为检查编程依赖性例行控制
 * @param[in] m_pstPDUMsg PDU消息指针
 * @return true-是，false-否
 */
static bool UDS_IsCheckProgrammingDependency(const tUdsAppMsgInfo *m_pstPDUMsg)
{
    ASSERT(NULL_PTR == m_pstPDUMsg);
    
    return UDS_IsCheckRoutineControlRight(CHECK_DEPENDENCY_ROUTINE_CONTROL, 
                                          m_pstPDUMsg);
}

/**
 * @brief 判断是否为获取版本例行控制
 * @param[in] m_pstPDUMsg PDU消息指针
 * @return true-是，false-否
 */
static bool UDS_IsGetVersion(const tUdsAppMsgInfo *m_pstPDUMsg)
{
    ASSERT(NULL_PTR == m_pstPDUMsg);
    
    return UDS_IsCheckRoutineControlRight(GET_VERSION, m_pstPDUMsg);
}

/**
 * @brief 判断是否为写入指纹权限
 * @param[in] m_pstPDUMsg PDU消息指针
 * @return true-有权限，false-无权限
 */
static bool UDS_IsWriteFingerprintRight(const tUdsAppMsgInfo *m_pstPDUMsg)
{
    uint8_t Index = 0u;
    uint8_t WriteFingerprintIdLen = 0u;

    //1. 参数安全检查
    ASSERT(NULL_PTR == m_pstPDUMsg);

    //2. 获取指纹ID长度
    WriteFingerprintIdLen = sizeof(gs_aWriteFingerprintId);

    //3. 检查数据长度
    if(m_pstPDUMsg->xDataLen < WriteFingerprintIdLen)
    {
        return false;
    }

    //4. 逐字节比对指纹ID
    while(Index < WriteFingerprintIdLen)
    {
        if(m_pstPDUMsg->aDataBuf[Index] != gs_aWriteFingerprintId[Index])
        {
            return false;
        }

        Index++;
    }

    return true;
}

/**
 * @brief 判断下载数据地址是否有效
 * @param[in] i_dataAddr 数据地址
 * @param[in] i_dataLen 数据长度
 * @return true-地址有效，false-地址无效
 */
static bool UDS_IsDownloadDataAddrValid(const uint32_t i_dataAddr, 
                                        const uint32_t i_dataLen)
{
    bool res = false;
    tAPPType requestAPPType = APP_INVLID_TYPE;

    //1. 检查是否为Flash驱动数据
    if(true == Flash_IsFlashDriverData(i_dataAddr, i_dataLen))
    {
        res = true;
    }
    else
    {
        //2. 检查APP A区域
        requestAPPType = APP_A_TYPE;
        res = Flash_IsValidAddr(APP_A_TYPE, i_dataAddr, i_dataLen);
#ifdef EN_SUPPORT_APP_B
        //3. 检查APP B区域
        if(true != res)
        {
            requestAPPType = APP_B_TYPE;
            res = Flash_IsValidAddr(APP_B_TYPE, i_dataAddr, i_dataLen);
        }
#endif
        //4. 检查区域是否已擦除
        if(true == res)
        {
            res = Flash_IsAPPTypeErased(requestAPPType);
            if(true != res)
            {
                FLS_DebugPrintf("%s: APP Type(%d) is not erased!\n", 
                                __func__, requestAPPType);
            }
        }
    }
	
    return res;
}


/**
 * @brief 执行校验和检查
 * @param[in] i_TxStatus 发送状态
 */
static void UDS_DoCheckSum(uint8_t i_TxStatus)
{
    // 0x78 发送成功后才启动 Flash 校验，避免诊断仪未进入 P2* 等待
    if(TX_MSG_SUCCESSFUL == i_TxStatus)
    {
        // 启动异步 CRC 校验：完成后回调 UDS_DoResponseChecksum 发最终结果
        Flash_SetOperateFlashActiveJob(FLASH_CHECKING, 
                                       &UDS_DoResponseChecksum, 
                                       0x31u, 
                                       &UDS_RequestMoreTime);
    }
}

/**
 * @brief 执行擦除Flash
 * @param[in] i_TxStatus 发送状态
 */
static void UDS_DoEraseFlash(uint8_t i_TxStatus)
{
    //1. 发送成功后启动Flash擦除任务
    if(TX_MSG_SUCCESSFUL == i_TxStatus)
    {
        Flash_SetOperateFlashActiveJob(FLASH_ERASING, 
                                       &UDS_DoEraseFlashResponse, 
                                       0x31u, 
                                       &UDS_RequestMoreTime);
    }
}

/**
 * @brief 发送校验和响应
 * @param[in] i_Status 校验状态
 */
static void UDS_DoResponseChecksum(uint8_t i_Status)
{
    uint8_t Index = 0u;
    uint8_t aResponseBuf[8u] = {0u};
    uint8_t TxDataLen = 0u;
    tUdsId UdsTxId = 0u;

    //1. 构造响应基础数据
    TxDataLen = sizeof(gs_aCheckSumRoutineControlId) / 
                sizeof(gs_aCheckSumRoutineControlId[0u]);
    aResponseBuf[0u] = gs_aCheckSumRoutineControlId[0u] + 0x40u;

    //2. 填充例行控制ID
    for(Index = 0u; Index < TxDataLen - 1u; Index++)
    {
        aResponseBuf[Index + 1u] = gs_aCheckSumRoutineControlId[Index + 1u];
    }

    //3. 设置校验结果状态
    if(true == i_Status)
    {
        aResponseBuf[TxDataLen] = 0u;
    }
    else
    {
        aResponseBuf[TxDataLen] = 1u;
        UDS_DebugPrintf("%s: Check CRC faild!\n", __func__);
    }

    TxDataLen++;

    //4. 发送响应
    UdsTxId = TP_GetConfigTxMsgID();
    (void)TP_WriteAFrameDataInTP(UdsTxId, NULL_PTR, TxDataLen, aResponseBuf);
}

/**
 * @brief 发送擦除Flash响应
 * @param[in] i_Status 擦除状态
 */
static void UDS_DoEraseFlashResponse(uint8_t i_Status)
{
    uint8_t Index = 0u;
    uint8_t aResponseBuf[8u] = {0u};
    uint8_t TxDataLen = 0u;
    tUdsId UdsTxId = 0u;

    //1. 构造响应基础数据
    TxDataLen = sizeof(gs_aEraseMemoryRoutineControlId) / 
                sizeof(gs_aEraseMemoryRoutineControlId[0u]);
    aResponseBuf[0u] = gs_aEraseMemoryRoutineControlId[0u] + 0x40u;

    //2. 填充例行控制ID
    for(Index = 0u; Index < TxDataLen - 1u; Index++)
    {
        aResponseBuf[Index + 1u] = gs_aEraseMemoryRoutineControlId[Index + 1u];
    }

    //3. 设置擦除结果状态
    if(true == i_Status)
    {
        aResponseBuf[TxDataLen] = 0u;
    }
    else
    {
        aResponseBuf[TxDataLen] = 1u;
    }

    TxDataLen++;

    //4. 发送响应
    UdsTxId = TP_GetConfigTxMsgID();
    (void)TP_WriteAFrameDataInTP(UdsTxId, NULL_PTR, TxDataLen, aResponseBuf);
}

/**
 * @brief Flash操作请求更多时间的回调函数
 * @param[in] i_TxStatus 发送状态
 */
static void RequestMoreTimeCallback(uint8_t i_TxStatus)
{
    //1. 发送成功时重启S3定时器
    if(TX_MSG_SUCCESSFUL == i_TxStatus)
    {
        UDS_RestartS3Server();
    }

    //2. 调用用户注册的回调
    if(NULL_PTR != gs_pfFlashOperateMoreTimecallback)
    {
        gs_pfFlashOperateMoreTimecallback(i_TxStatus);
        gs_pfFlashOperateMoreTimecallback = NULL_PTR;
    }
}

/**
 * @brief 请求更多处理时间
 * @param[in] UDSServiceID UDS服务ID
 * @param[in] pcallback 超时回调函数指针
 */
static void UDS_RequestMoreTime(const uint8_t UDSServiceID, 
                                void (*pcallback)(uint8_t))
{
    tUdsAppMsgInfo stMsgBuf = {0};

    //1. 参数安全检查
    ASSERT(NULL_PTR == pcallback);

    //2. 构造否定响应消息(RCRRP)
    stMsgBuf.xUdsId = TP_GetConfigTxMsgID();
    UDS_SetNegativeErroCode(UDSServiceID, RCRRP, &stMsgBuf);
    stMsgBuf.pfUDSTxMsgServiceCallBack = &RequestMoreTimeCallback;
    gs_pfFlashOperateMoreTimecallback = pcallback;

    //3. 发送请求等待响应
    (void)TP_WriteAFrameDataInTP(stMsgBuf.xUdsId, 
                                 stMsgBuf.pfUDSTxMsgServiceCallBack,
                                 stMsgBuf.xDataLen, 
                                 stMsgBuf.aDataBuf);
}

/**
 * @brief 执行检查编程依赖性
 * @return true-检查通过，false-检查失败
 */
static bool UDS_DoCheckProgrammingDependency(void)
{
    bool ret = false;
    
    //1. 检查Flash中APP信息是否有效
    if(true == Flash_IsReadAppInfoFromFlashValid())
    {
        //2. 检查APP是否有效
        if(true == Flash_IsAppInFlashValid())
        {
            ret = true;
        }
        else
        {
            ret = false;
        }
    }
    else
    {
        ret = false;
    }

    return ret;
}

/**
 * @brief 发送确认消息回调
 * @param[in] i_status 发送状态
 */
static void UDS_TXConfrimMsgCallback(uint8_t i_status)
{
    //1. 发送成功后重置会话和安全级别
    if(TX_MSG_SUCCESSFUL == i_status)
    {
        UDS_SetCurrentSession(PROGRAM_SESSION);
        UDS_SetSecurityLevel(NONE_SECURITY);

        //2. 重启S3服务器定时器
        UDS_RestartS3Server();
    }
}

/**
 * @brief 执行MCU复位
 * @param[in] i_Txstatus 发送状态
 */
static void UDS_DoResetMCU(uint8_t i_Txstatus)
{
    //1. 检查发送是否成功
    if(TX_MSG_SUCCESSFUL == i_Txstatus)
    {
        //1.1 复位ECU
        WATCHDOG_HAL_SystemRest();

        //1.2 等待看门狗复位
        while(1)
        {
        }
    }
}

/**
 * @brief 诊断会话控制服务
 * @param[in,out] i_pstUDSServiceInfo 服务信息指针
 * @param[in,out] m_pstPDUMsg PDU消息指针
 */
static void UDS_DigSession(struct UDSServiceInfo *i_pstUDSServiceInfo,
                           tUdsAppMsgInfo *m_pstPDUMsg)
{
    uint8_t requestSubfunction = 0u;

    //1. 参数安全检查
    ASSERT(NULL_PTR == m_pstPDUMsg);
    ASSERT(NULL_PTR == i_pstUDSServiceInfo);

    //2. 获取请求子功能
    requestSubfunction = m_pstPDUMsg->aDataBuf[1u];

    //3. 填充肯定响应基础数据
    m_pstPDUMsg->aDataBuf[0u] = i_pstUDSServiceInfo->serNum + 0x40u;
    m_pstPDUMsg->aDataBuf[1u] = requestSubfunction;
    m_pstPDUMsg->xDataLen = 2u;

    //4. 根据子功能处理会话切换
    switch(requestSubfunction)
    {
        //4.1 默认会话
        case 0x01u :
        case 0x81u :
            UDS_SetCurrentSession(DEFALUT_SESSION);

            if(0x81u == requestSubfunction)
            {
                m_pstPDUMsg->xDataLen = 0u;
            }
            break;

        //4.2 编程会话
        case 0x02u :
        case 0x82u :
            UDS_SetCurrentSession(PROGRAM_SESSION);

            if(0x82u == requestSubfunction)
            {
                m_pstPDUMsg->xDataLen = 0u;
            }

            /*restart s3server time*/
            UDS_RestartS3Server();
            break;

        //4.3 扩展会话
        case 0x03u :
        case 0x83u :
            UDS_SetCurrentSession(EXTEND_SESSION);

            if(0x83u == requestSubfunction)
            {
                m_pstPDUMsg->xDataLen = 0u;
            }

            /*restart s3server time*/
            UDS_RestartS3Server();
            break;

        //4.4 子功能不支持
        default :
            UDS_SetNegativeErroCode(i_pstUDSServiceInfo->serNum, 
                                    SFNS, 
                                    m_pstPDUMsg);
            break;
    }
}

/**
 * @brief 控制DTC设置服务
 * @param[in,out] i_pstUDSServiceInfo 服务信息指针
 * @param[in,out] m_pstPDUMsg PDU消息指针
 */
static void UDS_ControlDTCSetting(struct UDSServiceInfo *i_pstUDSServiceInfo,
                                  tUdsAppMsgInfo *m_pstPDUMsg)
{
    uint8_t requestSubfunction = 0u;

    //1. 参数安全检查
    ASSERT(NULL_PTR == m_pstPDUMsg);
    ASSERT(NULL_PTR == i_pstUDSServiceInfo);

    //2. 获取请求子功能
    requestSubfunction = m_pstPDUMsg->aDataBuf[1u];

    //3. 根据子功能处理
    switch(requestSubfunction)
    {
        case 0x01u :
        case 0x02u :
            m_pstPDUMsg->aDataBuf[0u] = i_pstUDSServiceInfo->serNum + 0x40u;
            m_pstPDUMsg->aDataBuf[1u] = requestSubfunction;
            m_pstPDUMsg->xDataLen = 2u;
            break;

        case 0x81u :
        case 0x82u :
            m_pstPDUMsg->xDataLen = 0u;
            break;

        default :
            UDS_SetNegativeErroCode(i_pstUDSServiceInfo->serNum, 
                                    SFNS, 
                                    m_pstPDUMsg);
            break;
    }
}

/**
 * @brief 通信控制服务
 * @param[in,out] i_pstUDSServiceInfo 服务信息指针
 * @param[in,out] m_pstPDUMsg PDU消息指针
 */
static void UDS_CommunicationControl(struct UDSServiceInfo *i_pstUDSServiceInfo,
                                     tUdsAppMsgInfo *m_pstPDUMsg)
{
    uint8_t requestSubfunction = 0u;

    //1. 参数安全检查
    ASSERT(NULL_PTR == m_pstPDUMsg);
    ASSERT(NULL_PTR == i_pstUDSServiceInfo);

    //2. 获取请求子功能
    requestSubfunction = m_pstPDUMsg->aDataBuf[1u];

    //3. 根据子功能处理
    switch(requestSubfunction)
    {
        case 0x0u :
        case 0x03u :
            m_pstPDUMsg->aDataBuf[0u] = i_pstUDSServiceInfo->serNum + 0x40u;
            m_pstPDUMsg->aDataBuf[1u] = requestSubfunction;
            m_pstPDUMsg->xDataLen = 2u;
            break;

        case 0x80u :
        case 0x83u :
            /*don't transmit uds message.*/
            m_pstPDUMsg->aDataBuf[0u] = 0u;
            m_pstPDUMsg->xDataLen = 0u;
            break;

        default :
            UDS_SetNegativeErroCode(i_pstUDSServiceInfo->serNum, 
                                    SFNS, 
                                    m_pstPDUMsg);
            break;
    }
}

/**
 * @brief 安全访问服务
 * @param[in,out] i_pstUDSServiceInfo 服务信息指针
 * @param[in,out] m_pstPDUMsg PDU消息指针
 */
static void UDS_SecurityAccess(struct UDSServiceInfo *i_pstUDSServiceInfo,
                               tUdsAppMsgInfo *m_pstPDUMsg)
{
    uint8_t requestSubfunction = 0u;
    static uint8_t s_aSeedBuf[AES_SEED_LEN] = {0u};
    bool ret = false;

    //1. 参数安全检查
    ASSERT(NULL_PTR == m_pstPDUMsg);
    ASSERT(NULL_PTR == i_pstUDSServiceInfo);

    //2. 获取子功能
    requestSubfunction = m_pstPDUMsg->aDataBuf[1u];

    //3. 根据子功能处理
    switch(requestSubfunction)
    {
        //3.1 请求种子
        case 0x01u :
            m_pstPDUMsg->aDataBuf[0u] = i_pstUDSServiceInfo->serNum + 0x40u;

            //3.1.1 获取随机数种子
            ret = UDS_ALG_HAL_GetRandom(AES_SEED_LEN, s_aSeedBuf);
            
            if(true == ret)
            {
                UDS_AppMemcopy(s_aSeedBuf, 
                               AES_SEED_LEN, 
                               &m_pstPDUMsg->aDataBuf[2u]);
                m_pstPDUMsg->xDataLen = 2u + AES_SEED_LEN;
            }
            else
            {
                UDS_SetNegativeErroCode(i_pstUDSServiceInfo->serNum, 
                                        IK, 
                                        m_pstPDUMsg);
            }
            break;

        //3.2 发送密钥验证
        case 0x02u :
            //3.2.1 计算密钥并验证
            if(true == UDS_IsReceivedKeyRight(&m_pstPDUMsg->aDataBuf[2u], 
                                                s_aSeedBuf, 
                                                AES_SEED_LEN))
            {
                m_pstPDUMsg->aDataBuf[0u] = i_pstUDSServiceInfo->serNum + 0x40u;
                m_pstPDUMsg->xDataLen = 2u;

                //3.2.2 清除种子缓冲区
                UDS_AppMemset(0x1u, sizeof(s_aSeedBuf), s_aSeedBuf);

                //3.2.3 设置安全级别
                UDS_SetSecurityLevel(SECURITY_LEVEL_1);
            }
            else
            {
                UDS_SetNegativeErroCode(i_pstUDSServiceInfo->serNum, 
                                        IK, 
                                        m_pstPDUMsg);
            }
            break;

        default :
            break;
    }
}

/**
 * @brief 通过标识符写数据服务
 * @param[in,out] i_pstUDSServiceInfo 服务信息指针
 * @param[in,out] m_pstPDUMsg PDU消息指针
 */
static void UDS_WriteDataByIdentifier(struct UDSServiceInfo *i_pstUDSServiceInfo,
                                      tUdsAppMsgInfo *m_pstPDUMsg)
{
    //1. 参数安全检查
    ASSERT(NULL_PTR == m_pstPDUMsg);
    ASSERT(NULL_PTR == i_pstUDSServiceInfo);

    //2. 检查是否为写入指纹ID
    if(true)//== UDS_IsWriteFingerprintRight(m_pstPDUMsg))
    {
        //2.1 执行写入指纹(暂注释)
        //Flash_SavePrintfigner(&m_pstPDUMsg->aDataBuf[3u], 
        //                      (m_pstPDUMsg->xDataLen - 3u));

        //2.2 填充肯定响应
        m_pstPDUMsg->aDataBuf[0u] = i_pstUDSServiceInfo->serNum + 0x40u;
        m_pstPDUMsg->aDataBuf[1u] = 0xF1u;
        m_pstPDUMsg->aDataBuf[2u] = 0x5Au;
        m_pstPDUMsg->xDataLen = 3u;
    }
    else
    {
        //3. 指纹ID不匹配，返回否定响应
        UDS_SetNegativeErroCode(i_pstUDSServiceInfo->serNum, 
                                SFNS, 
                                m_pstPDUMsg);
    }
}

/**
 * @brief 请求下载服务
 * @param[in,out] i_pstUDSServiceInfo 服务信息指针
 * @param[in,out] m_pstPDUMsg PDU消息指针
 */
static void UDS_RequestDownload(struct UDSServiceInfo *i_pstUDSServiceInfo,
                                tUdsAppMsgInfo *m_pstPDUMsg)
{
    uint8_t Index = 0u;
    bool Ret = true;

    //1. 参数安全检查
    ASSERT(NULL_PTR == m_pstPDUMsg);
    ASSERT(NULL_PTR == i_pstUDSServiceInfo);

    //2. 检查数据长度是否足够
    if(m_pstPDUMsg->xDataLen < (DOWLOAD_DATA_ADDR_LEN + DOWLOAD_DATA_LEN + 1u + 2u))
    {
        Ret = false;
        UDS_SetNegativeErroCode(i_pstUDSServiceInfo->serNum, 
                                IMLOIF, 
                                m_pstPDUMsg);
    }

    //3. 解析下载地址和长度
    if(true == Ret)
    {
        gs_stDowloadDataInfo.startAddr = 0u;
        for(Index = 0u; Index < DOWLOAD_DATA_ADDR_LEN; Index++)
        {
            gs_stDowloadDataInfo.startAddr <<= 8u;
            gs_stDowloadDataInfo.startAddr |= m_pstPDUMsg->aDataBuf[Index + 3u];
        }

        gs_stDowloadDataInfo.dataLen = 0u;
        for(Index = 0u; Index < DOWLOAD_DATA_LEN; Index++)
        {
            gs_stDowloadDataInfo.dataLen <<= 8u;
            gs_stDowloadDataInfo.dataLen |= m_pstPDUMsg->aDataBuf[Index + 7u];
        }
    }

    //4. 验证地址和长度有效性
    if((true != UDS_IsDownloadDataAddrValid(gs_stDowloadDataInfo.startAddr, 
                                            gs_stDowloadDataInfo.dataLen)) ||
       (true != Ret))
    {
        UDS_SetNegativeErroCode(i_pstUDSServiceInfo->serNum, 
                                ROOR, 
                                m_pstPDUMsg);
        Ret = false;
    }

    //5. 设置下载状态并返回肯定响应
    if(true == Ret)
    {
        Flash_SetNextDownloadStep(FL_TRANSFER_STEP);
        Flash_SaveDownloadDataInfo(gs_stDowloadDataInfo.startAddr, 
                                   gs_stDowloadDataInfo.dataLen);

        m_pstPDUMsg->aDataBuf[0u] = i_pstUDSServiceInfo->serNum + 0x40u;
        m_pstPDUMsg->aDataBuf[1u] = 0x10u;
        m_pstPDUMsg->aDataBuf[2u] = 0x80u;
        m_pstPDUMsg->xDataLen = 3u;

        gs_RxBlockNum = 1u;
    }
    else
    {
        //6. 下载参数错误，重置状态
        Flash_InitDowloadInfo();
        Flash_SetNextDownloadStep(FL_REQUEST_STEP);
    }
}

/**
 * @brief 传输数据服务
 * @param[in,out] i_pstUDSServiceInfo 服务信息指针
 * @param[in,out] m_pstPDUMsg PDU消息指针
 */
static void UDS_TransferData(struct UDSServiceInfo *i_pstUDSServiceInfo,
                             tUdsAppMsgInfo *m_pstPDUMsg)
{
    bool Ret = true;

    //1. 参数安全检查
    ASSERT(NULL_PTR == m_pstPDUMsg);
    ASSERT(NULL_PTR == i_pstUDSServiceInfo);

    //2. 检查下载步骤是否正确
    if((FL_TRANSFER_STEP != Flash_GetCurDownloadStep()) && (true == Ret))
    {
        Ret = false;
        UDS_SetNegativeErroCode(i_pstUDSServiceInfo->serNum, 
                                RSE, 
                                m_pstPDUMsg);
    }

    //3. 检查块序号是否正确
    if((gs_RxBlockNum != m_pstPDUMsg->aDataBuf[1u]) && (true == Ret))
    {
        Ret = false;
        UDS_SetNegativeErroCode(i_pstUDSServiceInfo->serNum, 
                                RSE, 
                                m_pstPDUMsg);
    }

    gs_RxBlockNum++;

    //4. 编程数据到Flash
    if((true != Flash_ProgramRegion(gs_stDowloadDataInfo.startAddr,
                                    &m_pstPDUMsg->aDataBuf[2u], 
                                    (m_pstPDUMsg->xDataLen - 2u))) && 
       (true == Ret))
    {
        Ret = false;
        UDS_SetNegativeErroCode(i_pstUDSServiceInfo->serNum, 
                                CNC, 
                                m_pstPDUMsg);
    }
    else
    {
        gs_stDowloadDataInfo.startAddr += (m_pstPDUMsg->xDataLen - 2u);
        gs_stDowloadDataInfo.dataLen -= (m_pstPDUMsg->xDataLen - 2u);
    }

    //5. 检查是否接收完所有数据
    if((0u == gs_stDowloadDataInfo.dataLen) && (true == Ret))
    {
        gs_RxBlockNum = 0u;
        Flash_SetNextDownloadStep(FL_EXIT_TRANSFER_STEP);
    }

    //6. 构造响应
    if(true == Ret)
    {
        m_pstPDUMsg->aDataBuf[0u] = i_pstUDSServiceInfo->serNum + 0x40u;
        m_pstPDUMsg->xDataLen = 4u;
    }
    else
    {
        Flash_InitDowloadInfo();
        Flash_SetNextDownloadStep(FL_REQUEST_STEP);
        gs_RxBlockNum = 0u;
    }
}

/**
 * @brief 请求传输退出服务
 * @param[in,out] i_pstUDSServiceInfo 服务信息指针
 * @param[in,out] m_pstPDUMsg PDU消息指针
 */
static void UDS_RequestTransferExit(struct UDSServiceInfo *i_pstUDSServiceInfo,
                                    tUdsAppMsgInfo *m_pstPDUMsg)
{
    bool Ret = true;

    //1. 参数安全检查
    ASSERT(NULL_PTR == m_pstPDUMsg);
    ASSERT(NULL_PTR == i_pstUDSServiceInfo);

    //2. 检查当前步骤是否为传输退出
    if(FL_EXIT_TRANSFER_STEP != Flash_GetCurDownloadStep())
    {
        Ret = false;
        UDS_SetNegativeErroCode(i_pstUDSServiceInfo->serNum, 
                                RSE, 
                                m_pstPDUMsg);
    }

    //3. 设置下一步为校验和并返回肯定响应
    if(true == Ret)
    {
        Flash_SetNextDownloadStep(FL_CHECKSUM_STEP);
        m_pstPDUMsg->aDataBuf[0u] = i_pstUDSServiceInfo->serNum + 0x40u;
        m_pstPDUMsg->xDataLen = 1u;
    }
    else
    {
        Flash_InitDowloadInfo();
    }
}

/**
 * @brief 例行控制服务
 * @param[in,out] i_pstUDSServiceInfo 服务信息指针
 * @param[in,out] m_pstPDUMsg PDU消息指针
 */
static void UDS_RoutineControl(struct UDSServiceInfo *i_pstUDSServiceInfo,
                               tUdsAppMsgInfo *m_pstPDUMsg)
{
    bool ret = false;
    uint32_t ReceivedCrc = 0u;
    uint8_t aSWVersion[] = BOOTLOADER_SW_VERSION;
    uint8_t aHWVersion[] = BOOTLOADER_HW_VERSION;
    uint8_t offset = 0u;

    //1. 参数安全检查
    ASSERT(NULL_PTR == m_pstPDUMsg);
    ASSERT(NULL_PTR == i_pstUDSServiceInfo);

    //2. 重启S3服务器定时器
    UDS_RestartS3Server();

    //3. 判断例行控制类型并处理
    if(true == UDS_IsEraseMemoryRoutineControl(m_pstPDUMsg))
    {
        //3.1 擦除内存例行控制
        UDS_SetNegativeErroCode(i_pstUDSServiceInfo->serNum, 
                                RCRRP, 
                                m_pstPDUMsg);
        m_pstPDUMsg->pfUDSTxMsgServiceCallBack = &UDS_DoEraseFlash;
    }
    else if(true == UDS_IsCheckSumRoutineControl(m_pstPDUMsg))
    {
        //3.2 校验和例行控制
        ReceivedCrc = m_pstPDUMsg->aDataBuf[4u];
        ReceivedCrc = (ReceivedCrc << 8u) | m_pstPDUMsg->aDataBuf[5u];
        ReceivedCrc = (ReceivedCrc << 8u) | m_pstPDUMsg->aDataBuf[6u];
        ReceivedCrc = (ReceivedCrc << 8u) | m_pstPDUMsg->aDataBuf[7u];
        Flash_SavedReceivedCheckSumCrc(ReceivedCrc);

        UDS_SetNegativeErroCode(i_pstUDSServiceInfo->serNum, 
                                RCRRP, 
                                m_pstPDUMsg);
        m_pstPDUMsg->pfUDSTxMsgServiceCallBack = &UDS_DoCheckSum;
    }
    else if(true == UDS_IsCheckProgrammingDependency(m_pstPDUMsg))
    {    
        //3.3 检查编程依赖性
        m_pstPDUMsg->aDataBuf[0u] = i_pstUDSServiceInfo->serNum + 0x40u;
        m_pstPDUMsg->xDataLen = 5u;

        ret = Flash_WriteFlashAppInfo();
        if(true == ret)
        {
            ret = UDS_DoCheckProgrammingDependency();
        }

        if(true == ret)
        {
            m_pstPDUMsg->aDataBuf[4u] = 0u;
        }
        else
        {
            m_pstPDUMsg->aDataBuf[4u] = 1u;
            UDS_DebugPrintf("%s: Write APP info or check dependency failed!\n", 
                            __func__);
        }
    }
    else if(true == UDS_IsGetVersion(m_pstPDUMsg))
    {
        //3.4 获取版本信息
        m_pstPDUMsg->aDataBuf[0u] = i_pstUDSServiceInfo->serNum + 0x40u;
        m_pstPDUMsg->xDataLen = 4u;

        offset = m_pstPDUMsg->xDataLen;
        m_pstPDUMsg->aDataBuf[offset] = sizeof(aSWVersion);
        offset += 1u;
        
        fsl_memcpy(&m_pstPDUMsg->aDataBuf[offset], aSWVersion, sizeof(aSWVersion));
        offset += sizeof(aSWVersion);

        m_pstPDUMsg->aDataBuf[offset] = sizeof(aHWVersion);
        offset += 1u;
        
        fsl_memcpy(&m_pstPDUMsg->aDataBuf[offset], aHWVersion, sizeof(aHWVersion));
        offset += sizeof(aHWVersion);

        m_pstPDUMsg->xDataLen = offset;
    }
    else
    {
        //4. 例行控制ID不支持
        UDS_SetNegativeErroCode(i_pstUDSServiceInfo->serNum, 
                                SFNS, 
                                m_pstPDUMsg);
    }
}

/**
 * @brief ECU复位服务
 * @param[in,out] i_pstUDSServiceInfo 服务信息指针
 * @param[in,out] m_pstPDUMsg PDU消息指针
 */
static void UDS_ResetECU(struct UDSServiceInfo *i_pstUDSServiceInfo,
                         tUdsAppMsgInfo *m_pstPDUMsg)
{
    //1. 参数安全检查
    ASSERT(NULL_PTR == m_pstPDUMsg);
    ASSERT(NULL_PTR == i_pstUDSServiceInfo);

    //2. 擦除RAM中的Flash驱动
    Flash_EraseFlashDriverInRAM();

    //3. 设置下载成功标志
    Boot_SetDownloadAppSuccessful();

    //4. 设置复位回调
    m_pstPDUMsg->pfUDSTxMsgServiceCallBack = &UDS_DoResetMCU;

    //5. 请求客户端等待
    UDS_SetNegativeErroCode(i_pstUDSServiceInfo->serNum, 
                            RCRRP, 
                            m_pstPDUMsg);
}

/**
 * @brief 测试仪在线服务
 * @param[in,out] i_pstUDSServiceInfo 服务信息指针
 * @param[in,out] m_pstPDUMsg PDU消息指针
 */
static void UDS_TesterPresent(struct UDSServiceInfo *i_pstUDSServiceInfo,
                              tUdsAppMsgInfo *m_pstPDUMsg)
{
    uint8_t requestSubfunction = 0u;

    //1. 参数安全检查
    ASSERT(NULL_PTR == m_pstPDUMsg);
    ASSERT(NULL_PTR == i_pstUDSServiceInfo);

    //2. 获取请求子功能
    requestSubfunction = m_pstPDUMsg->aDataBuf[1u];

    //3. 根据子功能处理
    switch(requestSubfunction)
    {
        case 0x00u :
            m_pstPDUMsg->aDataBuf[0u] = i_pstUDSServiceInfo->serNum + 0x40u;
            m_pstPDUMsg->aDataBuf[1u] = requestSubfunction;
            m_pstPDUMsg->xDataLen = 2u;
            break;

        case 0x80u :
            m_pstPDUMsg->xDataLen = 0u;
            break;

        default :
            UDS_SetNegativeErroCode(i_pstUDSServiceInfo->serNum, 
                                    SFNS, 
                                    m_pstPDUMsg);
            break;
    }
}
