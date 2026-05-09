/*
 * fls_app.c
 *
 *  Created on: 2026年4月24日
 *      Author: redmiX
 */

//******************************** Includes *********************************//
#include "fls_app.h"
#include "crc_hal.h"
#include "uds_app_cfg.h"
//******************************** Includes *********************************//
//---------------------------------------------------------------------------//
//******************************** Defines **********************************//
/** @brief 最大数据项数量 */
#define MAX_DATA_ITEM (16u)

/** @brief 最大数据缓冲区长度 */
#define MAX_DATA_BUF_LEN (128u)

/* 若未定义 MAX_ONCE_CHECKSUM_SIZE，提供默认值 */
#ifndef MAX_ONCE_CHECKSUM_SIZE
/** @brief 单次校验的最大字节数 */
#define MAX_ONCE_CHECKSUM_SIZE (100000u)
#endif
//******************************** Defines **********************************//
//---------------------------------------------------------------------------//
//******************************** Typedefs *********************************//
/**
 * @brief Flash 擦除步骤枚举
 */
typedef enum
{
    START_ERASE_FLASH,     ///< 开始擦除
    DO_ERASING_FLASH,      ///< 正在擦除
    END_ERASE_FLASH        ///< 擦除结束
} tEraseFlashStep;

/**
 * @brief 校验和步骤枚举
 */
typedef enum
{
    START_CHECKSUM = 0u,   ///< 开始校验
    DO_CHECKING_CHECKSUM,  ///< 正在校验
    END_CHECKSUM,          ///< 校验结束
} tChecksumStep;

/**
 * @brief Flash 数据信息结构体
 */
typedef struct
{
    uint32_t startAddr;   ///< 起始地址
    uint32_t dataLen;     ///< 数据长度
} tFlashDataInfo;

/**
 * @brief Flash 数据校验信息结构体
 */
typedef struct
{
    uint8_t numberOfItem;                            ///< 数据项数目
    tFlashDataInfo astFlashDataItem[MAX_DATA_ITEM];  ///< 数据项数组
    tCrc xReceivedCrc;                               ///< 接收到的 CRC
} tFlashDataCheckInfo;

/**
 * @brief 应用 Flash 状态结构体
 */
typedef struct
{
    uint8_t isFlashProgramSuccessfull;   ///< 编程是否成功
    uint8_t isFlashErasedSuccessfull;    ///< 擦除是否成功
    uint8_t isFlashStructValid;          ///< 结构数据是否有效
    uint8_t appCnt;                      ///< 应用计数器
    uint8_t aFingerPrint[FL_FINGER_PRINT_LENGTH]; ///< 指纹缓冲区
    uint32_t appStartAddrLen;            ///< 复位向量长度
    uint32_t appStartAddr;               ///< 应用起始地址（复位向量）
    uint32_t crc;                        ///< 结构体自身 CRC
} tAppFlashStatus;

/**
 * @brief Flash 下载状态结构体
 */
typedef struct
{
    uint8_t isFingerPrintWritten;                  ///< 指纹是否已写入
    uint8_t isFlashDrvDownloaded;                  ///< Flash 驱动是否已下载
    uint8_t errorCode;                             ///< 活动作业错误码
    uint8_t erasedAPPFlag;                         ///< 擦除的应用类型标志
    uint8_t requestActiveJobUDSSerID;              ///< 请求活动作业的 UDS 服务 ID
    uint8_t aProgramDataBuff[MAX_FLASH_DATA_LEN];  ///< 编程数据缓冲区
    uint32_t startAddr;                            ///< 当前处理起始地址
    uint32_t length;                               ///< 当前处理长度
    uint32_t receivedDataStartAddr;                ///< 接收数据起始地址
    uint32_t receivedDataLength;                   ///< 接收数据长度
    uint32_t receivedCRC;                          ///< 接收到的 CRC 值
    uint32_t calculateCRCValue;                    ///< 计算出的 CRC 值
    uint32_t receiveProgramDataLength;             ///< 已接收的编程数据长度
    tFlDownloadStep eDownloadStep;                 ///< 下载步骤
    tFlashJobModle eActiveJob;                     ///< 当前活动作业
    tFlashJobModle eInterruptedJob;                ///< 被中断的作业
    tpfResponse pfActiveJobFinshedCallBack;        ///< 活动作业完成回调
    tpfReuestMoreTime pfRequestMoreTime;           ///< 请求更多时间回调
    tAppFlashStatus *pstAppFlashStatus;            ///< 指向应用 Flash 状态
    flash_operate_t stFlashOperateAPI;             ///< Flash 操作 API
} tFlsDownloadStateType;
//******************************** Typedefs *********************************//
//---------------------------------------------------------------------------//
//******************************** Macros ***********************************//
//===========================================================================
//======================= Flash 驱动下载状态宏 ==============================
//===========================================================================

/** @brief 判断 Flash 驱动是否已加载到 SRAM */
#define Flash_IsFlashDriverDownload()           \
(gs_stFlashDownloadInfo.isFlashDrvDownloaded)

/** @brief 标记 Flash 驱动已成功下载到 SRAM */
#define Flash_SetFlashDriverDowload()           \
(gs_stFlashDownloadInfo.isFlashDrvDownloaded = true)

/** @brief 标记 Flash 驱动未下载 / 已卸载 */
#define Flash_SetFlashDriverNotDonwload()       \
(gs_stFlashDownloadInfo.isFlashDrvDownloaded = false)

//===========================================================================
//======================= Flash 擦除步骤状态宏 =============================
//===========================================================================

/** @brief 获取当前 Flash 擦除状态机步骤 */
#define Flash_GetCurEraseFlashStep()            \
(gs_eEraseFlashStep)

/** @brief 设置 Flash 擦除状态机当前步骤 */
#define Flash_SetEraseFlashStep(eEraseStep)     \
do{                                             \
    gs_eEraseFlashStep = (eEraseStep);          \
}while(0u)

//===========================================================================
//======================= 请求更多时间状态宏 ===============================
//===========================================================================

/** @brief 请求更多时间 - 成功 */
#define REQ_TIME_SUCCESSFUL                (1u)

/** @brief 请求更多时间 - 失败 */
#define REQ_TIME_FAILED                    (2u)

/** @brief 清除请求时间状态（恢复为未使用） */
#define Flash_ClearRequestTimeStauts()            \
do{gs_reqTimeStatus = 0xFFu;}while(0u)

/** @brief 设置请求时间结果状态 */
#define Flash_SetRequestMoreTimeStatus(status)    \
do{gs_reqTimeStatus = status;}while(0u)

/** @brief 判断请求时间是否成功 */
#define Flash_IsReqestTimeSuccessfull()           \
((1u == gs_reqTimeStatus) ? true : false)

/** @brief 判断请求时间是否失败 */
#define Flash_IsRequestTimeFailed()               \
(((2u == gs_reqTimeStatus)) ? true : false)

//===========================================================================
//======================= APP 擦除 / 编程 / 结构状态宏 =====================
//===========================================================================

/** @brief 设置 Flash 擦除操作结果状态 */
#define Flash_SetFlashEreaseStatus(bIsFlashEraseSuccessful)                   \
do{                                                                           \
    gs_stAppFlashStatus.isFlashErasedSuccessfull = bIsFlashEraseSuccessful;   \
}while(0u)

/** @brief 设置 Flash 编程操作结果状态 */
#define Flash_SetFlashProgramStatus(bIsFlashProgramSuccessful)                \
do{                                                                           \
    gs_stAppFlashStatus.isFlashProgramSuccessfull = bIsFlashProgramSuccessful;\
}while(0u)

/** @brief 设置 APP 状态结构体有效性标志 */
#define Flash_SetFlashStructStatus(bIsAppFlashStructValid)                    \
do{                                                                           \
    gs_stAppFlashStatus.isFlashStructValid = bIsAppFlashStructValid;          \
}while(0u)

/** @brief 一次性配置擦除、编程、结构有效状态 */
#define Flash_SetAPPStatus(bIsFlashEraseSuccessful, bIsFlashProgramSuccessful, bIsAppFlashStructValid)\
do{                                                                           \
    Flash_SetFlashEreaseStatus(bIsFlashEraseSuccessful);                      \
    Flash_SetFlashProgramStatus(bIsFlashProgramSuccessful);                   \
    Flash_SetFlashStructStatus(bIsAppFlashStructValid);                       \
}while(0u)

/** @brief 获取 Flash 擦除是否成功 */
#define Flash_IsFlashEraseSuccessful()                                        \
(gs_stAppFlashStatus.isFlashErasedSuccessfull)

