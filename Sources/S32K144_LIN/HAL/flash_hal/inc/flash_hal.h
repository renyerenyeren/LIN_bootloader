/*
 * flash_hal.h
 *
 *  Created on: 2026年4月18日
 *      Author: redmiX
 */

#ifndef S32K144_LIN_HAL_FLASH_HAL_INC_FLASH_HAL_H_
#define S32K144_LIN_HAL_FLASH_HAL_INC_FLASH_HAL_H_

#if defined (__cplusplus)
extern "C" {
#endif

//******************************** Includes *********************************//
#include "flash_hal_Cfg.h"
#include <string.h>
#include <stdbool.h>
#include <stdint.h>
//******************************** Includes *********************************//
//---------------------------------------------------------------------------//
//******************************** Defines **********************************//
//******************************** Defines **********************************//
//---------------------------------------------------------------------------//
//******************************** Typedefs *********************************//
/**
 * @brief Flash 操作函数表
 * @note  所有函数指针由具体硬件抽象层实现，上层通过此结构体统一调用
 */
typedef struct
{
    bool (*pf_flash_init)   (void);
    bool (*pf_flash_deinit) (void);
    bool (*pf_eraser_sector)(const uint32_t i_startAddr, 
                             const uint32_t i_noEraseSectors);
    bool (*pf_program_data) (const uint32_t i_startAddr, 
                             const uint32_t i_dataLen, 
                             const uint8_t* i_pDataBuf);
    bool (*pf_read_data)    (const uint32_t i_startAddr, 
                             const uint32_t i_readLen, 
                             uint8_t* o_pDataBuf);
} flash_operate_t;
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
 * @brief 注册 Flash 操作函数表
 * @param o_pFlashOperateAPI 指向函数表指针（输出）
 * @return true  注册成功（指针非空）
 * @return false 注册失败（指针为空）
 */
extern bool FLASH_HAL_RegisterFlashAPI(flash_operate_t *o_pFlashOperateAPI);
//******************************** 函数声明 ***********************************//

#if defined (__cplusplus)
}
#endif

#endif /* S32K144_LIN_HAL_FLASH_HAL_INC_FLASH_HAL_H_ */
