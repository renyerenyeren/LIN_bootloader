/*
 * fls_app.h
 *
 *  Created on: 2026年4月24日
 *      Author: redmiX
 */

#ifndef UNIFIED_STACK_FLASH_APP_INC_FLS_APP_H_
#define UNIFIED_STACK_FLASH_APP_INC_FLS_APP_H_

#if defined (__cplusplus)
extern "C" {
#endif

//******************************** Includes *********************************//
#include "flash_hal.h"
#include "includes.h"
//******************************** Includes *********************************//
//---------------------------------------------------------------------------//
//******************************** Defines **********************************//
/** @brief 每次编程的 Flash 大小（字节） */
#define PROGRAM_SIZE (128u)

/** @brief Flash 指纹（fingerprint）长度 */
#define FL_FINGER_PRINT_LENGTH (17u)

/** @brief 无效的 UDS 服务 ID */
#define INVALID_UDS_SERVICES_ID (0xFFu)
//******************************** Defines **********************************//
//---------------------------------------------------------------------------//
//******************************** Typedefs *********************************//

/**
 * @brief Flash 操作错误码枚举
 */
typedef enum
{
    FLASH_OPERATE_ERRO,   ///< Flash 操作错误
    FLASH_OPERATE_RIGHT   ///< Flash 操作正确
} tFlashErrorCode;

/**
 * @brief Flashloader 下载步骤枚举
 */
typedef enum
{
    FL_REQUEST_STEP,      ///< 请求下载步骤
    FL_TRANSFER_STEP,     ///< 数据传输步骤
    FL_EXIT_TRANSFER_STEP,///< 退出传输步骤
    FL_CHECKSUM_STEP      ///< 校验和步骤
} tFlDownloadStep;

/**
 * @brief Flash 作业模式枚举
 */
typedef enum
{
    FLASH_IDLE,           ///< Flash 空闲
    FLASH_ERASING,        ///< 擦除 Flash
    FLASH_PROGRAMMING,    ///< 编程 Flash
    FLASH_CHECKING,       ///< 校验 Flash
    FLASH_WAITTING        ///< 等待发送消息成功
} tFlashJobModle; 

/**
 * @brief Flash 作业完成回调函数类型
 * @param 参数 操作结果（TRUE 成功，FALSE 失败）
 */
typedef void (*tpfResponse)(uint8_t);
/**
 * @brief 请求更多时间回调函数类型
 * @param 参数1 UDS 服务 ID
 * @param 参数2 发送完成后的回调
 */
typedef void (*tpfReuestMoreTime)(uint8_t, void (*)(uint8_t));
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
 * @brief Flash应用模块初始化
 */
extern void FLASH_APP_Init(void);

/**
 * @brief 初始化Flash下载信息
 */
extern void Flash_InitDowloadInfo(void);

/**
 * @brief Flash操作主状态机(周期性调用)
 */
extern void Flash_OperateMainFunction(void);

/**
 * @brief Flash区域编程
 * @param i_addr 起始地址
 * @param i_pDataBuf 数据缓冲区
 * @param i_dataLen 数据长度
 * @return 操作结果：成功/失败
 */
extern uint8_t Flash_ProgramRegion(const uint32_t i_addr,
                                   const uint8_t *i_pDataBuf,
                                   const uint32_t i_dataLen);

/**
 * @brief 校验Flash读取的应用信息有效性
 * @return 有效/无效
 */
extern uint8_t Flash_IsReadAppInfoFromFlashValid(void);

/**
 * @brief 校验Flash中应用程序有效性
 * @return 有效/无效
 */
extern uint8_t Flash_IsAppInFlashValid(void);

/**
 * @brief 保存接收到的CRC校验和
 */
extern void Flash_SavedReceivedCheckSumCrc(uint32_t i_receivedCrc);

/**
 * @brief 擦除RAM中的Flash驱动
 */
extern void Flash_EraseFlashDriverInRAM(void);

/**
 * @brief 设置下一步下载步骤
 */
extern void Flash_SetNextDownloadStep(const tFlDownloadStep i_donwloadStep);

/**
 * @brief 获取当前下载步骤
 * @return 当前下载步骤
 */
extern tFlDownloadStep Flash_GetCurDownloadStep(void);

/**
 * @brief 比对当前下载步骤
 * @return 相等/不等
 */
extern bool Flash_IsEqualDonwloadStep(const tFlDownloadStep i_donwloadStep);

/**
 * @brief 保存下载数据信息(地址+长度)
 */
extern void Flash_SaveDownloadDataInfo(const uint32_t i_dataStartAddr, 
                                       const uint32_t i_dataLen);

/**
 * @brief 设置Flash活动作业及回调函数
 */
extern void Flash_SetOperateFlashActiveJob(
                    const tFlashJobModle i_activeJob,
                    const tpfResponse i_pfActiveFinshedCallBack,
                    const uint8_t i_requestUDSSerID,
                    const tpfReuestMoreTime i_pfRequestMoreTimeCallback);

/**
 * @brief 获取当前Flash活动作业
 * @return 当前活动作业
 */
extern tFlashJobModle Flash_GetOperateFlashActiveJob(void);

/**
 * @brief 注册Flash作业完成回调函数
 */
extern void Flash_RegisterJobCallback(tpfResponse i_pfDoResponse);

/**
 * @brief 保存指纹信息
 */
extern void Flash_SavePrintfigner(const uint8_t *i_pPrintfigner, 
                                  const uint8_t i_printfinerLen);

/**
 * @brief 将应用状态写入Flash(Bootloader最终调用)
 * @return 写入结果
 */
extern uint8_t Flash_WriteFlashAppInfo(void);

/**
 * @brief 获取最新应用类型
 * @return 应用类型
 */
extern tAPPType Flash_GetNewestAPPType(void);

/**
 * @brief 获取旧应用类型
 * @return 应用类型
 */
extern tAPPType Flash_GetOldAPPType(void);

/**
 * @brief 获取复位向量地址
 * @return 复位向量地址
 */
extern uint32_t Flash_GetResetHandlerAddr(void);

/**
 * @brief 校验应用地址范围有效性
 * @return 有效/无效
 */
extern bool Flash_IsValidAddr(const tAPPType i_appType, 
                              const uint32_t i_dataAddr, 
                              const uint32_t i_dataLen);

/**
 * @brief 判断是否为Flash驱动数据
 * @return 是/否
 */
extern bool Flash_IsFlashDriverData(const uint32_t i_dataAddr, 
                                    const uint32_t i_dataLen);

/**
 * @brief 判断应用类型是否已擦除
 * @return 已擦除/未擦除
 */
extern bool Flash_IsAPPTypeErased(const tAPPType i_erasedAPPType);
//******************************** 函数声明 ***********************************//

#if defined (__cplusplus)
}
#endif


#endif /* UNIFIED_STACK_FLASH_APP_INC_FLS_APP_H_ */