/** @brief 获取 Flash 编程是否成功 */
#define Flash_IsFlashProgramSuccessful()                                      \
(gs_stAppFlashStatus.isFlashProgramSuccessfull)

/** @brief 获取 APP 状态结构体是否有效 */
#define Flash_IsFlashStructValid()                                            \
(gs_stAppFlashStatus.isFlashStructValid)

//===========================================================================
//======================= APP 状态 CRC 校验宏 ==============================
//===========================================================================

/** @brief 比较当前计算的 CRC 与存储的 CRC 是否一致 */
#define Flash_IsFlashAppCrcEqualStorage(xCrc)              \
((gs_stAppFlashStatus.crc == xCrc) ? true : false)

/** @brief 计算 APP 状态结构体的 CRC 值 */
#define Flash_CreateAppStatusCrc(o_pCrc) do{               \
CRC_HAL_CalculateCRCOnce((uint8_t *)&gs_stAppFlashStatus, sizeof(gs_stAppFlashStatus) - 4u, o_pCrc);\
}while(0u)

/** @brief 保存计算好的 CRC 到状态结构体 */
#define Flash_SaveAppStatusCrc(xCrc)                       \
do{                                                        \
    gs_stAppFlashStatus.crc = xCrc;                        \
}while(0u)

/** @brief 自动计算并保存 APP 状态结构体 CRC */
#define Flash_CreateAndSaveAppStatusCrc(o_pCrc)            \
do{                                                        \
    Flash_CreateAppStatusCrc(o_pCrc);                      \
    Flash_SaveAppStatusCrc(*o_pCrc);                       \
}while(0u)

/** @brief 获取 APP 状态结构体指针 */
#define Flash_GetAppStatusPtr() (&gs_stAppFlashStatus)

//===========================================================================
//======================= APP 复位向量地址管理宏 ===========================
//===========================================================================

/** @brief 保存 APP 复位向量地址与长度 */
#define Flash_SaveAppResetHandlerAddr(resetHandlerAddr, resetHnadlerAddrLen)\
do{                                                                         \
    gs_stAppFlashStatus.appStartAddr = resetHandlerAddr;                    \
    gs_stAppFlashStatus.appStartAddrLen = resetHnadlerAddrLen;              \
}while(0u)
//******************************** Macros ***********************************//
//---------------------------------------------------------------------------//
//******************************** 函数声明   *********************************//
static uint8_t Flash_Erase(bool * o_pbIsOperateFinsh);
static uint8_t Flash_Write(bool * o_pbIsOperateFinsh);
static uint8_t Flash_Checksum(bool * o_pbIsOperateFinsh);
static bool Flash_DoChecksum(bool *o_pbIsOperateFinsh);
static bool Flash_IsReceivedCRCValid(void);
static void Flash_SaveCalculateCRCValue(const uint32_t i_CRCValue);
static uint8_t Flash_SavedFlashData(const uint8_t *i_pDataBuf, 
                                    const uint8_t i_dataLen);
static void Flash_ReadNewestAppInfoFromFlash(void);
static void Flash_RestoreOperateFlashActiveJob(const tFlashJobModle i_activeJob);
static void Flash_RegInterruptedJob(const tFlashJobModle i_activeJob);
static void Flash_RestoreInterruptedJob(void);
static bool Flash_IsFlashDriverSoftwareData(void);
static bool Flash_SaveAppInfoData(const uint32_t i_appInfoDataStartAddr);
static void Flash_SetAPPTypeErased(const tAPPType i_erasedAPPType);
static void Flash_ClearAPPTypeErased(const tAPPType i_erasedAPPType);
#ifdef EN_SUPPORT_APP_B
static tAPPType Flash_DoCheckNewestAPPCnt(const tAppFlashStatus * i_pAppAInfo, 
                                          const tAppFlashStatus *i_pAppBInfo);
static tAPPType Flash_DoCheckNewestAPPInfo(const tAppFlashStatus * i_pAppAInfo, 
                                           const tAppFlashStatus *i_pAppBInfo);
#endif
static void RequetMoreTimeSuccessfulFromHost(uint8_t i_txMsgStatus);
//******************************** 函数声明   *********************************//
//---------------------------------------------------------------------------//
//******************************** Variables ********************************//
/** @brief Flash 下载信息全局变量 */
static tFlsDownloadStateType gs_stFlashDownloadInfo;

/** @brief Flash 擦除步骤状态 */
static tEraseFlashStep gs_eEraseFlashStep = START_ERASE_FLASH;

/** @brief 校验和步骤状态 */
static tChecksumStep gs_eChecksumStep = START_CHECKSUM;

/** @brief 请求时间状态，0xFF 表示未使用 */
static uint8_t gs_reqTimeStatus = 0xFFu;

/** @brief 应用 Flash 状态 */
static tAppFlashStatus gs_stAppFlashStatus;
//******************************** Variables ********************************//
//---------------------------------------------------------------------------//
//******************************** Functions ********************************//

/**
 * @brief Flash 应用模块初始化
 * @return 无
 * @note 与 Flash_InitDowloadInfo 功能基本一致，额外确保擦除驱动和状态重置
 */
void FLASH_APP_Init(void)
{
    //1. 清除指纹已写标志
    gs_stFlashDownloadInfo.isFingerPrintWritten = false;

    //2. 擦除 RAM 中的 Flash 驱动，并清除驱动下载标志
    Flash_EraseFlashDriverInRAM();
    Flash_SetFlashDriverNotDonwload();

    //3. 重置下载步骤
    Flash_SetNextDownloadStep(FL_REQUEST_STEP);

    //4. 活动作业置为空闲
    Flash_SetOperateFlashActiveJob(FLASH_IDLE, NULL_PTR, 
        INVALID_UDS_SERVICES_ID, NULL_PTR);

    //5. 绑定状态指针并初始化内存
    gs_stFlashDownloadInfo.pstAppFlashStatus = &gs_stAppFlashStatus;
    fsl_memset(&gs_stFlashDownloadInfo.stFlashOperateAPI, 0x0u, 
        sizeof(flash_operate_t));
    fsl_memset(&gs_stAppFlashStatus, 0xFFu, sizeof(tAppFlashStatus));
}

/**
 * @brief 初始化 Flash 下载信息
 * @return 无
 * @note 清除指纹标志、擦除 RAM 中的 Flash 驱动、设置下载步骤为请求步骤、
 *       活动作业置为空闲，并将应用 Flash 状态初始化
 */
void Flash_InitDowloadInfo(void)
{
    //1. 清除指纹已写标志
    gs_stFlashDownloadInfo.isFingerPrintWritten = false;

    //2. 擦除 RAM 中的 Flash 驱动，并清除驱动下载标志
    if(true == Flash_IsFlashDriverDownload())
    {
        Flash_EraseFlashDriverInRAM();
        Flash_SetFlashDriverNotDonwload();
    }

    //3. 重置下载步骤
    Flash_SetNextDownloadStep(FL_REQUEST_STEP);

    //4. 活动作业置为空闲
    Flash_SetOperateFlashActiveJob(FLASH_IDLE, NULL_PTR, 
        INVALID_UDS_SERVICES_ID, NULL_PTR);

    //5. 绑定状态指针并初始化内存
    gs_stFlashDownloadInfo.pstAppFlashStatus = &gs_stAppFlashStatus;
    fsl_memset(&gs_stFlashDownloadInfo.stFlashOperateAPI, 0x0u, 
        sizeof(flash_operate_t));
    fsl_memset(&gs_stAppFlashStatus, 0xFFu, sizeof(tAppFlashStatus));
}

/**
 * @brief Flash 操作主状态机（周期性调用）
 * @return 无
 * @note 根据当前活动作业执行对应操作，并在操作完成后调用回调、处理错误
 */
