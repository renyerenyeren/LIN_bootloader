/*
 * flash_hal.c
 *
 *  Created on: 2026年4月18日
 *      Author: redmiX
 */

//******************************** Includes *********************************//
#include "flash_hal.h"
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
static void InitFlashAPI         (void);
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

static tFlashOptInfo *g_pstFlashOptInfo = NULL;
//******************************** Variables ********************************//
//---------------------------------------------------------------------------//
//******************************** Functions ********************************//

void InitFlash(void)
{
    /* Init flash */
	FLASH_DRV_Init(&Flash_InitConfig0, &flashSSDConfig);

}

/**
 * @brief   注册 Flash 操作函数指针，供上层调用
 * @param   o_pFlashOperateAPI 指向操作结构体的指针，用于填充函数地址
 * @return  true  注册成功（指针非空）
 * @return  false 注册失败（指针为空）
 */
bool FLASH_HAL_RegisterFlashAPI(flash_operate_t *o_pFlashOperateAPI)
{
    //1. 检查输入指针有效性
    if(NULL_PTR == o_pFlashOperateAPI)
    {
        return false;
    }

    //2. 填充各个操作函数指针
    o_pFlashOperateAPI->pf_flash_init    = FLASH_HAL_Init;
    o_pFlashOperateAPI->pf_flash_deinit  = FLASH_HAL_Deinit;
    o_pFlashOperateAPI->pf_eraser_sector = FLASH_HAL_EraseSector;
    o_pFlashOperateAPI->pf_program_data  = FLASH_HAL_WriteData;
    o_pFlashOperateAPI->pf_read_data     = FLASH_HAL_ReadData;

    return true;
}

/**
 * @brief   初始化 Flash 驱动函数表指针（重定位）
 * @details 当 Flash 驱动被下载到 SRAM 后，其内部的 tFlashOptInfo 结构体中的函数指针
 *          是基于编译期固定偏移（0x410）生成的，需要根据实际加载地址修正偏移。
 *          此函数从 flash_hal_Cfg 获取驱动在 SRAM 中的起始地址，遍历结构体每个指针，
 *          减去硬编码偏移再加上实际起始地址，最后将全局指针指向该结构体。
 */
static void InitFlashAPI(void)
{
    uint32_t *tmp = NULL;
    uint32_t flashDriverStartAdd = 0;
    uint32_t flashDriverEndAdd = 0;

    /* 从配置模块获取 Flash 驱动在 SRAM 中的地址范围 */
    FLASH_HAL_GetFlashDriverInfo(&flashDriverStartAdd, &flashDriverEndAdd);

    /* 将起始地址视为 tFlashOptInfo 结构体的首地址 */
    tmp = (uint32_t *)flashDriverStartAdd;

    /* 遍历结构体内的所有成员（每个成员为 4 字节函数指针） */
    for (int i = 0; i < sizeof(tFlashOptInfo) / 4; i++)
    {
        tmp[i] -= 0x410;                        /* 减去编译期固定偏移 */
        tmp[i] += (uint32_t)flashDriverStartAdd; /* 加上实际加载基址 */
    }

    /* 重定位完成，保存全局函数表指针 */
    g_pstFlashOptInfo = (tFlashOptInfo *)flashDriverStartAdd;

    /* 可选：禁用缓存以确保 Flash 操作立即生效（设备相关） */
#ifdef S32K144_SERIES
    //MSCM->OCMDR[0u] |= MSCM_OCMDR_OCM1(0xFu);
    //MSCM->OCMDR[1u] |= MSCM_OCMDR_OCM1(0xFu);
    //MSCM->OCMDR[2u] |= MSCM_OCMDR_OCM1(0xFu);
#endif
}

/**
 * @brief   Flash HAL 层初始化
 * @return  true  初始化成功
 * @return  false 初始化失败
 */
static bool FLASH_HAL_Init(void)
{
#ifndef USE_FLASH_DRIVER
    /* 若未使用静态链接驱动，则执行动态重定位 */
    InitFlashAPI();
#endif

    return true;
}

/**
 * @brief   Flash 硬件反初始化（当前实现为空）
 * @return  始终返回 true
 */
