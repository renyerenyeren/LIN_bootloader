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
    {0x1FFF8000u, 0x1FFF8800u},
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

/**
 * @brief   检查应用 A/B 配置的 Flash 块地址是否均按扇区对齐
 * @return  true  所有块起始/结束地址均对齐到扇区边界
 * @return  false 存在未对齐的块地址
 */
bool FLASH_HAL_APPAddrCheck(void)
{
    //1. 获取扇区大小掩码（例如 4096-1 = 0xFFF）
    const uint32_t flashAddrLowByte = (SECTOR_LEN) - 1u;
    BlockInfo_t *pBlockInfo = NULL_PTR;
    uint32_t item = 0;

    //2. 获取应用 A 的块配置
    if(TRUE == FLASH_HAL_GetFlashConfigInfo(APP_A_TYPE, &pBlockInfo, &item))
    {
        //2.1 遍历所有块，检查起止地址是否对齐
        while(item)
        {
            if((pBlockInfo->xBlockStartLogicalAddr & flashAddrLowByte) ||
               (pBlockInfo->xBlockEndLogicalAddr   & flashAddrLowByte))
            {
                //2.1.1 任一地址未对齐则返回失败
                return FALSE;
            }
            item--;
            pBlockInfo++;
        }
    }
#ifdef EN_SUPPORT_APP_B
    //3. 若支持应用 B，同样检查其块配置
    if (TRUE == FLASH_HAL_GetFlashConfigInfo(APP_B_TYPE, &pBlockInfo, &item))
    {
        while (item)
        {
            if((pBlockInfo->xBlockStartLogicalAddr & flashAddrLowByte) ||
               (pBlockInfo->xBlockEndLogicalAddr   & flashAddrLowByte))
            {
                return FALSE;
            }
            item--;
            pBlockInfo++;
        }
    }
#endif

    //4. 所有检查通过
    return TRUE;
}

/**
 * @brief   获取指定应用类型的 Flash 块配置数组
 * @param   i_appType     应用类型
 * @param   o_ppBlockInfo 输出：指向块信息数组的指针
 * @param   o_pItemLen    输出：数组元素个数
 * @return  true  成功获取
 * @return  false 应用类型无效
 */
bool FLASH_HAL_GetFlashConfigInfo(const tAPPType i_appType, 
                                  BlockInfo_t** o_ppBlockInfo, 
                                  uint32_t* o_pItemLen)
{
    bool ret = false;

    //1. 根据应用类型返回对应的全局配置数组
    if(APP_A_TYPE == i_appType)
    {
        *o_ppBlockInfo = (BlockInfo_t *)gs_astBlockNumA;
        *o_pItemLen = gs_blockNumA;
        ret = true;
    }

#ifdef EN_SUPPORT_APP_B   
    else if(APP_B_TYPE == i_appType)
    {
        *o_ppBlockInfo = (BlockInfo_t *)gs_astBlockNumB;
        *o_pItemLen = gs_blockNumB;
        ret = true;
    }
#endif

    return ret;
}

/**
 * @brief   获取指定应用类型第一个块的信息（起始地址和总大小）
 * @param   i_appType           应用类型
 * @param   o_pAppInfoStartAddr 输出：应用起始逻辑地址
 * @param   o_pBlockSize        输出：应用占用总字节数
 * @return  true  成功获取
 * @return  false 应用类型无效
 */
bool FLASH_HAL_GetAPPInfo(const tAPPType i_appType, 
                          uint32_t* o_pAppInfoStartAddr, 
                          uint32_t* o_pBlockSize)
{
    bool ret = false;

    if(APP_A_TYPE == i_appType)
    {
        *o_pAppInfoStartAddr = gs_astBlockNumA[0].xBlockStartLogicalAddr;
        *o_pBlockSize = gs_astBlockNumA[0u].xBlockEndLogicalAddr 
            - gs_astBlockNumA[0u].xBlockStartLogicalAddr;
        ret = true;
    }

#ifdef EN_SUPPORT_APP_B  
    else if(APP_B_TYPE == i_appType)
    {
        *o_pAppInfoStartAddr = gs_astBlockNumB[0].xBlockStartLogicalAddr;
        *o_pBlockSize = gs_astBlockNumB[0u].xBlockEndLogicalAddr 
        - gs_astBlockNumB[0u].xBlockStartLogicalAddr;
        ret = true;
    }
#endif

    return ret;
}