void Flash_OperateMainFunction(void)
{
    tFlashJobModle currentFlashJob = FLASH_IDLE;
    bool bIsOperateFinshed = false;

    //1. 获取当前活动作业
    currentFlashJob = Flash_GetOperateFlashActiveJob();

    //2. 根据作业类型分发处理
    switch(currentFlashJob)
    {
        case FLASH_ERASING:
            //2.1 执行擦除操作，操作未完成
            bIsOperateFinshed = false;
            gs_stFlashDownloadInfo.errorCode = Flash_Erase(&bIsOperateFinshed);
            break;

        case FLASH_PROGRAMMING:
            //2.2 执行编程操作，单次调用视为可完成
            bIsOperateFinshed = true;
            gs_stFlashDownloadInfo.errorCode = Flash_Write(&bIsOperateFinshed);
            break;

        case FLASH_CHECKING:
            //2.3 执行校验操作，单次调用视为可完成
            bIsOperateFinshed = true;
            gs_stFlashDownloadInfo.errorCode = Flash_Checksum(&bIsOperateFinshed);
            break;
        case FLASH_WAITTING:
            //2.4 等待模式：处理请求时间结果
            if(true == Flash_IsReqestTimeSuccessfull())
            {
                //2.4.1 请求时间成功，恢复被中断的作业
                Flash_ClearRequestTimeStauts();
                Flash_RestoreInterruptedJob();
            }
            else if(true == Flash_IsRequestTimeFailed())
            {
                //2.4.2 请求时间失败，重置擦除步骤并重新初始化下载
                Flash_ClearRequestTimeStauts();
                Flash_SetEraseFlashStep(START_ERASE_FLASH);
                Flash_InitDowloadInfo();
                Flash_SetOperateFlashActiveJob(FLASH_IDLE, NULL_PTR, INVALID_UDS_SERVICES_ID, NULL_PTR);
            }
            else
            {
                /* 等待中，无操作 */
            }
            break;
        default:
            break;
    }

    //3. 操作完成后的统一处理
    if(TRUE == bIsOperateFinshed)
    {
        //3.1 调用作业完成回调（如果注册且作业非空闲）
        if((NULL_PTR != gs_stFlashDownloadInfo.pfActiveJobFinshedCallBack) && 
           (FLASH_IDLE != currentFlashJob))
        {
            (gs_stFlashDownloadInfo.pfActiveJobFinshedCallBack)(gs_stFlashDownloadInfo.errorCode);
            gs_stFlashDownloadInfo.pfActiveJobFinshedCallBack = NULL_PTR;
        }

        //3.2 若操作失败且属于擦除/编程/校验，则重新初始化下载状态
        if ((gs_stFlashDownloadInfo.errorCode != TRUE) &&
            ((FLASH_ERASING == currentFlashJob)        ||
             (FLASH_PROGRAMMING == currentFlashJob)    ||
             (FLASH_CHECKING == currentFlashJob)))
        {
            Flash_InitDowloadInfo();
        }

        //3.3 将活动作业置为空闲
        Flash_SetOperateFlashActiveJob(FLASH_IDLE, NULL_PTR, INVALID_UDS_SERVICES_ID, NULL_PTR);
    }
}

/**
 * @brief Flash 编程区域（UDS 0x36 服务调用）
 * @param i_addr 编程起始地址
 * @param i_pDataBuf 数据缓冲区
 * @param i_dataLen 数据长度
 * @return TRUE 成功（或已启动后台作业），FALSE 失败
 */
uint8_t Flash_ProgramRegion(const uint32_t i_addr,
                            const uint8_t *i_pDataBuf,
                            const uint32_t i_dataLen)
{
    uint8_t dataLen = (uint8_t)i_dataLen;
    uint8_t ret = true;

    if(NULL == i_pDataBuf)
    {
        return false;
    }

    //1. 检查当前下载步骤是否为数据传输步骤
    if(FL_TRANSFER_STEP != Flash_GetCurDownloadStep())
    {
        ret = false;
    }

    //2. 保存下载数据
    if(true != Flash_SavedFlashData(i_pDataBuf, dataLen))
    {
        ret = false;
    }

    if(true == ret)
    {
        // ==============================================
        // 核心逻辑：
        // 【驱动未下载】 OR 【是驱动数据】
        // → 不启动 Flash 编程作业（避免调用 NULL 指针崩溃）
        // → 仅在是驱动数据时，直接拷贝到 RAM
        // → 无论如何都将作业置为 IDLE（表示本次 0x36 处理完成）
        // ==============================================
        if ((false == Flash_IsFlashDriverDownload()) ||
            (true  == Flash_IsFlashDriverSoftwareData()))
        {
            // 仅当数据是驱动时，才直接拷贝到目标 RAM 地址
            if (true == Flash_IsFlashDriverSoftwareData())
            {
                fsl_memcpy((void *)i_addr, (void *)i_pDataBuf, dataLen);
            }

            // 不启动烧录作业，标记为空闲（本次 0x36 处理结束）
            Flash_SetOperateFlashActiveJob(FLASH_IDLE, NULL_PTR, 
                INVALID_UDS_SERVICES_ID, NULL_PTR);
        }
        else
        {
            //4. 启动 Flash 编程后台作业
            Flash_SetOperateFlashActiveJob(FLASH_PROGRAMMING, NULL_PTR, 
                INVALID_UDS_SERVICES_ID, NULL_PTR);
            gs_stFlashDownloadInfo.errorCode = true;
        }
    }

    //5. 若失败，重新初始化下载状态
    if(true != ret)
    {
        Flash_InitDowloadInfo();
    }

    return ret;
}

/**
 * @brief 判断从 Flash 读取的应用信息是否有效
 * @return TRUE 有效，FALSE 无效
 */
uint8_t Flash_IsReadAppInfoFromFlashValid(void)
{
    tCrc xCrc = 0u;
    Flash_ReadNewestAppInfoFromFlash();
    Flash_CreateAppStatusCrc(&xCrc);
    return Flash_IsFlashAppCrcEqualStorage(xCrc);
}

/**
 * @brief 判断 Flash 中的应用是否有效
 * @return TRUE 有效，FALSE 无效
 */
uint8_t Flash_IsAppInFlashValid(void)
{
    if(((true == Flash_IsFlashProgramSuccessful()) &&
        (true == Flash_IsFlashEraseSuccessful()))  &&
        (true == Flash_IsFlashStructValid()))
    {
        return true;
    }
    return false;   
}

/**
 * @brief 保存接收到的校验和 CRC
 * @param i_receivedCrc 接收到的 CRC 值
 */
void Flash_SavedReceivedCheckSumCrc(uint32_t i_receivedCrc)
{
    gs_stFlashDownloadInfo.receivedCRC = (tCrc)i_receivedCrc;
}

/**
 * @brief 擦除 RAM 中的 Flash 驱动
 */
void Flash_EraseFlashDriverInRAM(void)
{
    uint32_t flashDriverStartAddr = 0u;
    uint32_t flashDriverEndAddr = 0u;
    bool ret = false;

    ret = FLASH_HAL_GetFlashDriverInfo(&flashDriverStartAddr, &flashDriverEndAddr);

    if(true == ret)
    {
        fsl_memset((void *)flashDriverStartAddr, 0x0u, flashDriverEndAddr - flashDriverStartAddr);
    }
}

/**
 * @brief 设置下一步下载步骤
 * @param i_donwloadStep 目标下载步骤
 */
void Flash_SetNextDownloadStep(const tFlDownloadStep i_donwloadStep)
{
    gs_stFlashDownloadInfo.eDownloadStep = i_donwloadStep;
}

/**
 * @brief 获取当前下载步骤
 * @return 当前下载步骤
 */
tFlDownloadStep Flash_GetCurDownloadStep(void)
{
    return gs_stFlashDownloadInfo.eDownloadStep;
}

/**
 * @brief 判断当前下载步骤是否与给定步骤相等
 * @param i_donwloadStep 待比较的步骤
 * @return TRUE 相等，FALSE 不等
 */
bool Flash_IsEqualDonwloadStep(const tFlDownloadStep i_donwloadStep)
{
    bool ret = false;
    if(i_donwloadStep == Flash_GetCurDownloadStep())
    {
        ret = true;
    }
    return ret;
}

/**
 * @brief 保存下载数据信息（UDS 请求下载服务调用）
 * @param i_dataStartAddr 数据起始地址
 * @param i_dataLen 数据长度
 */
void Flash_SaveDownloadDataInfo(const uint32_t i_dataStartAddr, 
                                const uint32_t i_dataLen)
{
    //1. 保存编程地址和长度
    gs_stFlashDownloadInfo.startAddr = i_dataStartAddr;
    gs_stFlashDownloadInfo.length = i_dataLen;

    //2. 同步更新 CRC 计算所需的信息
    gs_stFlashDownloadInfo.receivedDataStartAddr = i_dataStartAddr;
    gs_stFlashDownloadInfo.receivedDataLength = i_dataLen;
}

/**
 * @brief 设置当前 Flash 活动作业及相关回调
 * @param i_activeJob 活动作业类型
 * @param i_pfActiveFinshedCallBack 作业完成回调
 * @param i_requestUDSSerID 触发作业的 UDS 服务 ID
 * @param i_pfRequestMoreTimeCallback 请求更多时间回调
 */
void Flash_SetOperateFlashActiveJob(const tFlashJobModle i_activeJob,
                                    const tpfResponse i_pfActiveFinshedCallBack,
                                    const uint8_t i_requestUDSSerID,
                                    const tpfReuestMoreTime i_pfRequestMoreTimeCallback)
{
    gs_stFlashDownloadInfo.eActiveJob = i_activeJob;
    gs_stFlashDownloadInfo.requestActiveJobUDSSerID = i_requestUDSSerID;
    gs_stFlashDownloadInfo.pfRequestMoreTime = i_pfRequestMoreTimeCallback;
    gs_stFlashDownloadInfo.pfActiveJobFinshedCallBack = i_pfActiveFinshedCallBack;
}

