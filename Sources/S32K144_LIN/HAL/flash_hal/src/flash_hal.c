/*
 * flash_hal.c
 *
 *  Created on: 2026年4月18日
 *      Author: redmiX
 */

//******************************** Includes *********************************//
#include "flash_hal.h"
// #include "flash_driver.h"
//******************************** Includes *********************************//
//---------------------------------------------------------------------------//
//******************************** Defines **********************************//
//******************************** Defines **********************************//
//---------------------------------------------------------------------------//
//******************************** Macros ***********************************//
//******************************** Macros ***********************************//
//---------------------------------------------------------------------------//
//******************************** 函数声明   *********************************//
static bool FLASH_HAL_Init       (void);
static bool FLASH_HAL_Deinit     (void);
static bool FLASH_HAL_EraseSector(const uint32_t i_startAddr, 
                                  const uint32_t i_noEraseSectors);
static bool FLASH_HAL_WriteData  (const uint32_t i_startAddr, 
                                  const uint32_t i_dataLen, 
                                  const uint8_t* i_pDataBuf);
static bool FLASH_HAL_ReadData   (const uint32_t i_startAddr, 
                                  const uint32_t i_readLen, 
                                  uint8_t* o_pDataBuf);
//******************************** 函数声明   *********************************//
//---------------------------------------------------------------------------//
//******************************** Variables ********************************//
//******************************** Variables ********************************//
//---------------------------------------------------------------------------//
//******************************** Functions ********************************//
bool FLASH_HAL_RegisterFlashAPI(flash_operate_t *o_pFlashOperateAPI)
{
	if(NULL_PTR != o_pFlashOperateAPI)
	{
		return false;
	}

    o_pFlashOperateAPI->pf_flash_init    = FLASH_HAL_Init;
    o_pFlashOperateAPI->pf_flash_deinit  = FLASH_HAL_Deinit;
	o_pFlashOperateAPI->pf_eraser_sector = FLASH_HAL_EraseSector;
	o_pFlashOperateAPI->pf_progarm_data  = FLASH_HAL_WriteData;
	o_pFlashOperateAPI->pf_read_data     = FLASH_HAL_ReadData;

	return true;
}
