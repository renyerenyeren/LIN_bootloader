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
 * @brief   Flash 硬件初始化
 * @return  true  初始化成功
 * @return  false 初始化失败
 */
static bool FLASH_HAL_Init(void)
{
    //1. 调用驱动层初始化接口，传入配置和全局配置结构体
    status_t ret = FLASH_DRV_Init(&Flash_InitConfig0, &flashSSDConfig);
    //2. 将驱动返回状态转换为 bool 值
    return (ret == STATUS_SUCCESS) ? true : false;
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
    //1. 获取单个扇区大小（字节）
    uint32_t sectorLength = FLASH_HAL_Get1SectorBytes();
    //2. 计算总擦除长度
    uint32_t length       = i_noEraseSectors * sectorLength;
    //3. 调用驱动层扇区擦除函数
    status_t ret = FLASH_DRV_EraseSector(&flashSSDConfig, i_startAddr, length);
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
 * @return  true  写入并校验成功
 * @return  false 写入或校验失败
 */
static bool FLASH_HAL_WriteData(const uint32_t i_startAddr,
                                const uint32_t i_dataLen,
                                const uint8_t* i_pDataBuf)
{
    bool     retState     = false;   // 最终返回状态
    status_t ret;                    // 驱动 API 返回值
    uint32_t failAddr;               // 校验失败地址（暂未使用）
    const uint32_t phraseSize = 8U;  // 编程短语大小（字节）
    uint8_t  padBuf[phraseSize];     // 填充缓冲区
    uint32_t alignedLen = 0U;        // 按短语对齐的长度（向下取整）

    //1. 初始化填充缓冲区为全 0xFF（擦除态默认值）
    memset(padBuf, 0xFF, phraseSize);
    //2. 禁止全局中断，保证 Flash 命令序列连续执行
    DisableAllInterrupts();

    //3. 判断数据长度是否为短语大小的整数倍
    if (i_dataLen & (phraseSize - 1U))
    {
        //3.1 数据长度未对齐（存在不足一个短语的尾部）
        if (i_dataLen > phraseSize)
        {
            //3.1.1 计算对齐部分的长度（向下取整到短语整数倍）
            alignedLen = i_dataLen - (i_dataLen & (phraseSize - 1U));
            //3.1.2 编程对齐部分（完整短语）
            ret = FLASH_DRV_Program(&flashSSDConfig, i_startAddr, alignedLen, i_pDataBuf);
            if (ret == STATUS_SUCCESS)
            {
                //3.1.3 校验对齐部分的数据
                ret = FLASH_DRV_ProgramCheck(&flashSSDConfig, i_startAddr, alignedLen,
                                             i_pDataBuf, &failAddr, 1U);
            }
            retState = (ret == STATUS_SUCCESS);
        }

        //3.2 处理尾部不足一个短语的数据
        //    条件：要么对齐部分写入成功，要么总长度本身就不足一个短语
        if (retState || (i_dataLen <= phraseSize))
        {
            //3.2.1 计算尾部数据的起始偏移和长度
            uint32_t remStart = (i_dataLen > phraseSize) ? alignedLen : 0U;
            uint32_t remLen   = i_dataLen - remStart;
            //3.2.2 将尾部数据拷贝到填充缓冲区的前 remLen 个字节（剩余保持 0xFF）
            for (uint32_t i = 0U; i < remLen; i++)
            {
                padBuf[i] = i_pDataBuf[remStart + i];
            }

            //3.2.3 以完整短语（8 字节）为单位编程，实际有效数据为前 remLen 字节
            ret = FLASH_DRV_Program(&flashSSDConfig, i_startAddr + remStart, phraseSize, padBuf);
            if (ret == STATUS_SUCCESS)
            {
                //3.2.4 校验整个短语（包括填充部分）
                ret = FLASH_DRV_ProgramCheck(&flashSSDConfig, i_startAddr + remStart, phraseSize,
                                             padBuf, &failAddr, 1U);
            }
            retState = (ret == STATUS_SUCCESS);
        }
    }
    else
    {
        //3.3 数据长度已对齐（是短语大小的整数倍），直接一次性编程
        ret = FLASH_DRV_Program(&flashSSDConfig, i_startAddr, i_dataLen, i_pDataBuf);
        if (ret == STATUS_SUCCESS)
        {
            //3.3.1 编程后校验所有数据
            ret = FLASH_DRV_ProgramCheck(&flashSSDConfig, i_startAddr, i_dataLen,
                                         i_pDataBuf, &failAddr, 1U);
        }
        retState = (ret == STATUS_SUCCESS);
    }

    //4. 恢复全局中断
    EnableAllInterrupts();
    return retState;
}

/**
 * @brief   从 Flash 读取数据（直接内存读取，无需命令）
 * @param   i_startAddr  源物理地址
 * @param   i_readLen    要读取的字节数
 * @param   o_pDataBuf   存放读取数据的缓冲区
 * @return  始终返回 true（读取不会失败，除非地址越界，但调用者需保证地址有效）
 */
static bool FLASH_HAL_ReadData(const uint32_t i_startAddr,
                               const uint32_t i_readLen,
                               uint8_t* o_pDataBuf)
{
    //1. 逐字节从 Flash 地址拷贝到输出缓冲区
    for (uint32_t i = 0U; i < i_readLen; i++) 
    {
        o_pDataBuf[i] = *((uint8_t *)i_startAddr + i);
    }
    return true;
}