/**
 * @brief 获取当前活动作业
 * @return 当前活动作业
 */
tFlashJobModle Flash_GetOperateFlashActiveJob(void)
{
    return gs_stFlashDownloadInfo.eActiveJob;
}

/**
 * @brief 注册 Flash 作业完成回调
 * @param i_pfDoResponse 回调函数
 */
void Flash_RegisterJobCallback(tpfResponse i_pfDoResponse)
{
    gs_stFlashDownloadInfo.pfActiveJobFinshedCallBack = i_pfDoResponse;
}

/**
 * @brief 保存指纹信息
 * @param i_pPrintfigner 指纹数据缓冲区
 * @param i_printfinerLen 指纹数据长度
 */
void Flash_SavePrintfigner(const uint8_t *i_pPrintfigner, 
                           const uint8_t i_printfinerLen)
{
    uint8_t printfignerLen = 0u;
    tCrc crc = 0u;

    if(NULL == i_pPrintfigner)
    {
        return;
    }

    if(i_printfinerLen > FL_FINGER_PRINT_LENGTH)
    {
        printfignerLen = FL_FINGER_PRINT_LENGTH;
    }
    else
    {
        printfignerLen = (uint8_t)i_printfinerLen;
    }

    fsl_memcpy((void *)gs_stFlashDownloadInfo.pstAppFlashStatus->aFingerPrint, (const void *)i_pPrintfigner, printfignerLen);
    Flash_CreateAndSaveAppStatusCrc(&crc);
}

/**
 * @brief 将应用状态写入 Flash（Bootloader 最后一步调用）
 * @return TRUE 成功，FALSE 失败
 * @note 计算新的 CRC、更新应用计数器、写入复位向量等
 */
uint8_t Flash_WriteFlashAppInfo(void)
{
    // 函数执行结果标志，默认初始化失败
    uint8_t result = false;
    // 旧应用分区类型（APP_A_TYPE/APP_B_TYPE）
    tAPPType oldAppType = APP_A_TYPE;
    // 旧应用信息存储的Flash起始地址
    uint32_t appInfoStartAddr = 0u;
    // 旧应用信息数据长度
    uint32_t appInfoLen = 0u;
    // 应用状态数据的CRC校验值
    uint32_t crc = 0u;
    // 指向当前应用状态结构体的指针（待写入Flash的数据）
    tAppFlashStatus *pAppStatusPtr = NULL_PTR;

    // 最新有效应用的分区类型
    tAPPType newestAPPType = APP_A_TYPE;
    // 最新应用信息存储的Flash起始地址
    uint32_t newestAPPInfoStartAddr = 0u;
    // 最新应用信息数据长度
    uint32_t newestAPPInfoLen = 0u;
    // 指向最新应用状态结构体的指针
    tAppFlashStatus *pstNewestAPPFlashStatus = NULL_PTR;
    // 复位处理函数（复位向量）的物理地址
    uint32_t resetHandleAddr = 0u;

    // 是否使能写入复位处理函数的配置标志
    bool bIsEnableWriteResetHandle = false;
    // 复位处理函数相对于应用信息区的偏移地址
    uint32_t resetHandleOffset = 0u;
    // 复位处理函数的数据长度
    uint32_t resetHandleLength = 0u;

    //1. 初始计算应用状态CRC校验值
    Flash_CreateAndSaveAppStatusCrc(&crc);

    //2. 获取新旧应用分区类型
    //2.1 获取旧应用分区类型
    oldAppType = Flash_GetOldAPPType();
    //2.2 获取最新有效应用分区类型
    newestAPPType = Flash_GetNewestAPPType();

    //3. 获取旧应用信息的Flash存储参数
    //3.1 调用硬件抽象层接口，获取旧应用的Flash起始地址和数据长度
    result = FLASH_HAL_GetAPPInfo(oldAppType, &appInfoStartAddr, &appInfoLen);
    //3.2 获取应用信息成功，执行后续核心逻辑
    if(true == result)
    {
        //4. 初始化核心指针与复位句柄配置
        //4.1 获取本地应用状态结构体指针
        pAppStatusPtr = Flash_GetAppStatusPtr();
        //4.2 获取复位句柄配置参数：使能标志、偏移地址、数据长度
        FLASH_HAL_GetRestHanlderInfo(&bIsEnableWriteResetHandle, &resetHandleOffset, &resetHandleLength);

        //5. 更新最新应用的启动计数器
        //5.1 获取最新有效应用的Flash存储参数
        if(true == FLASH_HAL_GetAPPInfo(newestAPPType, &newestAPPInfoStartAddr, &newestAPPInfoLen))
        {
            //5.2 将地址映射为最新应用状态结构体指针
            pstNewestAPPFlashStatus = (tAppFlashStatus *)newestAPPInfoStartAddr;
            //5.3 应用计数器自增，用于记录启动次数
            pAppStatusPtr->appCnt = pstNewestAPPFlashStatus->appCnt + 1u;
            //5.4 计数器达到最大值(0xFF)，循环归零
            if(0xFFu == pAppStatusPtr->appCnt)
            {
                pAppStatusPtr->appCnt = 0u;
            }

            //6. 计算并保存复位句柄物理地址
            //6.1 根据宏定义，计算复位句柄的实际物理地址
#ifdef EN_APP_INFO_DATA_IN_NONE_FLASH
            resetHandleAddr = resetHandleOffset;
#else
            resetHandleAddr = appInfoStartAddr + resetHandleOffset;
#endif
            //6.2 保存复位句柄地址和长度
            Flash_SaveAppResetHandlerAddr(*((uint32_t*)resetHandleAddr), resetHandleLength);

            //6.3 调试打印：输出应用类型和复位地址
            FLS_DebugPrintf("APP type =%X, APP address=0x%X\n", oldAppType, *((uint32_t*)resetHandleAddr));

            //7. 重新计算CRC校验值
            //7.1 重置CRC初始值
            crc = 0u;
            //7.2 重新计算并保存更新后的应用状态CRC
            Flash_CreateAndSaveAppStatusCrc(&crc);
        }

        //8. 将应用状态数据写入Flash
        //8.1 校验应用状态指针有效性
        if(NULL_PTR != pAppStatusPtr)
        {
            //8.2 根据宏定义选择Flash写入接口
#ifdef EN_APP_INFO_DATA_IN_NONE_FLASH
            //8.3 调用标准HAL接口写入应用状态数据
            result = FLASH_HAL_WriteAPPInfoData(appInfoStartAddr,
                                                (uint8 *)pAppStatusPtr,
                                                sizeof(tAppFlashStatus));
#else
            //8.4 调用自定义Flash操作接口写入数据
            if(NULL_PTR != gs_stFlashDownloadInfo.stFlashOperateAPI.pf_program_data)
            {
                result = gs_stFlashDownloadInfo.stFlashOperateAPI.pf_program_data(appInfoStartAddr,
                                            (uint8_t *)pAppStatusPtr,
                                            sizeof(tAppFlashStatus));
            }
            //8.5 函数指针为空，写入失败
            else
            {
                result = false;
            }
#endif
        }
        //8.6 应用状态指针为空，直接标记写入失败
        else
        {
            result = false;
        }
    }

    //9. 返回最终写入结果
    return result;
}

/**
 * @brief 获取最新应用类型
 * @return 最新应用类型
 */
tAPPType Flash_GetNewestAPPType(void)
{
#ifdef EN_SUPPORT_APP_B
    uint32 appInfoStartAddr_A = 0u, appInfoBlockSize_A = 0u;
    uint32 appInfoStartAddr_B = 0u, appInfoBlockSize_B = 0u;
    tAPPType newestAPP = APP_A_TYPE;
    tAppFlashStatus appAInfo, appBInfo;

    FLASH_HAL_GetAPPInfo(APP_A_TYPE, &appInfoStartAddr_A, &appInfoBlockSize_A);
    FLASH_HAL_GetAPPInfo(APP_B_TYPE, &appInfoStartAddr_B, &appInfoBlockSize_B);

#ifdef EN_APP_INFO_DATA_IN_NONE_FLASH
    FLASH_HAL_ReadAPPInfoData(appInfoStartAddr_A, appInfoBlockSize_A, (uint8 *)&appAInfo);
    FLASH_HAL_ReadAPPInfoData(appInfoStartAddr_B, appInfoBlockSize_B, (uint8 *)&appBInfo);
#else
    appAInfo = *(tAppFlashStatus *)appInfoStartAddr_A;
    appBInfo = *(tAppFlashStatus *)appInfoStartAddr_B;
#endif

    newestAPP = Flash_DoCheckNewestAPPInfo(&appAInfo, &appBInfo);
    return newestAPP;
#else
    return APP_A_TYPE;
#endif
}

