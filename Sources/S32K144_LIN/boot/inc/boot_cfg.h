/*
 * boot_cfg.h
 *
 *  Created on: 2026年5月11日
 *      Author: redmiX
 */

#ifndef S32K144_LIN_BOOT_INC_BOOT_CFG_H_
#define S32K144_LIN_BOOT_INC_BOOT_CFG_H_

#if defined (__cplusplus)
extern "C" {
#endif

//******************************** Includes *********************************//
#include "includes.h"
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
 * @brief 跳转到 APP 入口
 * @param[in] i_AppAddr APP ResetHandler 地址
 */
extern void Boot_JumpToApp(const uint32_t i_AppAddr);

/**
 * @brief 设置 APP 下载成功标志
 * @note  将 RAM 标志区中的 downloadAPPSuccessful 置位，并更新 CRC
 */
extern void Boot_SetDownloadAppSuccessful(void);

/**
 * @brief 判断是否有请求进入 Bootloader 模式
 * @return true-有请求，false-无请求
 */
extern bool Boot_IsRequestEnterBootloader(void);

/**
 * @brief 清除请求进入 Bootloader 的标志
 * @note  清除 RAM 标志区中的 requestEnterBootloader 标志，并更新 CRC
 */
extern void Boot_ClearRequestEnterBootloaderFlag(void);

/**
 * @brief 重映射多核应用
 * @note  根据最新 APP 类型，配置多核镜像重映射地址
 */
extern void Boot_RemapApplication(void);

/**
 * @brief 上电时清除 RAM 标志区
 * @note  用于防止 ECC 错误，在确认是上电复位后调用
 */
extern void Boot_PowerONClearAllFlag(void);

/**
 * @brief 判断当前复位是否为上电触发复位
 * @return true-是上电复位，false-不是
 */
extern bool Boot_IsPowerOnTriggerReset(void);
//******************************** 函数声明 ***********************************//

#if defined (__cplusplus)
}
#endif

#endif /* S32K144_LIN_BOOT_INC_BOOT_CFG_H_ */
