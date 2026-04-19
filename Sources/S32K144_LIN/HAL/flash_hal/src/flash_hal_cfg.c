/*
 * flash_hal_cfg.c
 *
 *  Created on: 2026年4月18日
 *      Author: redmiX
 */

//******************************** Includes *********************************//
#include "flash_hal_cfg.h"
//******************************** Includes *********************************//
//---------------------------------------------------------------------------//
//******************************** Defines **********************************//
#if (defined MCU_TYPE) && (MCU_TYPE == MCU_S32K14x)
    #define SECTOR_LEN                 (4096u)
    #define MAX_ERASE_SECTOR_FLASH_MS  (130u)
    #define APP_VECTOR_TABLE_OFFSET    (512u)
    #define RESET_HANDLE_OFFSET        (4u)
    #define RESET_HANDLER_ADDR_LEN     (4u)
#elif (defined MCU_TYPE) && (MCU_TYPE == MCU_S12Z)
    #define SECTOR_LEN                 (512u)
    #define MAX_ERASE_SECTOR_FLASH_MS  (21u)
    #define APP_VECTOR_TABLE_OFFSET    (512)
    #define RESET_HANDLE_OFFSET        (508u)
    #define RESET_HANDLER_ADDR_LEN     (3u)
#else
    #error "Please config the MCU Type"
#endif

/**
 * @brief 是否允许将复位向量写入 Flash（全局开关）
 */
#define EN_WRITE_RESET_HANDLER_IN_FLASH (FALSE)

/**
 * @brief 多核应用信息结构体（仅当 CORE_NO >= 1 时使用）
 */
typedef struct 
{
    uint32_t imageAStartAddr;
    uint32_t imageBStartAddr;
    uint32_t imageAMirrorAddr;
    uint32_t imageBMirrorAddr;
    uint32_t remapAppAddr;
} CoreInfo_t;
//******************************** Defines **********************************//
//---------------------------------------------------------------------------//
//******************************** Macros ***********************************//
//******************************** Macros ***********************************//
//---------------------------------------------------------------------------//
//******************************** 函数声明   *********************************//
//******************************** 函数声明   *********************************//
//---------------------------------------------------------------------------//
//******************************** Variables ********************************//
/**
 * @brief Flash 驱动自身存储区域配置
 */
const BlockInfo_t gs_astFlashDriverBlock[] = {
    {0x1FFF8010u, 0x1FFF8810u},
};

/**
 * @brief 应用 A 可用的 Flash 块配置
 * @note  使用数组结构，是为了支持 APP_A 占用 **多段不连续的 Flash 区域**
 *        部分 MCU（如 S32K、车规芯片）的 Flash 地址非完全连续，存在空洞/保留区
 *        每个数组元素代表一段独立、连续的 Flash 块
 *        当前场景 APP_A 仅占用一段连续空间，因此数组只有 1 个元素
 */
const BlockInfo_t gs_astBlockNumA[] = {
    /**< 块 0：APP_A 占用的第一段 Flash 空间（地址 0x14000 ~ 0x80000） */
    {0x14000u, 0x80000u},    
};

/**
 * @brief 应用 A 包含的 Flash 块数量
 *        自动计算数组元素个数，无需手动修改，适配 1段 / 多段 Flash 场景
 */
const uint32_t gs_blockNumA = sizeof(gs_astBlockNumA) / sizeof(gs_astBlockNumA[0u]);

#ifdef EN_SUPPORT_APP_B
/**
 * @brief 应用 B 可用的 Flash 块配置
 */
const BlockInfo_t gs_astBlockNumB[] = {
    {0x14000u, 0x80000u}, 
};

/** 应用 B 块数量 */
const uint32 gs_blockNumB = sizeof(gs_astBlockNumB) / sizeof(gs_astBlockNumB[0u]);
#endif

#if (CORE_NO >= 1u)
/**
 * @brief 多核 Remap 信息表（静态配置）
 */
const static CoreInfo_t gs_astMultiCoreAPPRemapInfo[CORE_NO] = {
    {
        .imageAStartAddr  = 0x1000000u, 
        .imageBStartAddr  = 0x1200000u, 
        .imageAMirrorAddr = 0xA000000u, 
        .imageBMirrorAddr = 0xA200000u, 
        .remapAppAddr     = 0x2000000u
    },
};
#endif
//******************************** Variables ********************************//
//---------------------------------------------------------------------------//
//******************************** Functions ********************************//
