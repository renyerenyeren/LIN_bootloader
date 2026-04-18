/*
 * flash_hal.c
 *
 *  Created on: 2026年4月18日
 *      Author: redmiX
 */

//******************************** Includes *********************************//
#include "flash_hal.h"
#include "flash_driver.h"
#include "user_config.h"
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
static const flash_user_config_t Flash_InitConfig0 =
{
    .PFlashBase = 0x00000000U,
    .PFlashSize = 0x00080000U,
    .DFlashBase = 0x10000000U,
    .EERAMBase  = 0x14000000U,
    .CallBack   = NULL_CALLBACK
};

static flash_ssd_config_t flashSSDConfig;

//******************************** Variables ********************************//
//---------------------------------------------------------------------------//
//******************************** Functions ********************************//

//******************************** Functions ********************************//
bool FLASH_HAL_RegisterFlashAPI(flash_operate_t *o_pFlashOperateAPI)
{
    if(NULL_PTR == o_pFlashOperateAPI)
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

static bool FLASH_HAL_Init(void)
{
    status_t ret = FLASH_DRV_Init(&Flash_InitConfig0, &flashSSDConfig);
    return (ret == STATUS_SUCCESS) ? true : false;
}

static bool FLASH_HAL_Deinit(void)
{
    // FLS_DebugPrintf 注释掉，避免未定义报错
    return true;
}

static bool FLASH_HAL_EraseSector(const uint32_t i_startAddr,
                                  const uint32_t i_noEraseSectors)
{
    uint32_t sectorLength = FLASH_HAL_Get1SectorBytes();
    uint32_t length       = i_noEraseSectors * sectorLength;

    status_t ret = FLASH_DRV_EraseSector(&flashSSDConfig, i_startAddr, length);
    return (ret == STATUS_SUCCESS) ? true : false;
}

static bool FLASH_HAL_WriteData(const uint32_t i_startAddr,
                                const uint32_t i_dataLen,
                                const uint8_t* i_pDataBuf)
{
    bool     retState     = false;
    status_t ret;
    uint32_t failAddr;
    const uint32_t phraseSize = 8U;
    uint8_t  padBuf[phraseSize];
    uint32_t alignedLen = 0U;

    memset(padBuf, 0xFF, phraseSize);
    DisableAllInterrupts();

    if (i_dataLen & (phraseSize - 1U))
    {
        if (i_dataLen > phraseSize)
        {
            alignedLen = i_dataLen - (i_dataLen & (phraseSize - 1U));
            ret = FLASH_DRV_Program(&flashSSDConfig, i_startAddr, alignedLen, i_pDataBuf);
            if (ret == STATUS_SUCCESS)
            {
                ret = FLASH_DRV_ProgramCheck(&flashSSDConfig, i_startAddr, alignedLen,
                                             i_pDataBuf, &failAddr, 1U);
            }
            retState = (ret == STATUS_SUCCESS);
        }

        if (retState || (i_dataLen <= phraseSize))
        {
            uint32_t remStart = (i_dataLen > phraseSize) ? alignedLen : 0U;
            uint32_t remLen   = i_dataLen - remStart;
            for (uint32_t i = 0U; i < remLen; i++)
            {
                padBuf[i] = i_pDataBuf[remStart + i];
            }

            ret = FLASH_DRV_Program(&flashSSDConfig, i_startAddr + remStart, phraseSize, padBuf);
            if (ret == STATUS_SUCCESS)
            {
                ret = FLASH_DRV_ProgramCheck(&flashSSDConfig, i_startAddr + remStart, phraseSize,
                                             padBuf, &failAddr, 1U);
            }
            retState = (ret == STATUS_SUCCESS);
        }
    }
    else
    {
        ret = FLASH_DRV_Program(&flashSSDConfig, i_startAddr, i_dataLen, i_pDataBuf);
        if (ret == STATUS_SUCCESS)
        {
            ret = FLASH_DRV_ProgramCheck(&flashSSDConfig, i_startAddr, i_dataLen,
                                         i_pDataBuf, &failAddr, 1U);
        }
        retState = (ret == STATUS_SUCCESS);
    }

    EnableAllInterrupts();
    return retState;
}

static bool FLASH_HAL_ReadData(const uint32_t i_startAddr,
                               const uint32_t i_readLen,
                               uint8_t* o_pDataBuf)
{
    for (uint32_t i = 0U; i < i_readLen; i++) {
        o_pDataBuf[i] = *((uint8_t *)i_startAddr + i);
    }
    return true;
}
