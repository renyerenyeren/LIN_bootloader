/*
 * boot_cfg.c
 *
 *  Created on: 2026年5月11日
 *      Author: redmiX
 */

//******************************** Includes *********************************//
#include "boot_cfg.h"
#include "flash_hal_cfg.h"
#include "fls_app.h"
#include "CRC_hal.h"
//******************************** Includes *********************************//
//---------------------------------------------------------------------------//
//******************************** Defines **********************************//
/**
 * @brief Bootloader 信息交换区配置结构体
 */
typedef struct
{
    uint8_t  infoDataLen;                ///< 信息区总长度，必须为 4 的倍数
    uint8_t  requestEnterBootloader;     ///< 请求进入 Bootloader 标志值
    uint8_t  downloadAPPSuccessful;      ///< APP 下载成功标志值
    uint32_t infoStartAddr;              ///< 信息区起始地址
    uint32_t requestEnterBootloaderAddr; ///< 请求标志存储地址
    uint32_t downloadAppSuccessfulAddr;  ///< 下载成功标志存储地址
} tBootInfo;

typedef void (*AppAddr)(void);
//******************************** Defines **********************************//
//---------------------------------------------------------------------------//
//******************************** Macros ***********************************//
/**
 * @brief 获取信息区存储的 CRC 值
 * @return CRC 值
 */
#define GetInfoStorageCRC()                        \
(*(uint16_t *)(gs_stBootInfo.infoStartAddr + 14u))

/**
 * @brief 设置信息区 CRC 值
 * @param[in] xCrc CRC 值
 */
#define SetInforCRC(xCrc)                          \
do{                                                \
(*(uint16_t *)(gs_stBootInfo.infoStartAddr + 14u))=\
(uint16_t)(xCrc);                                  \
}while(0)
//******************************** Macros ***********************************//
//---------------------------------------------------------------------------//
//******************************** 函数声明   *********************************//
static bool Boot_IsInfoValid(void);
static uint16_t Boot_CalculateInfoCRC(void);
//******************************** 函数声明   *********************************//
//---------------------------------------------------------------------------//
//******************************** Variables ********************************//
/**
 * @brief Bootloader 信息区配置表（App 与 Bootloader 共享信箱）
 *
 * 该结构体描述了用于 Bootloader 与 App 之间通信的共享内存区域。
 * 共享区位于 S32K144 内部 SRAM_U 的最顶端 16 个字节，
 * 即 0x20006FF0 ~ 0x20006FFF。
 *
 * @attention 链接脚本要求
 * 为了防止堆栈、全局变量或其他运行时数据覆盖此区域，
 * 必须在 Bootloader 和 App 的链接脚本（.ld）中显式扣除这 16 字节：
 * - 将 SRAM_U 的 LENGTH 从 28K 修改为 (28K - 16)。
 * - 若链接脚本定义了 __StackTop，需确保它不落在此区域内，
 *   或通过调整栈大小将实际栈顶控制在该区域之下。
 * 简单来说，链接器必须“看不到”这 16 字节，从而保证通信数据
 * 在软件复位期间不被冲毁。
 *
 * @note 软件复位保持机制
 * 通过 MCU 的 RAM Retention 特性，该区域在软件复位（非掉电复位）时
 * 数据维持不变，可实现 App 请求进入 Bootloader 模式、下载完成标志
 * 等信息的跨复位传递。
 */
const static tBootInfo gs_stBootInfo = {
    16u,                           /**< 信息区总长度（单位：字节）*/
    0x5Au,                         /**< 请求进入 Bootloader 标志值（'Z'）*/
    0xA5u,                         /**< APP 下载成功标志值 */
    0x20006FF0u,                   /**< 信息区起始地址（共享信箱基地址）*/
    0x20006FF1u,                   /**< 请求标志存储地址 */
    0x20006FF0u,                   /**< 下载成功标志存储地址（与起始地址复用，通过值区分）*/
};
//******************************** Variables ********************************//
//---------------------------------------------------------------------------//
//******************************** Functions ********************************//
/**
 * @brief 跳转到 APP 入口
 * @param[in] i_AppAddr APP 的 ResetHandler 地址
 * @note  通过函数指针直接跳转，跳转后不再返回
 */
void Boot_JumpToApp(const uint32_t i_AppAddr)
{
    AppAddr resetHandle = (AppAddr)(i_AppAddr);

    //1. 直接调用 APP ResetHandler
    (resetHandle)();

#if 0
    /*example for CodeWarrior -- MagniV*/
    AppAddr appAddr;

    __asm{
        LD D6, i_AppAddr
        TFR D6, X
        ST X, appAddr
        JSR [appAddr]
    }
#endif
}

/**
 * @brief 设置 APP 下载成功标志
 * @note  将 downloadAPPSuccessful 标志写入 RAM，并重新计算 CRC
 */