/**
 * @brief 获取旧应用类型（非最新即为旧）
 * @return 旧应用类型
 */
tAPPType Flash_GetOldAPPType(void)
{
#ifdef EN_SUPPORT_APP_B
    uint32 appInfoStartAddr_A = 0u, appInfoBlockSize_A = 0u;
    uint32 appInfoStartAddr_B = 0u, appInfoBlockSize_B = 0u;
    tAPPType oldAPP = APP_A_TYPE, newestAPP = APP_A_TYPE;
    tAppFlashStatus appAInfo, appBInfo;

    FLASH_HAL_GetAPPInfo(APP_A_TYPE, &appInfoStartAddr_A, &appInfoBlockSize_A);
    FLASH_HAL_GetAPPInfo(APP_B_TYPE, &appInfoStartAddr_B, &appInfoBlockSize_B);

#ifdef EN_APP_INFO_DATA_IN_NONE_FLASH
    FLASH_HAL_ReadAPPInfoData(appInfoStartAddr_A, appInfoBlockSize_A, (uint8 *)&appAInfo);
    FLASH_HAL_ReadAPPInfoData(appInfoStartAddr_B, appInfoBlockSize_B, (uint8 *)&appBInfo);
#else
    appAInfo = *(tAppFlashStatus *)appInfoStartAddr_A;
    appBInfo = *(tAppFlashStatus *)appInfoStartAddr_B;
#endif

    newestAPP = Flash_DoCheckNewestAPPInfo(&appAInfo, &appBInfo);
    if(APP_A_TYPE == newestAPP)       { oldAPP = APP_B_TYPE; }
    else if(APP_B_TYPE == newestAPP)  { oldAPP = APP_A_TYPE; }
    else                              { oldAPP = APP_A_TYPE; }

    return oldAPP;
#else
    return APP_A_TYPE;
#endif
}

/**
 * @brief 获取复位向量地址
 * @return 复位向量地址
 */
uint32_t Flash_GetResetHandlerAddr(void)
{
    return gs_stAppFlashStatus.appStartAddr;
}

/**
 * @brief 检查地址范围对指定应用类型是否有效
 * @param i_appType 应用类型
 * @param i_dataAddr 起始地址
 * @param i_dataLen 数据长度
 * @return TRUE 有效，FALSE 无效
 */
bool Flash_IsValidAddr(const tAPPType i_appType, 
                       const uint32_t i_dataAddr, 
                       const uint32_t i_dataLen)

{
    bool res = false;
    BlockInfo_t* pBlockInfo = NULL_PTR;
    uint32_t item = 0u, index = 0u;

    res = FLASH_HAL_GetFlashConfigInfo(i_appType, &pBlockInfo, &item);
    if(true == res)
    {
        while(index < item)
        {
            if((i_dataAddr >= pBlockInfo->xBlockStartLogicalAddr) &&
                (i_dataAddr <= pBlockInfo->xBlockEndLogicalAddr))
            {
                if(((i_dataAddr + i_dataLen) >= pBlockInfo->xBlockStartLogicalAddr) &&
                    ((i_dataAddr + i_dataLen) <= pBlockInfo->xBlockEndLogicalAddr))
                {
                    res = true;
                }
                else
                {
                    res = false;
                }
                break;
            }
            else
            {
                res = false;
            }
            index++;
        }
    }

    return res;
}

/**
 * @brief 判断给定地址范围是否属于 Flash 驱动数据
 * @param i_dataAddr 起始地址
 * @param i_dataLen 数据长度
 * @return TRUE 是，FALSE 不是
 */
bool Flash_IsFlashDriverData(const uint32_t i_dataAddr, const uint32_t i_dataLen)
{
    uint32_t flashDrvStartAddr = 0u, flashDrvEndAddr = 0u;
    bool res = false;

    res = FLASH_HAL_GetFlashDriverInfo(&flashDrvStartAddr, &flashDrvEndAddr);
    if(true == res)
    {
        if((i_dataAddr >= flashDrvStartAddr) && 
           ((i_dataAddr + i_dataLen) <= flashDrvEndAddr))
        {
            res = true;
        }
        else
        {
            res = false;
        }
    }

    return res;
}

/**
 * @brief 检查指定应用类型是否已擦除
 * @param i_erasedAPPType 应用类型
 * @return TRUE 已擦除，FALSE 未擦除
 */
bool Flash_IsAPPTypeErased(const tAPPType i_erasedAPPType)
{
    bool res = false;
    if((1u << i_erasedAPPType) & gs_stFlashDownloadInfo.erasedAPPFlag)
    {
        res = true;
    }
    return res;
}

/**
 * @brief 获取校验和步骤
 * @return 当前校验和步骤
 */
static tChecksumStep Flash_GetChecksumStep(void)
{
    return gs_eChecksumStep;
}

/**
 * @brief 设置校验和步骤
 * @param i_checksumStep 目标步骤
 */
static void Flash_SetChecksumStep(const tChecksumStep i_checksumStep)
{
    gs_eChecksumStep = (tChecksumStep)i_checksumStep;
}

/**
 * @brief 执行 Flash 擦除操作（状态机方式，可分步执行）
 * @param o_pbIsOperateFinsh [out] 输出是否完成本次擦除
 * @return TRUE 当前步骤未出错，FALSE 出错
 * @note 内部根据擦除步骤状态机切换，并支持大容量 Flash 分段擦除及请求更多时间
 */
