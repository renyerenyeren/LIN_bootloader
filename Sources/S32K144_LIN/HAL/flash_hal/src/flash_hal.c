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
/**
 * @brief  Flash 用户默认配置（基地址与容量）
 * @note  该结构体定义了 PFlash、DFlash 和 EERAM 的物理起始地址及大小，
 *        由 FLASH_DRV_Init() 读取并填充至运行时配置 flashSSDConfig。
 *        地址值与分区信息基于 S32K14x 默认存储器映射设定。
 */
static const flash_user_config_t Flash_InitConfig0 =
{
    .PFlashBase = 0x00000000U,
    .PFlashSize = 0x00080000U,
    .DFlashBase = 0x10000000U,
    .EERAMBase  = 0x14000000U,
    .CallBack   = NULL_CALLBACK
};

/**
 * @brief  Flash 运行时配置结构体
 * @note  由 FLASH_DRV_Init() 根据用户配置和芯片寄存器（如 SIM->FCFG1）动态填充，
 *        包含实际的 PFlash/DFlash 大小、EEPROM 备份区容量及操作回调。
 *        所有后续 Flash 操作（擦除、写入、校验）均依赖此结构体中的参数。
 */
static flash_ssd_config_t flashSSDConfig;

/**
 * @brief  指向 Flash 驱动函数表的全局指针
 * @note   Flash 驱动代码位于独立的地址段，其操作函数以偏移量形式存储。
 *         InitFlashAPI() 会获取驱动基址并重定位该表中的所有函数指针，
 *         g_pstFlashOptInfo 即指向重定位后的函数表，供 HAL 层调用底层驱动。
 */
static tFlashOptInfo *g_pstFlashOptInfo = NULL;
//******************************** Variables ********************************//
//---------------------------------------------------------------------------//
//******************************** Functions ********************************//

/**
 * @brief   初始化 Flash 硬件驱动配置
 * @details 调用底层 Flash 驱动初始化函数，将用户默认配置（Flash_InitConfig0）
 *          填充到运行时配置结构体 flashSSDConfig 中，完成 PFlash/DFlash 基址、
 *          大小及分区信息的设置。
 * @note    该函数应在任何 Flash 擦写操作前调用。
 * @return  void
 */
void InitFlash(void)
{
    //1. 调用底层驱动初始化函数
    FLASH_DRV_Init(&Flash_InitConfig0, &flashSSDConfig);
}

/**
 * @brief   注册 Flash 操作函数指针，供上层调用
 * @param   o_pFlashOperateAPI  指向操作结构体的指针，用于填充函数地址
 * @return  true   注册成功（指针非空）
 * @return  false  注册失败（指针为空）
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
 * @return  void
 */
static void InitFlashAPI(void)
{
    uint32_t *tmp = NULL;
    uint32_t flashDriverStartAdd = 0;
    uint32_t flashDriverEndAdd = 0;

    //1. 从配置模块获取 Flash 驱动在 SRAM 中的地址范围
    FLASH_HAL_GetFlashDriverInfo(&flashDriverStartAdd, &flashDriverEndAdd);

    //2. 将起始地址视为 tFlashOptInfo 结构体的首地址
    tmp = (uint32_t *)flashDriverStartAdd;

    //3. 遍历结构体内的所有成员（每个成员为 4 字节函数指针）
    for (int i = 0; i < sizeof(tFlashOptInfo) / 4; i++)
    {
        //3.1 减去编译期固定偏移，加上实际加载基址
        tmp[i] -= 0x410;
        tmp[i] += (uint32_t)flashDriverStartAdd;
    }

    //4. 重定位完成，保存全局函数表指针
    g_pstFlashOptInfo = (tFlashOptInfo *)flashDriverStartAdd;

    //5. 可选：禁用缓存以确保 Flash 操作立即生效（设备相关）
#ifdef S32K144_SERIES
    //MSCM->OCMDR[0u] |= MSCM_OCMDR_OCM1(0xFu);
    //MSCM->OCMDR[1u] |= MSCM_OCMDR_OCM1(0xFu);
    //MSCM->OCMDR[2u] |= MSCM_OCMDR_OCM1(0xFu);
#endif
}