/**
 * @brief   计算从指定地址开始、覆盖给定长度所需的扇区数量
 * @param   i_startFlashAddr 起始地址
 * @param   i_len            数据长度（字节）
 * @return  覆盖该范围最少需要的扇区个数
 * @note    考虑了起始地址非对齐和跨扇区边界的情况
 */
uint32_t FLASH_HAL_GetFlashLengthToSectors(const uint32_t i_startFlashAddr,
                                           const uint32_t i_len)
{
    const uint32_t mask = SECTOR_LEN - 1u;
    uint32_t aligned_start = i_startFlashAddr & ~mask;
    uint32_t end_addr = i_startFlashAddr + i_len;
    uint32_t total_bytes = end_addr - aligned_start;
    return (total_bytes + mask) / SECTOR_LEN;
}

/**
 * @brief   获取 Flash 驱动本身的存储区域信息
 * @param   o_pFlashDriverAddrStart 输出：驱动起始地址
 * @param   o_pFlashDriverEndAddr   输出：驱动结束地址（不包含）
 * @return  操作状态
 */
bool FLASH_HAL_GetFlashDriverInfo(uint32_t* o_pFlashDriverAddrStart,
                                  uint32_t* o_pFlashDriverEndAddr)
{
    //1. 参数有效性检验
    if(NULL_PTR == o_pFlashDriverAddrStart ||
       NULL_PTR == o_pFlashDriverEndAddr)
    {
        return false;
    }

    //2. 返回静态配置的驱动块信息
    *o_pFlashDriverAddrStart = gs_astFlashDriverBlock[0u].xBlockStartLogicalAddr;
    *o_pFlashDriverEndAddr = gs_astFlashDriverBlock[0u].xBlockEndLogicalAddr;

    return TRUE;
}
  
/**
 * @brief   获取复位向量处理的配置参数
 * @param   o_pIsEnableWriteResetHandlerInFlash 输出：是否允许写入复位向量
 * @param   o_pResetHanderOffset                输出：复位向量在向量表中的偏移
 * @param   o_pResetHandlerLength               输出：复位向量存储长度
 */
void FLASH_HAL_GetRestHanlderInfo(bool* o_pIsEnableWriteResetHandlerInFlash, 
                                  uint32_t* o_pResetHanderOffset, 
                                  uint32_t* o_pResetHandlerLength) 
{
    //1. 参数有效性检验
    if(NULL_PTR == o_pIsEnableWriteResetHandlerInFlash ||
       NULL_PTR == o_pResetHanderOffset                ||
       NULL_PTR == o_pResetHandlerLength)
    {
        return false;
    }

     //2. 返回宏定义配置
    *o_pIsEnableWriteResetHandlerInFlash = EN_WRITE_RESET_HANDLER_IN_FLASH;
    *o_pResetHanderOffset = APP_VECTOR_TABLE_OFFSET + RESET_HANDLE_OFFSET;
    *o_pResetHandlerLength = RESET_HANDLER_ADDR_LEN;
}   

/**
 * @brief   获取复位向量在 Flash 中的存储偏移地址
 * @return  偏移量（字节，相对于应用起始地址）
 */
uint32_t FLASH_HAL_GetStorageRestHandlerAddr(void)
{
    return APP_VECTOR_TABLE_OFFSET + RESET_HANDLE_OFFSET;
}

/**
 * @brief   查询是否允许将复位向量写入 Flash
 * @return  true  允许
 * @return  false 禁止
 */
bool FLASH_HAL_IsEnableStorageResetHandlerInFlash(void)
{
    return EN_WRITE_RESET_HANDLER_IN_FLASH;
}