static uint8_t Flash_Erase(bool * o_pbIsOperateFinsh)
{
    static uint8_t s_result = TRUE;
    uint32_t eraseFlashLen = 0u;
    tCrc xCountCrc = 0u;
    static tAPPType s_appType = APP_INVLID_TYPE;
    static BlockInfo_t * s_pAppFlashMemoryInfo = NULL_PTR;
    static uint32_t s_appFlashItem = 0u;
    uint32_t sectorNo = 0u;
    const uint32_t maxEraseSectors = UDS_GetUDSS3WatermarkTimerMs() / FLASH_HAL_GetEraseFlashASectorMaxTimeMs();
    uint32_t totalSectors = 0u;
    uint32_t canEraseMaxSectors = 0u;
    static uint32_t s_eraseSectorsCnt = 0u;
    uint32_t eraseFlashStartAddr = 0u;
    uint32_t eraseSectorNoTmp = 0u;

    ASSERT(NULL_PTR == o_pbIsOperateFinsh);

    //1. 检查 Flash 驱动是否已下载，否则直接失败
    if(TRUE != Flash_IsFlashDriverDownload())
    {
        return FALSE;
    }

    *o_pbIsOperateFinsh = FALSE;

    //2. 根据擦除步骤执行相应操作
    switch(Flash_GetCurEraseFlashStep())
    {
        case START_ERASE_FLASH:
            //2.1 初始化擦除参数，获取旧应用类型和 Flash 配置
            s_appType = Flash_GetOldAPPType();
            s_pAppFlashMemoryInfo = NULL_PTR;
            s_appFlashItem = 0u;
            s_eraseSectorsCnt = 0u;
            s_result = TRUE;

            if(TRUE == FLASH_HAL_GetFlashConfigInfo(s_appType, &s_pAppFlashMemoryInfo, &s_appFlashItem))
            {
                Flash_SetEraseFlashStep(DO_ERASING_FLASH);
            }
            break;

        case DO_ERASING_FLASH:
            //2.2 进行实际的扇区擦除
            totalSectors = FLASH_HAL_GetTotalSectors(s_appType);

            //2.2.1 总扇区数不超过单次最大可擦除数，一次性擦除所有块
            if(totalSectors <= maxEraseSectors)
            {
                while(s_appFlashItem)
                {
                    eraseFlashLen = s_pAppFlashMemoryInfo->xBlockEndLogicalAddr -
                                    s_pAppFlashMemoryInfo->xBlockStartLogicalAddr;
                    WATCHDOG_HAL_Fed();
                    sectorNo = FLASH_HAL_GetFlashLengthToSectors(s_pAppFlashMemoryInfo->xBlockStartLogicalAddr, eraseFlashLen);

                    if(NULL_PTR != gs_stFlashDownloadInfo.stFlashOperateAPI.pf_eraser_sector)
                    {
                        DisableAllInterrupts();
                        eraseSectorNoTmp = sectorNo;
                        eraseFlashStartAddr = s_pAppFlashMemoryInfo->xBlockStartLogicalAddr;
                        while(eraseSectorNoTmp)
                        {
                            WATCHDOG_HAL_Fed();
                            s_result = gs_stFlashDownloadInfo.stFlashOperateAPI.pf_eraser_sector(eraseFlashStartAddr, 1u);
                            eraseSectorNoTmp--;
                            if(TRUE != s_result) { break; }
                            eraseFlashStartAddr += FLASH_HAL_Get1SectorBytes();
                        }
                        EnableAllInterrupts();
                    }
                    else
                    {
                        s_result = FALSE;
                    }

                    if(TRUE != s_result) { break; }

                    s_eraseSectorsCnt += sectorNo;
                    s_appFlashItem--;
                    s_pAppFlashMemoryInfo++;
                }
            }
            else
            {
                //2.2.2 总扇区数过多，需分段擦除
                while((s_eraseSectorsCnt < totalSectors) && (0u != s_appFlashItem))
                {
                    WATCHDOG_HAL_Fed();
                    if(TRUE != FLASH_HAL_SectorNumberToFlashAddress(s_appType, s_eraseSectorsCnt, &eraseFlashStartAddr))
                    {
                        s_result = FALSE;
                        break;
                    }

                    if((eraseFlashStartAddr >= s_pAppFlashMemoryInfo->xBlockStartLogicalAddr) &&
                        (eraseFlashStartAddr < s_pAppFlashMemoryInfo->xBlockEndLogicalAddr))
                    {
                        eraseFlashLen = s_pAppFlashMemoryInfo->xBlockEndLogicalAddr - eraseFlashStartAddr;
                    }
                    else
                    {
                        s_result = FALSE;
                        break;
                    }

                    canEraseMaxSectors = maxEraseSectors - (s_eraseSectorsCnt % maxEraseSectors);
                    sectorNo = FLASH_HAL_GetFlashLengthToSectors(eraseFlashStartAddr, eraseFlashLen);
                    if(sectorNo > maxEraseSectors)
                    {
                        sectorNo = maxEraseSectors;
                        if(sectorNo > canEraseMaxSectors) { sectorNo = canEraseMaxSectors; }
                    }
                    else
                    {
                        if(sectorNo <= canEraseMaxSectors)
                        {
                            s_appFlashItem--;
                            s_pAppFlashMemoryInfo++;
                        }
                        else
                        {
                            sectorNo = canEraseMaxSectors;
                        }
                    }

                    if(NULL_PTR != gs_stFlashDownloadInfo.stFlashOperateAPI.pf_eraser_sector)
                    {
                        DisableAllInterrupts();
                        eraseSectorNoTmp = sectorNo;
                        while(eraseSectorNoTmp)
                        {
                            WATCHDOG_HAL_Fed();
                            s_result = gs_stFlashDownloadInfo.stFlashOperateAPI.pf_eraser_sector(eraseFlashStartAddr, 1u);
                            eraseSectorNoTmp--;
                            if(TRUE != s_result) { break; }
                            eraseFlashStartAddr += FLASH_HAL_Get1SectorBytes();
                        }
                        EnableAllInterrupts();
                    }
                    else
                    {
                        s_result = FALSE;
                    }

                    if(TRUE != s_result) { break; }

                    s_eraseSectorsCnt += sectorNo;

                    //2.2.3 擦完一轮并且还有剩余扇区，需要请求更多时间
                    if((0u == (s_eraseSectorsCnt % maxEraseSectors)) && (s_eraseSectorsCnt < totalSectors))
                    {
                        *o_pbIsOperateFinsh = FALSE;
                        break;
                    }
                }
            }

            //2.3 处理擦除结果
            if((FALSE == *o_pbIsOperateFinsh) && (TRUE == s_result) && (s_eraseSectorsCnt < totalSectors))
            {
                //2.3.1 未完成，暂存擦除作业并转为等待，请求更多时间
                Flash_RegInterruptedJob(FLASH_ERASING);
                Flash_RestoreOperateFlashActiveJob(FLASH_WAITTING);
                if(NULL_PTR != gs_stFlashDownloadInfo.pfRequestMoreTime)
                {
                    gs_stFlashDownloadInfo.pfRequestMoreTime(gs_stFlashDownloadInfo.requestActiveJobUDSSerID, RequetMoreTimeSuccessfulFromHost);
                }
            }
            else
            {
                //2.3.2 擦除完成（成功或失败）
                if((TRUE == s_result) && (s_eraseSectorsCnt == totalSectors))
                {
                    Flash_SetAPPStatus(TRUE, FALSE, TRUE);
                    Flash_SetAPPTypeErased(s_appType);
                }
                else
                {
                    Flash_SetAPPStatus(FALSE, FALSE, TRUE);
                    Flash_ClearAPPTypeErased(s_appType);
                }
                Flash_CreateAndSaveAppStatusCrc(&xCountCrc);
                s_eraseSectorsCnt = 0u;
                Flash_SetEraseFlashStep(END_ERASE_FLASH);
            }
            break;

        case END_ERASE_FLASH:
            //2.4 擦除收尾，重置状态
            WATCHDOG_HAL_Fed();
            s_pAppFlashMemoryInfo = NULL_PTR;
            s_appFlashItem = 0u;
            s_eraseSectorsCnt = 0u;
            *o_pbIsOperateFinsh = TRUE;
            Flash_SetEraseFlashStep(START_ERASE_FLASH);
            break;

        default:
            Flash_SetEraseFlashStep(START_ERASE_FLASH);
            break;
    }

    return s_result;
}

/**
 * @brief 执行 Flash 编程操作
 * @param o_pbIsOperateFinsh [out] 输出是否完成
 * @return TRUE 操作成功，FALSE 失败
 * @note 包含 CRC 校验、数据对齐填充、调用驱动层编程接口
 */
static uint8_t Flash_Write(bool * o_pbIsOperateFinsh)
{
    uint8_t result = FALSE;
    uint32_t countCrc = 0u;
    uint8_t flashDataIndex = 0u;
    uint8_t fillCnt = 0u;

    //1. 检查 Flash 驱动已下载
    if(TRUE != Flash_IsFlashDriverDownload())
    {
        return FALSE;
    }

    result = TRUE;
    //2. 循环按 PROGRAM_SIZE 块编程
    while(gs_stFlashDownloadInfo.receiveProgramDataLength >= PROGRAM_SIZE)
    {
        //2.1 校验当前应用状态 CRC
        Flash_CreateAppStatusCrc(&countCrc);
        if(TRUE != Flash_IsFlashAppCrcEqualStorage(countCrc))
        {
            result = FALSE;
            break;
        }

        //2.2 检查擦除成功且结构有效
        if((TRUE == Flash_IsFlashEraseSuccessful()) &&
           (TRUE == Flash_IsFlashStructValid()))
        {
            WATCHDOG_HAL_Fed();
            if(NULL_PTR != gs_stFlashDownloadInfo.stFlashOperateAPI.pf_program_data)
            {
                DisableAllInterrupts();
                result = gs_stFlashDownloadInfo.stFlashOperateAPI.pf_program_data(
                            gs_stFlashDownloadInfo.startAddr,
                            &gs_stFlashDownloadInfo.aProgramDataBuff[flashDataIndex * PROGRAM_SIZE],
                            PROGRAM_SIZE);
                EnableAllInterrupts();
            }
            else
            {
                result = FALSE;
            }

            if(TRUE == result)
            {
                //2.3 更新剩余长度和地址指针
                gs_stFlashDownloadInfo.length -= PROGRAM_SIZE;
                gs_stFlashDownloadInfo.receiveProgramDataLength -= PROGRAM_SIZE;
                gs_stFlashDownloadInfo.startAddr += PROGRAM_SIZE;
                flashDataIndex++;
            }
            else
            {
                break;
            }
        }
        else
        {
            result = FALSE;
            break;
        }
    }

    //3. 处理不足 PROGRAM_SIZE 的剩余数据（需对齐填充）
    if((0u != gs_stFlashDownloadInfo.receiveProgramDataLength) && (TRUE == result))
    {
        //3.1 计算需要填充到 8 字节对齐的 0xFF 个数
        fillCnt = (uint8_t)(gs_stFlashDownloadInfo.receiveProgramDataLength & 0x07u);
        fillCnt = (~fillCnt + 1u) & 0x07u;

        fsl_memset((void *)&gs_stFlashDownloadInfo.aProgramDataBuff[flashDataIndex * PROGRAM_SIZE + gs_stFlashDownloadInfo.receiveProgramDataLength],
                    0xFFu, fillCnt);
        gs_stFlashDownloadInfo.receiveProgramDataLength += fillCnt;

        //3.2 调用编程接口写入最后一块数据
        if(NULL_PTR != gs_stFlashDownloadInfo.stFlashOperateAPI.pf_program_data)
        {
            DisableAllInterrupts();
            result = gs_stFlashDownloadInfo.stFlashOperateAPI.pf_program_data(
                        gs_stFlashDownloadInfo.startAddr,
                        &gs_stFlashDownloadInfo.aProgramDataBuff[flashDataIndex * PROGRAM_SIZE],
                        gs_stFlashDownloadInfo.receiveProgramDataLength);
            EnableAllInterrupts();
        }
        else
        {
            result = FALSE;
        }

        if(TRUE == result)
        {
            gs_stFlashDownloadInfo.length -= (gs_stFlashDownloadInfo.receiveProgramDataLength - fillCnt);
            gs_stFlashDownloadInfo.startAddr += gs_stFlashDownloadInfo.receiveProgramDataLength;
            gs_stFlashDownloadInfo.receiveProgramDataLength = 0;
            flashDataIndex++;
        }
    }

    //4. 根据最终结果更新状态
    if(TRUE == result)
    {
        Flash_SetFlashProgramStatus(TRUE);
        Flash_CreateAndSaveAppStatusCrc(&countCrc);
        return TRUE;
    }

    Flash_InitDowloadInfo();
    return FALSE;
}