static bool FLASH_HAL_Deinit(void)
{
    //1. 此处可添加必要的去初始化操作（如关闭 Flash 时钟等）
    // FLS_DebugPrintf 注释掉，避免未定义报错
    return true;
}

/**
 * @brief   擦除指定数量的扇区
 * @param   i_startAddr       起始物理地址（必须按扇区对齐）
 * @param   i_noEraseSectors  需要擦除的扇区个数
 * @return  true  擦除成功
 * @return  false 擦除失败（地址未对齐、越界或 Flash 控制器错误）
 */
static bool FLASH_HAL_EraseSector(const uint32_t i_startAddr,
                                  const uint32_t i_noEraseSectors)
{
    if (g_pstFlashOptInfo == NULL)
    {
        return false;
    }

    uint32_t sectorLength = FLASH_HAL_Get1SectorBytes();
    uint32_t length       = i_noEraseSectors * sectorLength;

    status_t ret = g_pstFlashOptInfo->FLASH_EraseSector(&flashSSDConfig,
                        i_startAddr, length);
    return (ret == STATUS_SUCCESS) ? true : false;
}

/**
 * @brief   向 Flash 写入数据（支持非对齐长度）
 * @details 编程最小单位为 8 字节（短语）。若数据长度不是 8 的倍数，
 *          尾部不足部分将用 0xFF 填充后以 8 字节为单位写入。
 *          写入前会关闭全局中断，写入后自动校验。
 * @param   i_startAddr  目标起始物理地址
 * @param   i_dataLen    待写入数据长度（字节）
 * @param   i_pDataBuf   源数据缓冲区指针
 * @return  true  写入并校验成功
 * @return  false 写入或校验失败
 */
static bool FLASH_HAL_WriteData(const uint32_t i_startAddr,
                                const uint32_t i_dataLen,
                                const uint8_t* i_pDataBuf)
{
    if (g_pstFlashOptInfo == NULL)
    {
        return false;
    }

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
        /* 长度未对齐 */
        if (i_dataLen > phraseSize)
        {
            alignedLen = i_dataLen - (i_dataLen & (phraseSize - 1U));
            ret = g_pstFlashOptInfo->FLASH_Program(&flashSSDConfig, i_startAddr, alignedLen, i_pDataBuf);
            if (ret == STATUS_SUCCESS)
            {
                ret = g_pstFlashOptInfo->FLASH_ProgramCheck(&flashSSDConfig, i_startAddr, alignedLen,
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

            ret = g_pstFlashOptInfo->FLASH_Program(&flashSSDConfig, i_startAddr + remStart, phraseSize, padBuf);
            if (ret == STATUS_SUCCESS)
            {
                ret = g_pstFlashOptInfo->FLASH_ProgramCheck(&flashSSDConfig, i_startAddr + remStart, phraseSize,
                                                            padBuf, &failAddr, 1U);
            }
            retState = (ret == STATUS_SUCCESS);
        }
    }
    else
    {
        /* 长度已对齐 */
        ret = g_pstFlashOptInfo->FLASH_Program(&flashSSDConfig, i_startAddr, i_dataLen, i_pDataBuf);
        if (ret == STATUS_SUCCESS)
        {
            ret = g_pstFlashOptInfo->FLASH_ProgramCheck(&flashSSDConfig, i_startAddr, i_dataLen,
                                                        i_pDataBuf, &failAddr, 1U);
        }
        retState = (ret == STATUS_SUCCESS);
    }

    EnableAllInterrupts();
    return retState;
}

/**
 * @brief   从 Flash 读取数据（直接内存读取）
 * @param   i_startAddr  源物理地址
 * @param   i_readLen    要读取的字节数
 * @param   o_pDataBuf   存放读取数据的缓冲区
 * @return  始终返回 true（读取不会失败，除非地址越界，但调用者需保证地址有效）
 */
static bool FLASH_HAL_ReadData(const uint32_t i_startAddr,
                               const uint32_t i_readLen,
                               uint8_t* o_pDataBuf)
{
    for (uint32_t i = 0U; i < i_readLen; i++)
    {
        o_pDataBuf[i] = *((uint8_t *)i_startAddr + i);
    }
    return true;
}