/**
 * @brief   获取复位向量地址的存储长度
 * @return  长度（字节）
 */
uint32_t FLASH_HAL_GetResetHandlerLen(void)
{
    return RESET_HANDLER_ADDR_LEN;
}

/**
 * @brief   获取配置的核心数量
 * @return  核心数量（CORE_NO 宏定义）
 */
uint32_t FLASH_HAL_GetConfigCoreNo(void)
{
    return CORE_NO;
}

/**
 * @brief   获取指定核心和应用的镜像地址
 * @param   i_appType     应用类型（APP_A_TYPE / APP_B_TYPE）
 * @param   i_coreNo      核心索引
 * @param   o_pMirrorAddr 输出：镜像地址
 * @return  true  成功获取
 * @return  false 参数无效或未配置
 */
bool FLASH_HAL_GetMultiCoreMirrorAddr(const tAPPType i_appType, 
                                      const uint32_t i_coreNo, 
                                      uint32_t* o_pMirrorAddr)
{
    bool ret = false;

#if (CORE_NO >= 1)
    // 1. 处理应用 A 的镜像地址
    if((APP_A_TYPE == i_appType) &&
       (i_coreNo <= CORE_NO))
    {
        *o_pMirrorAddr = gs_astMultiCoreAPPRemapInfo[i_coreNo].imageAMirrorAddr;
        ret = true;
    }

#ifdef EN_SUPPORT_APP_B
    //2. 处理应用 B 的镜像地址
    else if ((APP_B_TYPE == i_appType) && 
             (i_coreNo < CORE_NO))
    {
        *o_pMirrorAddr = gs_astMultiCoreAPPRemapInfo[i_coreNo].imageBMirrorAddr;
        ret = TRUE;
    }
#endif

#endif

    return ret;
}

/**
 * @brief   获取指定核心和应用的 Remap 地址
 * @param   i_appType     应用类型
 * @param   i_coreNo      核心索引
 * @param   o_pReampAddr  输出：Remap 地址
 * @return  true  成功获取
 * @return  false 参数无效或未配置
 */
bool FLASH_HAL_GetMultiCoreRemapAddr(const tAPPType i_appType, 
                                     const uint32_t i_coreNo, 
                                     uint32_t* o_pReampAddr)
{
    bool ret = false;

#if (CORE_NO >= 1)
    //1. 处理应用 A 的 Remap 地址
    if ((APP_A_TYPE == i_appType) && (i_coreNo < CORE_NO))
    {
        *o_pReampAddr = gs_astMultiCoreAPPRemapInfo[i_coreNo].remapAppAddr;
        ret = true;
    }

#ifdef EN_SUPPORT_APP_B
    //2. 处理应用 B 的 Remap 地址（与应用 A 共用同一 Remap 地址）
    else if ((APP_B_TYPE == i_appType) && (i_coreNo < CORE_NO))
    {
        *o_pReampAddr = gs_astMultiCoreAPPRemapInfo[i_coreNo].remapAppAddr;
        result = true;
    }
#endif

#endif

    return ret;
}

/**
 * @brief   逻辑地址转物理地址
 * @param   i_logicalAddr 逻辑地址
 * @return  对应的物理地址
 * @note    本实现中逻辑地址与物理地址相同，未做映射
 */
uint32_t FLASH_HAL_LogicalToPhysicalAddr(const uint32_t i_logicalAddr)
{
    //1. 直接返回输入值（无地址转换）
    return i_logicalAddr;
}

/**
 * @brief   物理地址转逻辑地址
 * @param   i_globalAddr 物理地址
 * @return  对应的逻辑地址
 */
uint32_t FLASH_HAL_PhysicalToLogicalAddr(const uint32_t i_globalAddr)
{
    //1. 直接返回输入值（无地址转换）
    return i_globalAddr;
}

/**
 * @brief   获取擦除一个 Flash 扇区所需的最大时间（毫秒）
 * @return  最大擦除时间（ms）
 */