/**
 * @brief   Flash HAL 层初始化
 * @return  true   初始化成功
 * @return  false  初始化失败
 */
static bool FLASH_HAL_Init(void)
{
#ifndef USE_FLASH_DRIVER
    //1. 若未使用静态链接驱动，则执行动态重定位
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
 * @return  true   擦除成功
 * @return  false  擦除失败（地址未对齐、越界或 Flash 控制器错误）
 */
static bool FLASH_HAL_EraseSector(const uint32_t i_startAddr,
                                  const uint32_t i_noEraseSectors)
{
    //1. 检查全局函数表指针是否有效
    if (g_pstFlashOptInfo == NULL)
    {
        return false;
    }

    //2. 计算擦除总长度（扇区大小 × 扇区数量）
    uint32_t sectorLength = FLASH_HAL_Get1SectorBytes();
    uint32_t length       = i_noEraseSectors * sectorLength;

    //3. 调用底层擦除函数
    status_t ret = g_pstFlashOptInfo->FLASH_EraseSector(&flashSSDConfig,
                        i_startAddr, length);
    
    //4. 返回操作结果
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
 * @return  true   写入并校验成功
 * @return  false  写入或校验失败
 */
static bool FLASH_HAL_WriteData(const uint32_t i_startAddr,
                                const uint32_t i_dataLen,
                                const uint8_t* i_pDataBuf)
{
    //1. 检查全局函数表指针是否有效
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

    //2. 初始化填充缓冲区为 0xFF
    memset(padBuf, 0xFF, phraseSize);
    
    //3. 关闭全局中断，防止写入过程被打断
    DisableAllInterrupts();

    //4. 判断数据长度是否为 8 字节对齐
    if (i_dataLen & (phraseSize - 1U))
    {
        //4.1 长度未对齐处理
        if (i_dataLen > phraseSize)
        {
            //4.1.1 先写入对齐部分（向下取整到 8 的倍数）
            alignedLen = i_dataLen - (i_dataLen & (phraseSize - 1U));
            ret = g_pstFlashOptInfo->FLASH_Program(&flashSSDConfig, i_startAddr, alignedLen, i_pDataBuf);
            
            //4.1.2 对齐部分写入校验
            if (ret == STATUS_SUCCESS)
            {
                ret = g_pstFlashOptInfo->FLASH_ProgramCheck(&flashSSDConfig, i_startAddr, alignedLen,
                                                            i_pDataBuf, &failAddr, 1U);
            }
            retState = (ret == STATUS_SUCCESS);
        }

        //4.2 处理尾部剩余字节（或整个数据长度小于 8 字节的情况）
        if (retState || (i_dataLen <= phraseSize))
        {
            //4.2.1 确定剩余数据的起始偏移和长度
            uint32_t remStart = (i_dataLen > phraseSize) ? alignedLen : 0U;
            uint32_t remLen   = i_dataLen - remStart;
            
            //4.2.2 将剩余数据拷贝到填充缓冲区
            for (uint32_t i = 0U; i < remLen; i++)
            {
                padBuf[i] = i_pDataBuf[remStart + i];
            }

            //4.2.3 写入填充后的 8 字节数据
            ret = g_pstFlashOptInfo->FLASH_Program(&flashSSDConfig, i_startAddr + remStart, phraseSize, padBuf);
            
            //4.2.4 写入校验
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
        //4.3 长度已对齐，直接写入全部数据
        ret = g_pstFlashOptInfo->FLASH_Program(&flashSSDConfig, i_startAddr, i_dataLen, i_pDataBuf);
        
        //4.4 写入校验
        if (ret == STATUS_SUCCESS)
        {
            ret = g_pstFlashOptInfo->FLASH_ProgramCheck(&flashSSDConfig, i_startAddr, i_dataLen,
                                                        i_pDataBuf, &failAddr, 1U);
        }
        retState = (ret == STATUS_SUCCESS);
    }

    //5. 恢复全局中断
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
    //1. 逐字节从绝对地址读取数据
    for (uint32_t i = 0U; i < i_readLen; i++)
    {
        o_pDataBuf[i] = *((uint8_t *)i_startAddr + i);
    }
    return true;
}