/**
 * @brief 执行 Flash 校验操作
 * @param o_pbIsOperateFinsh [out] 输出是否完成本次校验
 * @return TRUE 校验成功（或进行中），FALSE 校验失败
 * @note 区分 Flash 驱动数据与普通应用数据，驱动下载后注册 Flash API
 */
static uint8_t Flash_Checksum(bool * o_pbIsOperateFinsh)
{
#if 0
    /* 原预留的外部 Flash 校验代码块，现用 Flash_DoChecksum 替代 */
#endif

    bool isCheckSuccessful = FALSE;

    //1. 仅当为 Flash 驱动数据或驱动已下载时才能进行 CRC 校验
    if((TRUE == Flash_IsFlashDriverSoftwareData()) ||
       ((TRUE != Flash_IsFlashDriverSoftwareData()) && (TRUE == Flash_IsFlashDriverDownload())))
    {
        isCheckSuccessful = Flash_DoChecksum(o_pbIsOperateFinsh);
    }
    else
    {
        *o_pbIsOperateFinsh = TRUE;
        isCheckSuccessful = FALSE;
    }

    //2. 校验操作完成后的处理
    if(TRUE == *o_pbIsOperateFinsh)
    {
        if(TRUE == Flash_IsReceivedCRCValid())
        {
            //2.1 CRC 匹配，若为驱动数据则注册驱动 API
            if((TRUE == Flash_IsFlashDriverSoftwareData()))
            {
                Flash_SetFlashDriverDowload();
                if(TRUE != FLASH_HAL_RegisterFlashAPI(&gs_stFlashDownloadInfo.stFlashOperateAPI))
                {
                    Flash_SetFlashDriverNotDonwload();
                }
                else
                {
                    if(NULL_PTR != gs_stFlashDownloadInfo.stFlashOperateAPI.pf_flash_init)
                    {
                        gs_stFlashDownloadInfo.stFlashOperateAPI.pf_flash_init();
                    }
                }
            }
            isCheckSuccessful = TRUE;
        }
        else
        {
            FLS_DebugPrintf("%s: CRC failed!\n", __func__);
            isCheckSuccessful = FALSE;
        }
    }
    else
    {
        isCheckSuccessful = TRUE;
    }

    return isCheckSuccessful;
}

/**
 * @brief 执行分段 CRC 校验（支持大块数据）
 * @param o_pbIsOperateFinsh [out] 输出是否完成本次校验
 * @return TRUE 当前步骤成功，FALSE 失败
 * @note 若数据量过大，可请求更多时间分段进行
 */
static bool Flash_DoChecksum(bool *o_pbIsOperateFinsh)
{
    tChecksumStep checksumStep = START_CHECKSUM;
    uint8_t isSuccessful = FALSE;
    static tCrc s_xCountCrc = 0u;
    bool isOperateFinsh = FALSE;
    static uint32_t s_calCRCDataLen = 0u;
    uint32_t startCalDataAddr = 0u;
    uint32_t calCRCDataLen = 0u;

    WATCHDOG_HAL_Fed();

    *o_pbIsOperateFinsh = FALSE;
    isSuccessful = TRUE;
    checksumStep = Flash_GetChecksumStep();

    switch(checksumStep)
    {
        case START_CHECKSUM:
            //1. 启动软件 CRC 计算
            CRC_HAL_StartCrc(&s_xCountCrc);
            s_calCRCDataLen = 0u;
            Flash_SetChecksumStep(DO_CHECKING_CHECKSUM);
            break;

        case DO_CHECKING_CHECKSUM:
            //2. 计算本次需要处理的数据长度
            if((gs_stFlashDownloadInfo.receivedDataLength - s_calCRCDataLen) >= MAX_ONCE_CHECKSUM_SIZE)
            {
                calCRCDataLen = MAX_ONCE_CHECKSUM_SIZE;
            }
            else
            {
                calCRCDataLen = gs_stFlashDownloadInfo.receivedDataLength - s_calCRCDataLen;
            }

            startCalDataAddr = gs_stFlashDownloadInfo.receivedDataStartAddr + s_calCRCDataLen;
            CRC_HAL_UpadataCrc((const uint8_t *)startCalDataAddr, calCRCDataLen, &s_xCountCrc);

            s_calCRCDataLen += calCRCDataLen;
            if(s_calCRCDataLen == gs_stFlashDownloadInfo.receivedDataLength)
            {
                //2.1 全部计算完成，转到结束步骤
                Flash_SetChecksumStep(END_CHECKSUM);
            }
            else
            {
                //2.2 尚未完成，请求更多时间并转为等待
                Flash_RegInterruptedJob(FLASH_CHECKING);
                Flash_RestoreOperateFlashActiveJob(FLASH_WAITTING);
                if(NULL_PTR != gs_stFlashDownloadInfo.pfRequestMoreTime)
                {
                    gs_stFlashDownloadInfo.pfRequestMoreTime(gs_stFlashDownloadInfo.requestActiveJobUDSSerID, RequetMoreTimeSuccessfulFromHost);
                }
            }
            break;

        case END_CHECKSUM:
            //3. 结束 CRC 计算，保存结果
            CRC_HAL_EndCrc(&s_xCountCrc);
            Flash_SaveCalculateCRCValue(s_xCountCrc);
            isOperateFinsh = TRUE;
            Flash_SetChecksumStep(START_CHECKSUM);
            break;

        default:
            Flash_SetChecksumStep(START_CHECKSUM);
            isSuccessful = FALSE;
            isOperateFinsh = TRUE;
            break;
    }

    WATCHDOG_HAL_Fed();
    *o_pbIsOperateFinsh = isOperateFinsh;

    if(TRUE != isSuccessful)
    {
        FLS_DebugPrintf("%s: checksum job failed!\n", __func__);
    }

    return isSuccessful;
}

/**
 * @brief 判断接收到的 CRC 是否与计算值一致
 * @return TRUE 一致，FALSE 不一致
 */
static bool Flash_IsReceivedCRCValid(void)
{
    bool res = FALSE;
#ifdef DebugBootloader_NOTCRC
    res = TRUE;
#else
    if(gs_stFlashDownloadInfo.receivedCRC == gs_stFlashDownloadInfo.calculateCRCValue)
    {
        res = TRUE;
    }
#endif
    return res;
}

/**
 * @brief 保存计算出的 CRC 值
 * @param i_CRCValue CRC 值
 */
static void Flash_SaveCalculateCRCValue(const uint32_t i_CRCValue)
{
    gs_stFlashDownloadInfo.calculateCRCValue = (uint32_t)i_CRCValue;
}

/**
 * @brief 保存下载数据信息（UDS 请求下载服务调用）
 * @param i_dataStartAddr 数据起始地址
 * @param i_dataLen 数据长度
 */
static uint8_t Flash_SavedFlashData(const uint8_t *i_pDataBuf, const uint8_t i_dataLen)
{
    //1. 断言输入指针非空
    ASSERT(NULL_PTR == i_pDataBuf);

    //2. 检查长度是否超限
    if(i_dataLen > MAX_FLASH_DATA_LEN)
    {
        return FALSE;
    }

    //3. 拷贝数据并记录长度
    fsl_memcpy(gs_stFlashDownloadInfo.aProgramDataBuff, i_pDataBuf, i_dataLen);
    gs_stFlashDownloadInfo.receiveProgramDataLength = i_dataLen;

    return TRUE;
}

