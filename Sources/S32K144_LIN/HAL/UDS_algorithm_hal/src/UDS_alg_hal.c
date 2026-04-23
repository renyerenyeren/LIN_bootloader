/*
 * UDS_alg_hal.c
 *
 *  Created on: 2026年4月22日
 *      Author: redmiX
 */

//******************************** Includes *********************************//
#include "UDS_alg_hal.h"
#include "timer_hal.h"
#include "AES.h"
//******************************** Includes *********************************//
//---------------------------------------------------------------------------//
//******************************** Defines **********************************//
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
 * @brief AES 加解密固定密钥
 * @details 默认密钥值，长度16字节（128位）
 */
const static uint8_t gs_aKey[] = {
    0x00u, 0x01u, 0x02u, 0x03u, 0x04u, 0x05u, 0x06u, 0x07u,
    0x08u, 0x09u, 0x0au, 0x0bu, 0x0cu, 0x0du, 0x0eu, 0x0fu
}; 

#ifdef EN_ALG_SW
/**
 * @brief 软件定时器计数值
 * @details 用于配合硬件定时器产生更分散的随机数种子
 */
static uint32_t gs_UDS_SWTimerTickCnt;
#endif
//******************************** Variables ********************************//
//---------------------------------------------------------------------------//
//******************************** Functions ********************************//

/**
 * @brief 初始化 UDS 算法硬件抽象层
 */
void UDS_ALG_HAL_Init(void)
{
    //1. 当前软件实现无显式初始化操作，预留接口
}

/**
 * @brief 反初始化 UDS 算法硬件抽象层
 */
void UDS_ALG_HAL_Deinit(void)
{
    //1. 当前软件实现无显式反初始化操作，预留接口
}

/**
 * @brief AES 加密数据
 * @param i_pPlainText 明文数据缓冲区指针
 * @param i_dataLen 数据长度
 * @param o_pCipherText 密文输出缓冲区指针
 * @return 加密状态 (TRUE 成功 / FALSE 失败)
 */
bool UDS_ALG_HAL_EncryptData(const uint8_t *i_pPlainText, const uint32_t i_dataLen, uint8_t *o_pCipherText)
{
    //1. 初始化返回值为 FALSE
    bool ret = false;

    //2. 如果启用了软件加密算法，执行加密
#ifdef EN_ALG_SW
    //2.1 调用底层 AES 加密函数
    aes((int8_t *)i_pPlainText, i_dataLen, (int8_t *)&gs_aKey[0], (int8_t *)o_pCipherText);
    //2.2 注意：原实现未根据加密结果设置 ret = TRUE，保留原样
#endif

    //3. 返回加密状态
    return ret;
}

/**
 * @brief AES 解密数据
 * @param i_pCipherText 密文数据缓冲区指针
 * @param i_dataLen 数据长度
 * @param o_pPlainText 明文输出缓冲区指针
 * @return 解密状态 (TRUE 成功 / FALSE 失败)
 */
bool UDS_ALG_HAL_DecryptData(const uint8_t *i_pCipherText, const uint32_t i_dataLen, uint8_t *o_pPlainText)
{
    //1. 初始化返回值为 FALSE
    bool ret = false;

    //2. 如果启用了软件解密算法，执行解密
#ifdef EN_ALG_SW
    //2.1 调用底层 AES 解密函数
    deAes((int8_t *)i_pCipherText, i_dataLen, (int8_t *)&gs_aKey[0], (int8_t *)o_pPlainText);	
    //2.2 注意：原实现未根据解密结果设置 ret = TRUE，保留原样
#endif

    //3. 返回解密状态
    return ret;
}

/**
 * @brief 生成指定长度的随机数
 * @param i_needRandomDataLen 需要的随机数长度
 * @param o_pRandomDataBuf 随机数输出缓冲区指针
 * @return 生成状态 (TRUE 成功 / FALSE 失败)
 */
bool UDS_ALG_HAL_GetRandom(const uint32_t i_needRandomDataLen, uint8_t *o_pRandomDataBuf)
{
    //1. 变量定义与初始化
    bool ret = true;
    uint8_t index = 0u;
    uint8_t *pRandomTmp = NULL;
    //1.1 利用栈地址和定时器计数构造初始随机种子
    uint32_t random = (uint32_t)&index;

    //2. 参数有效性检查
    if((0u == i_needRandomDataLen) || (NULL == o_pRandomDataBuf))
    {
        ret = false;
    }

    //3. 如果启用了软件随机数生成
#ifdef EN_ALG_SW
#if 1
    //3.1 获取硬件定时器计数并与软件定时器计数组合成种子
    random = TIMER_HAL_GetRandomSeed();
    random |= (gs_UDS_SWTimerTickCnt << 16u);
    //3.2 初始化伪随机数种子
    fsl_srand(random);

    //3.3 循环填充随机数缓冲区
    if(true == ret)
    {		
        pRandomTmp = (uint8_t *)&random;
        
        for(index = 0u; index < i_needRandomDataLen; index++)
        {
            //3.3.1 每生成4个字节后，重新获取新的随机数
            if(((index & 0x03u) == 0x03u))
            {
                random = fsl_rand();
            }
            
            //3.3.2 按字节拷贝到输出缓冲区
            o_pRandomDataBuf[index] = pRandomTmp[index & 0x03];
        }
    }
#else
    //4. 备用方案：生成简单的序列值（非真随机，仅用于测试）
    random = 0u;
    for(index = 0; index < i_needRandomDataLen; index++)
    {
        o_pRandomDataBuf[index] = random;
        random += 0x11u;
    }
#endif
#endif

    //5. 返回生成结果状态
    return ret;
}

/**
 * @brief 增加软件定时器计数值
 * @details 通常由定时中断服务调用，为随机数生成提供时间因子
 */
void UDS_ALG_HAL_AddSWTimerTickCnt(void)
{
    //1. 如果启用了软件算法功能，累加软件计数器
#ifdef EN_ALG_SW
    gs_UDS_SWTimerTickCnt++;
#endif
}