uint32_t FLASH_HAL_GetEraseFlashASectorMaxTimeMs(void)
{
    return MAX_ERASE_SECTOR_FLASH_MS;
}

/**
 * @brief   获取指定应用类型所占用的总扇区数
 * @param   i_appType 应用类型
 * @return  扇区总数
 */
uint32_t FLASH_HAL_GetTotalSectors(const tAPPType i_appType)
{
    uint32_t sectors = 0;
    BlockInfo_t *pBlockInfo = NULL_PTR;
    uint32_t itemNo = 0;
    uint32_t flashLength = 0;
    uint32_t index = 0;

    //1. 获取该应用的 Flash 块配置
    if(true == FLASH_HAL_GetFlashConfigInfo(i_appType, &pBlockInfo, &itemNo))
    {
        //1.1 遍历每个块，累加每个块覆盖的扇区数
        for (index = 0u; index < itemNo; index++)
        {
            flashLength = pBlockInfo[index].xBlockEndLogicalAddr 
                - pBlockInfo[index].xBlockStartLogicalAddr;
            sectors += FLASH_HAL_GetFlashLengthToSectors(
                pBlockInfo[index].xBlockStartLogicalAddr, 
                flashLength);
        }
    }

    return sectors;
}

/**
 * @brief   根据扇区序号获取对应的 Flash 物理起始地址
 * @param   i_appType    应用类型
 * @param   i_secotrNo   扇区序号（从 0 开始）
 * @param   o_pFlashAddr 输出：扇区起始物理地址
 * @return  true  序号有效
 * @return  false 序号越界或应用类型无效
 */
bool FLASH_HAL_SectorNumberToFlashAddress(const tAPPType i_appType, 
                                          const uint32_t i_secotrNo, 
                                          uint32_t* o_pFlashAddr)
{
    bool ret = false;
    BlockInfo_t *pBlockInfo = NULL_PTR;
    uint32_t itemNo = 0;
    uint32_t totalSector = 0;
    uint32_t index = 0;

    uint32_t sectorsTmp = 0u;
    const uint32_t flashAddrLowByte = (SECTOR_LEN) - 1u;
    uint32_t flashAddrTmp = 0u;

    //1. 获取应用对应的 Flash 块配置
    if (false == FLASH_HAL_GetFlashConfigInfo(i_appType, &pBlockInfo, &itemNo))
    {
        return false;
    }

    //2. 扇区序号有效性校验
    totalSector = FLASH_HAL_GetTotalSectors(i_appType);
    if (i_secotrNo >= totalSector)
    {
        return false;
    }

    //3. 遍历所有配置块，寻找匹配的扇区序号
    while (index < itemNo)
    {
        //3.1 将块起始地址向下对齐至扇区边界
        uint32_t startOffset = pBlockInfo[index].xBlockStartLogicalAddr & flashAddrLowByte;
        flashAddrTmp = pBlockInfo[index].xBlockStartLogicalAddr - startOffset;

        //3.2 在当前块内按扇区大小步进，匹配扇区序号
        while (flashAddrTmp < pBlockInfo[index].xBlockEndLogicalAddr)
        {
            //3.2.1 当前计数值与目标序号一致，返回扇区物理地址
            if (sectorsTmp == i_secotrNo)
            {
                *o_pFlashAddr = flashAddrTmp;
                ret = true;
                break;
            }

            //3.2.2 未匹配则移动到下一个扇区，并递增计数值
            flashAddrTmp += SECTOR_LEN;
            sectorsTmp++;
        }

        //3.3 已找到目标扇区，退出外层循环
        if (true == ret)
        {
            break;
        }

        //3.4 继续检查下一个 Flash 块
        index++;
    }

    return ret;
}

/**
 * @brief   获取单个扇区的字节大小
 * @return  扇区大小（字节）
 */
uint32_t FLASH_HAL_Get1SectorBytes(void)
{
    return SECTOR_LEN;
}