/**
 * @brief 从 Flash 读取最新应用信息
 * @note 根据最新应用类型读取应用状态结构体
 */
static void Flash_ReadNewestAppInfoFromFlash(void)
{
    tAPPType newestAppType = APP_A_TYPE;
    uint32_t appInfoStart = 0u;
    uint32_t appInfoBlocksize = 0u;
    bool result = FALSE;

    newestAppType = Flash_GetNewestAPPType();
    result = FLASH_HAL_GetAPPInfo(newestAppType, &appInfoStart, &appInfoBlocksize);

    if((sizeof(tAppFlashStatus) <= appInfoBlocksize) && (TRUE == result))
    {
        result = Flash_SaveAppInfoData(appInfoStart);
    }
}

/**
 * @brief 恢复之前保存的活动作业
 * @param i_activeJob 待恢复的作业
 */
static void Flash_RestoreOperateFlashActiveJob(const tFlashJobModle i_activeJob)
{
    gs_stFlashDownloadInfo.eActiveJob = i_activeJob;
}

/**
 * @brief 记录被中断的作业
 * @param i_activeJob 被中断的作业类型
 */
static void Flash_RegInterruptedJob(const tFlashJobModle i_activeJob)
{
    gs_stFlashDownloadInfo.eInterruptedJob = (tFlashJobModle)i_activeJob;
}

/**
 * @brief 恢复被中断的作业
 */
static void Flash_RestoreInterruptedJob(void)
{
    gs_stFlashDownloadInfo.eActiveJob = gs_stFlashDownloadInfo.eInterruptedJob;
}

/**
 * @brief 判断当前下载数据是否为 Flash 驱动软件数据
 * @return TRUE 是，FALSE 不是
 */
static bool Flash_IsFlashDriverSoftwareData(void)
{
    uint32_t flashDriverStartAddr = 0u;
    uint32_t flashDriverEndAddr = 0u;
    bool result = FALSE;

    result = FLASH_HAL_GetFlashDriverInfo(&flashDriverStartAddr, &flashDriverEndAddr);

    if((gs_stFlashDownloadInfo.startAddr >= flashDriverStartAddr) &&
        ((gs_stFlashDownloadInfo.startAddr + gs_stFlashDownloadInfo.length) < flashDriverEndAddr) &&
        (TRUE == result))
    {
        result = TRUE;
    }
    else
    {
        result = FALSE;
    }

    return result;
}

/**
 * @brief 保存应用信息数据（从指定地址读取）
 * @param i_appInfoDataStartAddr 应用信息起始地址
 * @return TRUE 成功，FALSE 失败
 */
static bool Flash_SaveAppInfoData(const uint32_t i_appInfoDataStartAddr)
{
    bool res = FALSE;
#ifdef EN_APP_INFO_DATA_IN_NONE_FLASH
    res = FLASH_HAL_ReadAPPInfoData(i_appInfoDataStartAddr, (sizeof(tAppFlashStatus)), &gs_stAppFlashStatus);
#else
    gs_stAppFlashStatus = *(tAppFlashStatus*)i_appInfoDataStartAddr;
    res = TRUE;
#endif
    return res;
}

/**
 * @brief 标记指定应用类型已擦除
 * @param i_erasedAPPType 应用类型
 */
static void Flash_SetAPPTypeErased(const tAPPType i_erasedAPPType)
{
    if((APP_A_TYPE == i_erasedAPPType)
#ifdef EN_SUPPORT_APP_B
        || (APP_B_TYPE == i_erasedAPPType)
#endif
    )
    {
        gs_stFlashDownloadInfo.erasedAPPFlag = 1u << i_erasedAPPType;
    }
}

/**
 * @brief 清除指定应用类型的擦除标记
 * @param i_erasedAPPType 应用类型
 */
static void Flash_ClearAPPTypeErased(const tAPPType i_erasedAPPType)
{
    if((APP_A_TYPE == i_erasedAPPType)
#ifdef EN_SUPPORT_APP_B
        || (APP_B_TYPE == i_erasedAPPType)
#endif
    )
    {
        gs_stFlashDownloadInfo.erasedAPPFlag &= ~(1u << i_erasedAPPType);
    }
    else
    {
        gs_stFlashDownloadInfo.erasedAPPFlag = 0u;
    }
}

#ifdef EN_SUPPORT_APP_B
/**
 * @brief 根据应用计数器判断最新应用类型
 * @param i_pAppAInfo A 应用状态
 * @param i_pAppBInfo B 应用状态
 * @return 最新应用类型
 */
static tAPPType Flash_DoCheckNewestAPPCnt(const tAppFlashStatus * i_pAppAInfo, const tAppFlashStatus *i_pAppBInfo)
{
    uint8 appACnt = 0u;
    uint8 appBCnt = 0u;
    uint8 deltaCnt = 0u;
    tAPPType newestAPP = APP_A_TYPE;

    ASSERT(NULL_PTR == i_pAppAInfo);
    ASSERT(NULL_PTR == i_pAppBInfo);

    appACnt = i_pAppAInfo->appCnt;
    appBCnt = i_pAppBInfo->appCnt;
    deltaCnt = (appACnt > appBCnt) ? (appACnt - appBCnt) : (appBCnt - appACnt);

    //1. 根据计数器差值判断新旧
    if(1u == deltaCnt)
    {
        if(appACnt > appBCnt) { newestAPP = APP_A_TYPE; }
        else { newestAPP = APP_B_TYPE; }
    }
    else if(0xFEu == deltaCnt)
    {
        if(appACnt < appBCnt) { newestAPP = APP_A_TYPE; }
        else { newestAPP = APP_B_TYPE; }
    }
    else
    {
        //2. 处理无效计数器（0xFF）
        if((0xFFu == appACnt) && (0xFFu != appBCnt))      { newestAPP = APP_B_TYPE; }
        else if((0xFFu != appACnt) && (0xFFu == appBCnt)) { newestAPP = APP_A_TYPE; }
        else if((0xFFu == appACnt) && (0xFFu == appBCnt)) { newestAPP = APP_INVLID_TYPE; }
        else { newestAPP = APP_A_TYPE; }
    }

    return newestAPP;
}

/**
 * @brief 综合判断 A/B 两个应用的最新有效应用
 * @param i_pAppAInfo A 应用状态
 * @param i_pAppBInfo B 应用状态
 * @return 最新应用类型
 * @note 先校验 CRC，再比较计数器
 */
static tAPPType Flash_DoCheckNewestAPPInfo(const tAppFlashStatus * i_pAppAInfo, const tAppFlashStatus *i_pAppBInfo)
{
    uint32_t crc = 0u;
    bool bIsAppAValid = FALSE;
    bool bIsAppBValid = FALSE;
    tAPPType newestAPP = APP_A_TYPE;

    ASSERT(NULL_PTR == i_pAppAInfo);
    ASSERT(NULL_PTR == i_pAppBInfo);

    //1. 校验 A、B 的 CRC
    CRC_HAL_CalculateCRCOnce((const uint8 *)i_pAppAInfo, sizeof(tAppFlashStatus) - 4u, &crc);
    if(crc == i_pAppAInfo->crc) { bIsAppAValid = TRUE; }

    CRC_HAL_CalculateCRCOnce((const uint8 *)i_pAppBInfo, sizeof(tAppFlashStatus) - 4u, &crc);
    if(crc == i_pAppBInfo->crc) { bIsAppBValid = TRUE; }

    //2. 根据有效性组合选择
    if((TRUE == bIsAppAValid) && (TRUE != bIsAppBValid))      { newestAPP = APP_A_TYPE; }
    else if((TRUE != bIsAppAValid) && (TRUE == bIsAppBValid)) { newestAPP = APP_B_TYPE; }
    else if((TRUE != bIsAppAValid) && (TRUE != bIsAppBValid)) { newestAPP = APP_A_TYPE; }
    else { newestAPP = Flash_DoCheckNewestAPPCnt(i_pAppAInfo, i_pAppBInfo); }

    return newestAPP;
}
#endif

/**
 * @brief 请求更多时间结果的回调处理
 * @param i_txMsgStatus 发送状态：0 成功，非 0 失败
 */
static void RequetMoreTimeSuccessfulFromHost(uint8_t i_txMsgStatus)
{
    if(0u == i_txMsgStatus)
    {
        //1. 发送成功，标记请求时间成功
        Flash_SetRequestMoreTimeStatus(REQ_TIME_SUCCESSFUL);
    }
    else
    {
        //2. 发送失败，标记请求时间失败
        Flash_SetRequestMoreTimeStatus(REQ_TIME_FAILED);
    }
}