void Boot_SetDownloadAppSuccessful(void)
{
    uint16_t infoCrc = 0;

    //1. 写入下载成功标志位
    *((uint8_t *)gs_stBootInfo.downloadAppSuccessfulAddr) = 
        gs_stBootInfo.downloadAPPSuccessful;
    
    //2. 计算并更新 CRC
    infoCrc = Boot_CalculateInfoCRC();
    SetInforCRC(infoCrc);
}

/**
 * @brief 判断是否有请求进入 Bootloader 模式
 * @return true-有请求，false-无请求
 */
bool Boot_IsRequestEnterBootloader(void)
{
    bool result = false;

    //1. 检查信息区 CRC 是否有效
    if(true == Boot_IsInfoValid())
    {
        //2. 检查请求标志是否匹配
        if(gs_stBootInfo.requestEnterBootloader == 
           *((uint8_t *)gs_stBootInfo.requestEnterBootloaderAddr))
        {
            result = true;
        }
    }

    return result;
}

/**
 * @brief 清除请求进入 Bootloader 的标志
 * @note  清除 RAM 中的请求标志，并更新 CRC
 */
void Boot_ClearRequestEnterBootloaderFlag(void)
{
    uint16_t infoCrc = 0u;

    //1. 清除请求标志
    *((uint8_t *)gs_stBootInfo.requestEnterBootloaderAddr) = 0u;

    //2. 计算并更新 CRC
    infoCrc = Boot_CalculateInfoCRC();
    SetInforCRC(infoCrc);
}

/**
 * @brief 重映射多核应用
 * @note  根据最新 APP 类型，获取多核镜像地址并执行重映射
 */
void Boot_RemapApplication(void)
{
    uint32_t totalCoreNo = 0u;
    uint32_t index = 0u;
    tAPPType appType = APP_A_TYPE;
    uint32_t appMirrorAddr = 0u;
    uint32_t appRemapAddr = 0u;

    //1. 获取配置的多核数量
    totalCoreNo = FLASH_HAL_GetConfigCoreNo();

    if(totalCoreNo > 0u)
    {
        //2. 获取最新的 APP 类型
        appType = Flash_GetNewestAPPType();

        //3. 逐核配置重映射
        for(index = 0u; index < totalCoreNo; index++)
        {
            if((true == FLASH_HAL_GetMultiCoreMirrorAddr(appType,
                                                          index,
                                                          &appMirrorAddr)) &&
               (true == FLASH_HAL_GetMultiCoreRemapAddr(appType,
                                                         index,
                                                         &appRemapAddr)))
            {
                //3.1 执行多核应用重映射
            }
            else
            {
                //3.2 地址获取失败，触发 MCU 复位
            }
        }
    }
}

/**
 * @brief 上电时清除 RAM 标志区
 * @note  按 4 字节对齐清零，防止 ECC 错误，并重新计算 CRC
 */
void Boot_PowerONClearAllFlag(void)
{
    uint16_t infoCrc = 0u;
    uint8_t index = 0u;

    //1. 按 4 字节对齐清除 RAM 信息区
    for(index = 0u; index < (gs_stBootInfo.infoDataLen >> 2u); index++)
    {
        *((uint32_t *)gs_stBootInfo.infoStartAddr + index) = 0u;
    }

    //2. 计算并更新 CRC
    infoCrc = Boot_CalculateInfoCRC();
    SetInforCRC(infoCrc);
}

/**
 * @brief 判断当前复位是否为上电触发复位
 * @return true-是上电复位，false-不是
 * @note  当前实现固定返回 false，需根据具体 MCU 复位源寄存器实现
 */
bool Boot_IsPowerOnTriggerReset(void)
{
    bool result = false;

    return result;
}

/**
 * @brief 判断信息区数据是否有效
 * @return true-CRC 校验通过，false-校验失败
 */
static bool Boot_IsInfoValid(void)
{
    uint16_t infoCrc = 0u;
    uint16_t storageCrc = 0u;
    bool result = false;

    //1. 计算当前信息区 CRC
    infoCrc = Boot_CalculateInfoCRC();

    //2. 读取存储的 CRC
    storageCrc = GetInfoStorageCRC();

    //3. 比对 CRC
    if(storageCrc == infoCrc)
    {
        result = true;
    }

    return result;
}

/**
 * @brief 计算信息区 CRC
 * @return CRC 值
 * @note  计算范围不包含最后 2 字节的 CRC 存储区本身
 */
static uint16_t Boot_CalculateInfoCRC(void)
{
    uint32_t infoCrc = 0u;

    //1. 计算信息区 CRC（排除末尾 2 字节）
    CRC_HAL_CalculateCRCOnce((const uint8_t *)gs_stBootInfo.infoStartAddr,
                             gs_stBootInfo.infoDataLen - 2u,
                             &infoCrc);

    return (uint16_t)infoCrc;
}