/*
 * AES.c
 *
 *  Created on: 2026年4月22日
 *      Author: redmiX
 */

//******************************** Includes *********************************//
#include "AES.h"
#ifdef EN_ALG_SW

//******************************** Includes *********************************//
//---------------------------------------------------------------------------//
//******************************** Defines **********************************//
//******************************** Defines **********************************//
//---------------------------------------------------------------------------//
//******************************** Macros ***********************************//
//******************************** Macros ***********************************//
//---------------------------------------------------------------------------//
//******************************** 函数声明   *********************************//
static int32_t getLeft4Bit(int32_t num);
static int32_t getRight4Bit(int32_t num);
static int32_t getNumFromSBox(int32_t index);
static int32_t getNumFromInvSBox(int32_t index);
static int32_t getIntFromChar(int8_t c);
static void convertToIntArray(int8_t *str, int32_t pa[4][4]);
static int32_t getWordFromStr(int8_t *str);
static void splitIntToArray(int32_t num, int32_t array[4]);
static void leftLoop4int(int32_t array[4], int32_t step);
static void rightLoop4int(int32_t array[4], int32_t step);
static int32_t mergeArrayToInt(int32_t array[4]);
static int32_t T(int32_t num, int32_t round);
static void extendKey(int8_t *key);
static void addRoundKey(int32_t array[4][4], int32_t round);
static void subBytes(int32_t array[4][4]);
static void shiftRows(int32_t array[4][4]);
static int32_t GFMul2(int32_t s);
static int32_t GFMul3(int32_t s);
static int32_t GFMul4(int32_t s);
static int32_t GFMul8(int32_t s);
static int32_t GFMul9(int32_t s);
static int32_t GFMul11(int32_t s);
static int32_t GFMul12(int32_t s);
static int32_t GFMul13(int32_t s);
static int32_t GFMul14(int32_t s);
static int32_t GFMul(int32_t n, int32_t s);
static void mixColumns(int32_t array[4][4]);
static void convertArrayToStr(int32_t array[4][4], int8_t *str);
static int32_t checkKeyLen(int32_t len);
static void deSubBytes(int32_t array[4][4]);
static void deShiftRows(int32_t array[4][4]);
static void deMixColumns(int32_t array[4][4]);
static void addRoundTowArray(int32_t aArray[4][4], int32_t bArray[4][4]);
static void getArrayFrom4W(int32_t i, int32_t array[4][4]);
//******************************** 函数声明   *********************************//
//---------------------------------------------------------------------------//
//******************************** Variables ********************************//
/**
 * @brief AES 加密标准 S 盒 (SubBytes 变换表)
 * @details 16x16 固定查找表，用于 AES 加密字节代换操作
 */
static const int32_t AES_S_BOX[16][16] = {
	{0x63, 0x7c, 0x77, 0x7b, 0xf2, 0x6b, 0x6f, 0xc5, 0x30, 0x01, 0x67, 0x2b, 0xfe, 0xd7, 0xab, 0x76,},
	{0xca, 0x82, 0xc9, 0x7d, 0xfa, 0x59, 0x47, 0xf0, 0xad, 0xd4, 0xa2, 0xaf, 0x9c, 0xa4, 0x72, 0xc0,},
	{0xb7, 0xfd, 0x93, 0x26, 0x36, 0x3f, 0xf7, 0xcc, 0x34, 0xa5, 0xe5, 0xf1, 0x71, 0xd8, 0x31, 0x15,},
	{0x04, 0xc7, 0x23, 0xc3, 0x18, 0x96, 0x05, 0x9a, 0x07, 0x12, 0x80, 0xe2, 0xeb, 0x27, 0xb2, 0x75,},
	{0x09, 0x83, 0x2c, 0x1a, 0x1b, 0x6e, 0x5a, 0xa0, 0x52, 0x3b, 0xd6, 0xb3, 0x29, 0xe3, 0x2f, 0x84,},
	{0x53, 0xd1, 0x00, 0xed, 0x20, 0xfc, 0xb1, 0x5b, 0x6a, 0xcb, 0xbe, 0x39, 0x4a, 0x4c, 0x58, 0xcf,},
	{0xd0, 0xef, 0xaa, 0xfb, 0x43, 0x4d, 0x33, 0x85, 0x45, 0xf9, 0x02, 0x7f, 0x50, 0x3c, 0x9f, 0xa8,},
	{0x51, 0xa3, 0x40, 0x8f, 0x92, 0x9d, 0x38, 0xf5, 0xbc, 0xb6, 0xda, 0x21, 0x10, 0xff, 0xf3, 0xd2,},
	{0xcd, 0x0c, 0x13, 0xec, 0x5f, 0x97, 0x44, 0x17, 0xc4, 0xa7, 0x7e, 0x3d, 0x64, 0x5d, 0x19, 0x73,},
	{0x60, 0x81, 0x4f, 0xdc, 0x22, 0x2a, 0x90, 0x88, 0x46, 0xee, 0xb8, 0x14, 0xde, 0x5e, 0x0b, 0xdb,},
	{0xe0, 0x32, 0x3a, 0x0a, 0x49, 0x06, 0x24, 0x5c, 0xc2, 0xd3, 0xac, 0x62, 0x91, 0x95, 0xe4, 0x79,},
	{0xe7, 0xc8, 0x37, 0x6d, 0x8d, 0xd5, 0x4e, 0xa9, 0x6c, 0x56, 0xf4, 0xea, 0x65, 0x7a, 0xae, 0x08,},
	{0xba, 0x78, 0x25, 0x2e, 0x1c, 0xa6, 0xb4, 0xc6, 0xe8, 0xdd, 0x74, 0x1f, 0x4b, 0xbd, 0x8b, 0x8a,},
	{0x70, 0x3e, 0xb5, 0x66, 0x48, 0x03, 0xf6, 0x0e, 0x61, 0x35, 0x57, 0xb9, 0x86, 0xc1, 0x1d, 0x9e,},
	{0xe1, 0xf8, 0x98, 0x11, 0x69, 0xd9, 0x8e, 0x94, 0x9b, 0x1e, 0x87, 0xe9, 0xce, 0x55, 0x28, 0xdf,},
	{0x8c, 0xa1, 0x89, 0x0d, 0xbf, 0xe6, 0x42, 0x68, 0x41, 0x99, 0x2d, 0x0f, 0xb0, 0x54, 0xbb, 0x16},
};

/**
 * @brief AES 解密标准逆 S 盒 (InvSubBytes 逆变换表)
 * @details 16x16 固定查找表，用于 AES 解密字节逆代换操作
 */
static const int32_t AES_INV_S_BOX[16][16] = {
	{0x52, 0x09, 0x6a, 0xd5, 0x30, 0x36, 0xa5, 0x38, 0xbf, 0x40, 0xa3, 0x9e, 0x81, 0xf3, 0xd7, 0xfb,},
	{0x7c, 0xe3, 0x39, 0x82, 0x9b, 0x2f, 0xff, 0x87, 0x34, 0x8e, 0x43, 0x44, 0xc4, 0xde, 0xe9, 0xcb,},
	{0x54, 0x7b, 0x94, 0x32, 0xa6, 0xc2, 0x23, 0x3d, 0xee, 0x4c, 0x95, 0x0b, 0x42, 0xfa, 0xc3, 0x4e,},
	{0x08, 0x2e, 0xa1, 0x66, 0x28, 0xd9, 0x24, 0xb2, 0x76, 0x5b, 0xa2, 0x49, 0x6d, 0x8b, 0xd1, 0x25,},
	{0x72, 0xf8, 0xf6, 0x64, 0x86, 0x68, 0x98, 0x16, 0xd4, 0xa4, 0x5c, 0xcc, 0x5d, 0x65, 0xb6, 0x92,},
	{0x6c, 0x70, 0x48, 0x50, 0xfd, 0xed, 0xb9, 0xda, 0x5e, 0x15, 0x46, 0x57, 0xa7, 0x8d, 0x9d, 0x84,},
	{0x90, 0xd8, 0xab, 0x00, 0x8c, 0xbc, 0xd3, 0x0a, 0xf7, 0xe4, 0x58, 0x05, 0xb8, 0xb3, 0x45, 0x06,},
	{0xd0, 0x2c, 0x1e, 0x8f, 0xca, 0x3f, 0x0f, 0x02, 0xc1, 0xaf, 0xbd, 0x03, 0x01, 0x13, 0x8a, 0x6b,},
	{0x3a, 0x91, 0x11, 0x41, 0x4f, 0x67, 0xdc, 0xea, 0x97, 0xf2, 0xcf, 0xce, 0xf0, 0xb4, 0xe6, 0x73,},
	{0x96, 0xac, 0x74, 0x22, 0xe7, 0xad, 0x35, 0x85, 0xe2, 0xf9, 0x37, 0xe8, 0x1c, 0x75, 0xdf, 0x6e,},
	{0x47, 0xf1, 0x1a, 0x71, 0x1d, 0x29, 0xc5, 0x89, 0x6f, 0xb7, 0x62, 0x0e, 0xaa, 0x18, 0xbe, 0x1b,},
	{0xfc, 0x56, 0x3e, 0x4b, 0xc6, 0xd2, 0x79, 0x20, 0x9a, 0xdb, 0xc0, 0xfe, 0x78, 0xcd, 0x5a, 0xf4,},
	{0x1f, 0xdd, 0xa8, 0x33, 0x88, 0x07, 0xc7, 0x31, 0xb1, 0x12, 0x10, 0x59, 0x27, 0x80, 0xec, 0x5f,},
	{0x60, 0x51, 0x7f, 0xa9, 0x19, 0xb5, 0x4a, 0x0d, 0x2d, 0xe5, 0x7a, 0x9f, 0x93, 0xc9, 0x9c, 0xef,},
	{0xa0, 0xe0, 0x3b, 0x4d, 0xae, 0x2a, 0xf5, 0xb0, 0xc8, 0xeb, 0xbb, 0x3c, 0x83, 0x53, 0x99, 0x61,},
	{0x17, 0x2b, 0x04, 0x7e, 0xba, 0x77, 0xd6, 0x26, 0xe1, 0x69, 0x14, 0x63, 0x55, 0x21, 0x0c, 0x7d },
};

/**
 * @brief AES 轮常数 Rcon
 */
static const int32_t Rcon[10] = {
	0x01000000, 0x02000000,
	0x04000000, 0x08000000,
	0x10000000, 0x20000000,
	0x40000000, 0x80000000,
	0x1b000000, 0x36000000
};

/**
 * @brief 列混合矩阵
 */
static const int32_t colM[4][4] = {
	{2, 3, 1, 1,},
	{1, 2, 3, 1,},
	{1, 1, 2, 3,},
	{3, 1, 1, 2,},
};

/**
 * @brief 逆列混合矩阵
 */
static const int32_t deColM[4][4] = {
	{0xe, 0xb, 0xd, 0x9,},
	{0x9, 0xe, 0xb, 0xd,},
	{0xd, 0x9, 0xe, 0xb,},
	{0xb, 0xd, 0x9, 0xe,},
};

/**
 * @brief 扩展密钥存储数组
 */
static int32_t w[44];
//******************************** Variables ********************************//
//---------------------------------------------------------------------------//
//******************************** Functions ********************************//

/**
 * @brief   AES-128 加密主函数（ECB 模式）
 * @param   p       输入明文字符串
 * @param   plen    明文长度（字节），必须为 16 的倍数
 * @param   key     128 位密钥（16 字节）
 * @param   cipher  输出密文字符串缓冲区（长度不小于 plen）
 * @return  void
 */
void aes(int8_t *p, int32_t plen, int8_t *key, int8_t * cipher)
{
    int32_t pArray[4][4];
    int32_t i, k;
    int32_t keyLen = 16;

    //1. 参数有效性校验
    if(0 == plen || plen % 16 != 0) return;
    if (!checkKeyLen(keyLen)) return;

    //2. 密钥扩展
    extendKey(key);

    //3. 按 16 字节分组进行加密处理
    for (k = 0; k < plen; k += 16) 
    {
        //3.1 将当前 16 字节明文转换为 4x4 状态矩阵（按列填充）
        convertToIntArray(p + k, pArray);
        
        //3.2 初始轮密钥加（第 0 轮）
        addRoundKey(pArray, 0);

        //3.3 执行前 9 轮加密变换
        for (i = 1; i < 10; i++) 
        {
            subBytes(pArray);      //3.3.1 字节代换
            shiftRows(pArray);     //3.3.2 行移位
            mixColumns(pArray);    //3.3.3 列混合
            addRoundKey(pArray, i);//3.3.4 轮密钥加
        }

        //3.4 执行最后一轮加密变换（无列混合）
        subBytes(pArray);
        shiftRows(pArray);
        addRoundKey(pArray, 10);

        //3.5 将加密后的状态矩阵转换回字符串并存入输出缓冲区
        convertArrayToStr(pArray, cipher + k);
	}
}

/**
 * @brief AES解密函数（ECB模式）
 * @param c          密文数据指针（输入）
 * @param clen       密文长度（字节），必须是16的倍数
 * @param key        原始密钥指针（输入，长度keylen=16字节）
 * @param pPlainText 明文缓冲区指针（输出，长度至少等于clen）
 * @note 依赖全局扩展密钥数组w[]和以下辅助函数：
 *       checkKeyLen(), extendKey(), convertToIntArray(), addRoundKey(),
 *       deSubBytes(), deShiftRows(), deMixColumns(), getArrayFrom4W(),
 *       addRoundTowArray(), convertArrayToStr()
 */
void deAes(int8_t *c, int32_t clen, int8_t *key, int8_t *pPlainText) 
{
    int32_t keylen = 16;          // 固定密钥长度128位
    int32_t k, i;
    int32_t cArray[4][4];         // 存储一个密文块的4x4状态矩阵
    int32_t wArray[4][4];         // 存储临时轮密钥矩阵

    // 1. 输入合法性检查
    if (clen == 0 || clen % 16 != 0) return;
    if (!checkKeyLen(keylen)) return;

    // 2. 根据原始密钥生成全部轮密钥（扩展密钥），结果存入全局数组w[]
    extendKey(key);

    // 3. 按16字节块循环解密
    for (k = 0; k < clen; k += 16) 
    {
        // 3.1 将当前密文块（16字节）转换为4x4状态矩阵（列优先）
        convertToIntArray(c + k, cArray);

        // 3.2 初始轮密钥加（第10轮密钥，因为解密从最后一轮开始）
        addRoundKey(cArray, 10);

        // 3.3 执行第9轮到第1轮的逆轮变换
        for (i = 9; i >= 1; i--) 
        {
            deSubBytes(cArray);// 3.3.1 逆字节代换
            deShiftRows(cArray);// 3.3.2 逆行移位
            deMixColumns(cArray);// 3.3.3 逆列混合
            getArrayFrom4W(i, wArray);// 3.3.4 获取第i轮的轮密钥（未逆列混合的原始轮密钥）       
            deMixColumns(wArray);// 3.3.5 对轮密钥进行逆列混合（与加密时的列混合对应）  
            addRoundTowArray(cArray, wArray);// 3.3.6 轮密钥加（异或）
        }

        // 3.4 最后一轮（第0轮）变换：没有逆列混合
        // 3.4.1 逆字节代换
        deSubBytes(cArray);
        // 3.4.2 逆行移位
        deShiftRows(cArray);
        // 3.4.3 第0轮密钥加
        addRoundKey(cArray, 0);

        // 3.5 将解密后的状态矩阵转换为字节数组，存入明文缓冲区
        convertArrayToStr(cArray, pPlainText + k);
    }
}

/**
 * @brief   获取 32 位整数低 8 位中的高 4 位
 * @param   num  输入的整数值（仅低 8 位有效）
 * @return  高 4 位的值（0x00 ~ 0x0F）
 */
static int32_t getLeft4Bit(int32_t num)
{
    //1. 掩码提取高 4 位 (bits 7~4)
    int32_t temp = num & 0x000000f0;
    //2. 右移 4 位得到实际值
    return temp >> 4;
}

/**
 * @brief   获取 32 位整数低 8 位中的低 4 位
 * @param   num  输入的整数值（仅低 8 位有效）
 * @return  低 4 位的值（0x00 ~ 0x0F）
 */
static int32_t getRight4Bit(int32_t num)
{
    //1. 直接掩码提取低 4 位 (bits 3~0)
    return num & 0x0000000f;
}

/**
 * @brief   根据索引从 AES S 盒中查表取值
 * @param   index  S 盒索引（0x00 ~ 0xFF）
 * @return  S 盒替换后的值
 */
static int32_t getNumFromSBox(int32_t index)
{
    //1. 分解索引为行号（高 4 位）和列号（低 4 位）
    int32_t row = getLeft4Bit(index);
    int32_t col = getRight4Bit(index);
    //2. 返回 S 盒对应位置的数值
    return AES_S_BOX[row][col];
}

/**
 * @brief   根据索引从 AES 逆 S 盒中查表取值
 * @param   index  逆 S 盒索引（0x00 ~ 0xFF）
 * @return  逆 S 盒替换后的值
 */
static int32_t getNumFromInvSBox(int32_t index)
{
    //1. 分解索引为行号和列号
    int32_t row = getLeft4Bit(index);
    int32_t col = getRight4Bit(index);
    //2. 返回逆 S 盒对应位置的数值
    return AES_INV_S_BOX[row][col];
}

/**
 * @brief   将带符号字符转换为无符号整数（0 ~ 255）
 * @param   c  输入字符
 * @return  无符号整数值
 */
static int32_t getIntFromChar(int8_t c)
{
    //1. 强制类型转换并屏蔽高位，确保结果为无符号字节值
    int32_t ret = (int32_t)c;
    return ret & 0x000000ff;
}

/**
 * @brief   将 16 字节字符串转换为 4x4 状态矩阵（按列填充）
 * @param   str  输入 16 字节字符串
 * @param   pa   输出 4x4 状态矩阵，pa[列][行]
 * @return  void
 */
static void convertToIntArray(int8_t *str, int32_t pa[4][4])
{
    int32_t i, j;

    //1. 遍历 4 列
    for(i=0; i<4; i++)
        //1.1 遍历每列的 4 行，将对应位置的字符转换为整数填入矩阵
        for(j=0; j<4; j++)
            pa[j][i] = getIntFromChar(str[i*4+j]);
}

/**
 * @brief   从字符串中读取 4 字节并组合为一个 32 位字（大端序）
 * @param   str  输入字符串指针（至少包含 4 字节）
 * @return  组合后的 32 位字
 */
static int32_t getWordFromStr(int8_t *str)
{
    int32_t one, two, three, four;
    //1. 依次取出 4 个字节并移位到对应位置
    one = getIntFromChar(str[0]) << 24;
    two = getIntFromChar(str[1]) << 16;
    three = getIntFromChar(str[2]) << 8;
    four = getIntFromChar(str[3]);
    //2. 按位或组合成一个字
    return one | two | three | four;
}

/**
 * @brief   将一个 32 位字拆分为 4 个字节（大端序）
 * @param   num    输入 32 位字
 * @param   array  输出长度为 4 的字节数组（array[0] 为最高字节）
 * @return  void
 */
static void splitIntToArray(int32_t num, int32_t array[4])
{
    //1. 通过移位和掩码依次提取各字节
	array[0] = (num >> 24) & 0xFF;
	array[1] = (num >> 16) & 0xFF;
	array[2] = (num >> 8) & 0xFF;
	array[3] = num & 0xFF;
}

/**
 * @brief   对长度为 4 的字节数组进行循环左移
 * @param   array  输入/输出字节数组
 * @param   step   左移步数（自动对 4 取模）
 * @return  void
 */
static void leftLoop4int(int32_t array[4], int32_t step)
{
    //1. 计算实际左移步数
    step %= 4;
    
    //2. 根据步数执行相应移位操作
    if(1 == step) 
    {
        //2.1 左移 1 步：保存首元素，其余依次前移，尾元素置为首元素
        int32_t tmp = array[0];
        array[0] = array[1];
        array[1] = array[2];
        array[2] = array[3];
        array[3] = tmp;
    }
    else if(2 == step) 
    {
        //2.2 左移 2 步：交换前后两半
        int32_t tmp0 = array[0];
        int32_t tmp1 = array[1];
        array[0] = array[2];
        array[1] = array[3];
        array[2] = tmp0;
        array[3] = tmp1;
    } 
    else if(3 == step)
    {
        //2.3 左移 3 步等价于右移 1 步
        int32_t tmp = array[3];
        array[3] = array[2];
        array[2] = array[1];
        array[1] = array[0];
        array[0] = tmp;
    }
    //2.4 step == 0 时不作处理
}

/**
 * @brief   对长度为 4 的字节数组进行循环右移
 * @param   array  输入/输出字节数组
 * @param   step   右移步数（自动对 4 取模）
 * @return  void
 */
static void rightLoop4int(int32_t array[4], int32_t step)
{
    //1. 计算实际右移步数
    step %= 4;
    
    //2. 根据步数执行相应移位操作
    if(1 == step)
    {
        //2.1 右移 1 步：保存尾元素，其余依次后移，首元素置为尾元素
        int32_t temp = array[3];
        array[3] = array[2];
        array[2] = array[1];
        array[1] = array[0];
        array[0] = temp;
    }
    else if(2 == step)
    {
        //2.2 右移 2 步：交换前后两半
        int32_t temp0 = array[3];
        int32_t temp1 = array[2];
        array[3] = array[1];
        array[2] = array[0];
        array[1] = temp0;
        array[0] = temp1;
    }
    else if(3 == step) 
    {
        //2.3 右移 3 步等价于左移 1 步
        int32_t temp = array[0];
        array[0] = array[1];
        array[1] = array[2];
        array[2] = array[3];
        array[3] = temp;
    }
    //2.4 step == 0 时不作处理
}

/**
 * @brief   将长度为 4 的字节数组合并为一个 32 位字（大端序）
 * @param   array  输入字节数组（array[0] 为最高字节）
 * @return  组合后的 32 位字
 */
static int32_t mergeArrayToInt(int32_t array[4])
{
    //1. 将各字节移位到对应位置
    int32_t one = array[0] << 24;
	int32_t two = array[1] << 16;
	int32_t three = array[2] << 8;
	int32_t four = array[3];
	//2. 按位或组合
	return one | two | three | four;
}

/**
 * @brief   AES 密钥扩展中的 T 函数（字循环 + S 盒替换 + 轮常量异或）
 * @param   num   输入的 32 位字
 * @param   round 当前轮数（用于选择轮常量）
 * @return  处理后的 32 位字
 */
static int32_t T(int32_t num, int32_t round)
{
    int32_t numArray[4];
    int32_t i;
    int32_t ret;

    //1. 将输入字拆分为 4 个字节
    splitIntToArray(num, numArray);
    
    //2. 字节循环左移 1 步
	leftLoop4int(numArray, 1);

    //3. 对每个字节进行 S 盒替换
	for (i = 0; i < 4; i++)
		numArray[i] = getNumFromSBox(numArray[i]);

    //4. 将替换后的字节合并回一个字
	ret = mergeArrayToInt(numArray);
	
	//5. 与对应轮的轮常量 Rcon[round] 异或后返回
	return ret ^ Rcon[round];
}

/**
 * @brief   AES-128 密钥扩展算法，生成 44 个字的轮密钥
 * @param   key  输入的 16 字节原始密钥
 * @return  void
 * @note    结果存储在全局数组 w[44] 中
 */
static void extendKey(int8_t *key)
{
	int32_t i;
	int32_t j = 0;

	//1. 将原始密钥的前 16 字节转换为 4 个字，作为初始轮密钥
	for (i = 0; i < 4; i++)
		w[i] = getWordFromStr(key + i * 4);

	//2. 生成后续 40 个字（第 4 到第 43 字）
	for (i = 4; i < 44; i++) 
    {
		if (i % 4 == 0) 
        {
            //2.1 若 i 是 4 的倍数，使用 T 函数处理前一个字
			w[i] = w[i - 4] ^ T(w[i - 1], j);
			j++;  //2.2 轮常量索引递增
		} 
        else 
        {
            //2.3 否则直接与前一个字异或
			w[i] = w[i - 4] ^ w[i - 1];
		}
	}
}

/**
 * @brief   轮密钥加变换：将状态矩阵与对应轮的轮密钥逐字节异或
 * @param   array  输入/输出 4x4 状态矩阵
 * @param   round  当前轮数（0 ~ 10）
 * @return  void
 */
static void addRoundKey(int32_t array[4][4], int32_t round)
{
    int32_t i, j;
    int32_t warray[4];

    //1. 遍历状态矩阵的每一列
    for(i = 0; i <4; i++)
    {
        //1.1 获取当前轮密钥中对应列的字，并拆分为 4 个字节
        splitIntToArray(w[round * 4 + i], warray);
        
        //1.2 逐行异或到状态矩阵当前列的元素上
        for(j = 0; j < 4; j++)
        {
            array[j][i] ^= warray[j];
        }
    }
}

/**
 * @brief   字节代换变换：使用 S 盒对状态矩阵每个字节进行替换
 * @param   array  输入/输出 4x4 状态矩阵
 * @return  void
 */
static void subBytes(int32_t array[4][4])
{
    int32_t i, j;
    //1. 遍历矩阵所有位置，用 S 盒查表替换
    for(i = 0; i <4; i++)
        for(j = 0; j<4; j++)
            array[i][j] = getNumFromSBox(array[i][j]);
}

/**
 * @brief   行移位变换：对状态矩阵的第 2、3、4 行分别循环左移 1、2、3 字节
 * @param   array  输入/输出 4x4 状态矩阵
 * @return  void
 */
static void shiftRows(int32_t array[4][4])
{
    int32_t rowTwo[4], rowThree[4], rowFour[4];
    int32_t i;

    //1. 提取第 2、3、4 行数据到临时数组
    for(i = 0; i < 4; i++)
    {
        rowTwo[i] = array[1][i];
        rowThree[i] = array[2][i];
        rowFour[i] = array[3][i];
    }

    //2. 对各行执行循环左移
    leftLoop4int(rowTwo, 1);   //2.1 第 2 行左移 1
	leftLoop4int(rowThree, 2); //2.2 第 3 行左移 2
	leftLoop4int(rowFour, 3);  //2.3 第 4 行左移 3

    //3. 将移位后的数据写回状态矩阵
	for (i = 0; i < 4; i++) 
    {
		array[1][i] = rowTwo[i];
		array[2][i] = rowThree[i];
		array[3][i] = rowFour[i];
	}
}

/**
 * @brief   GF(2^8) 上的乘 2 运算（x 倍乘）
 * @param   s  输入字节值（0x00 ~ 0xFF）
 * @return  乘 2 后的结果
 */
static int32_t GFMul2(int32_t s) 
{
    //1. 左移 1 位实现乘 2
	int32_t result = s << 1;
	
	//2. 若结果溢出（第 8 位为 1），则模不可约多项式 0x11B (即异或 0x1B)
	if ((result & 0x100) != 0) 
    {
		result &= 0xFF;
		result ^= 0x1b;
	}
	return result;
}

/**
 * @brief   GF(2^8) 上的乘 3 运算
 * @param   s  输入字节值
 * @return  乘 3 后的结果
 */
static int32_t GFMul3(int32_t s) 
{
    //1. 利用乘 2 结果异或自身实现乘 3 (2*s ^ s)
	return GFMul2(s) ^ s;
}

/**
 * @brief   GF(2^8) 上的乘 4 运算
 * @param   s  输入字节值
 * @return  乘 4 后的结果
 */
static int32_t GFMul4(int32_t s) 
{
    //1. 连续两次乘 2
	return GFMul2(GFMul2(s));
}

/**
 * @brief   GF(2^8) 上的乘 8 运算
 * @param   s  输入字节值
 * @return  乘 8 后的结果
 */
static int32_t GFMul8(int32_t s) 
{
    //1. 先乘 4 再乘 2
	return GFMul2(GFMul4(s));
}

/**
 * @brief   GF(2^8) 上的乘 9 运算
 * @param   s  输入字节值
 * @return  乘 9 后的结果
 */
static int32_t GFMul9(int32_t s) 
{
    //1. 8*s ^ s
	return GFMul8(s) ^ s;
}

/**
 * @brief   GF(2^8) 上的乘 11 (0x0B) 运算
 * @param   s  输入字节值
 * @return  乘 11 后的结果
 */
static int32_t GFMul11(int32_t s) 
{
    //1. (8*s ^ s) ^ 2*s
	return GFMul9(s) ^ GFMul2(s);
}

/**
 * @brief   GF(2^8) 上的乘 12 (0x0C) 运算
 * @param   s  输入字节值
 * @return  乘 12 后的结果
 */
static int32_t GFMul12(int32_t s) 
{
    //1. 8*s ^ 4*s
	return GFMul8(s) ^ GFMul4(s);
}

/**
 * @brief   GF(2^8) 上的乘 13 (0x0D) 运算
 * @param   s  输入字节值
 * @return  乘 13 后的结果
 */
static int32_t GFMul13(int32_t s) 
{
    //1. 12*s ^ s
	return GFMul12(s) ^ s;
}

/**
 * @brief   GF(2^8) 上的乘 14 (0x0E) 运算
 * @param   s  输入字节值
 * @return  乘 14 后的结果
 */
static int32_t GFMul14(int32_t s) 
{
    //1. 12*s ^ 2*s
	return GFMul12(s) ^ GFMul2(s);
}

/**
 * @brief   GF(2^8) 上的通用乘法（支持列混合中使用的固定系数）
 * @param   n  乘数系数（1, 2, 3, 0x9, 0xB, 0xD, 0xE）
 * @param   s  被乘数字节值
 * @return  乘法结果
 */
static int32_t GFMul(int32_t n, int32_t s) 
{
    //1. 根据系数 n 分发到对应的具体乘法函数
	switch (n) 
    {
		case 1:   return s;
		case 2:   return GFMul2(s);
		case 3:   return GFMul3(s);
		case 0x9: return GFMul9(s);
		case 0xb: return GFMul11(s);
		case 0xd: return GFMul13(s);
		case 0xe: return GFMul14(s);
		default:  return 0;
	}
}

/**
 * @brief   列混合变换：将状态矩阵每一列与固定多项式在 GF(2^8) 上相乘
 * @param   array  输入/输出 4x4 状态矩阵
 * @return  void
 */
static void mixColumns(int32_t array[4][4])
{
    int32_t tempArray[4][4];
	int32_t i, j;

	//1. 备份原始状态矩阵
	for (i = 0; i < 4; i++)
		for (j = 0; j < 4; j++)
			tempArray[i][j] = array[i][j];

	//2. 执行列混合运算
	for (i = 0; i < 4; i++)
		for (j = 0; j < 4; j++) 
        {
            //2.1 矩阵乘法：新矩阵第 i 行第 j 列 = colM[i][0]*tempArray[0][j] + ... + colM[i][3]*tempArray[3][j]
			array[i][j] = GFMul(colM[i][0], tempArray[0][j])
						^ GFMul(colM[i][1], tempArray[1][j])
						^ GFMul(colM[i][2], tempArray[2][j])
						^ GFMul(colM[i][3], tempArray[3][j]);
		}
}

/**
 * @brief   将 4x4 状态矩阵转换回 16 字节字符串（按列读取）
 * @param   array  输入 4x4 状态矩阵
 * @param   str    输出字符串缓冲区（至少 16 字节）
 * @return  void
 */
static void convertArrayToStr(int32_t array[4][4], int8_t *str)
{
    int32_t i, j;
    //1. 按列优先顺序将矩阵元素转换为字符并存入输出缓冲区
	for (i = 0; i < 4; i++)
		for (j = 0; j < 4; j++)
			*str++ = (int8_t)array[j][i];
}

/**
 * @brief   检查密钥长度是否为 AES-128 所需的 16 字节
 * @param   len  密钥长度
 * @return  1   长度正确（16 字节）
 * @return  0   长度错误
 */
static int32_t checkKeyLen(int32_t len)
{
    //1. 判定长度是否为 16
    return (16 == len) ? 1 : 0;
}

/**
 * @brief 逆字节代换（InvSubBytes）：对状态矩阵的每个字节应用逆S盒替换。
 * @param array 4x4状态矩阵（int32_t类型，实际存储字节值）
 */
static void deSubBytes(int32_t array[4][4])
{
    int32_t i, j;
    //1. 遍历状态矩阵的所有行和列
    for(i = 0; i < 4; i++)
        for(j = 0; j < 4; j++)
            //1.1 通过逆S盒查找表将当前字节替换为对应值
            array[i][j] = getNumFromInvSBox(array[i][j]);
}

/**
 * @brief 逆行移位（InvShiftRows）：将状态矩阵的第2、3、4行分别向右循环移动1、2、3字节。
 * @param array 4x4状态矩阵
 */
static void deShiftRows(int32_t array[4][4])
{
    int32_t rowTwo[4], rowThree[4], rowFour[4];
    int32_t i = 0;

    //1. 提取第2、3、4行的原始数据到临时数组
    for(i = 0; i < 4; i++)
    {
        rowTwo[i] = array[1][i];
        rowThree[i] = array[2][i];
        rowFour[i] = array[3][i];
    }

    //2. 对每行执行指定的右循环移位
    //2.1 第2行右移1位
    rightLoop4int(rowTwo, 1);
    //2.2 第3行右移2位
    rightLoop4int(rowThree, 2);
    //2.3 第4行右移3位
    rightLoop4int(rowFour, 3);

    //3. 将移位后的数据写回状态矩阵
    for(i = 0; i < 4; i++)
    {
        array[1][i] = rowTwo[i];
        array[2][i] = rowThree[i];
        array[3][i] = rowFour[i];
    }
}

/**
 * @brief 逆列混合（InvMixColumns）：对状态矩阵的每一列进行逆混合变换（基于GF(2^8)乘法）。
 * @param array 4x4状态矩阵，变换后直接覆盖原矩阵
 */
static void deMixColumns(int32_t array[4][4])
{
    int32_t tempArray[4][4];
    int32_t i, j;

    //1. 备份原始状态矩阵到tempArray
    for (i = 0; i < 4; i++)
        for (j = 0; j < 4; j++)
            tempArray[i][j] = array[i][j];

    //2. 对每一列进行逆列混合运算
    for (i = 0; i < 4; i++)          //2.1 遍历结果矩阵的行
        for (j = 0; j < 4; j++)      //2.2 遍历结果矩阵的列
        {
            //2.3 计算当前字节 = 逆混合矩阵的第i行 与 原始列向量的点积（GF乘法异或和）
            array[i][j] = GFMul(deColM[i][0], tempArray[0][j])
                        ^ GFMul(deColM[i][1], tempArray[1][j])
                        ^ GFMul(deColM[i][2], tempArray[2][j])
                        ^ GFMul(deColM[i][3], tempArray[3][j]);
        }
}

/**
 * @brief 轮密钥加（AddRoundKey）：将状态矩阵与轮密钥矩阵逐字节异或。
 * @param aArray 状态矩阵（输入输出，结果直接覆盖）
 * @param bArray 轮密钥矩阵
 */
static void addRoundTowArray(int32_t aArray[4][4], int32_t bArray[4][4])
{
    int32_t i, j;
    //1. 遍历矩阵所有位置
    for (i = 0; i < 4; i++)
        for (j = 0; j < 4; j++)
            //1.1 状态字节与轮密钥字节异或
            aArray[i][j] ^= bArray[i][j];
}

/**
 * @brief 从扩展密钥数组w中提取第i轮的4x4轮密钥矩阵（按列存储）。
 * @param i 轮索引（0~10）
 * @param array 输出的4x4矩阵，列优先填充
 * @note 依赖外部全局数组w（存储所有轮密钥的线性数组）和函数splitIntToArray。
 */
static void getArrayFrom4W(int32_t i, int32_t array[4][4])
{
    int32_t index = i * 4;           //1. 计算当前轮在w中的起始下标（每轮4个32位字）
    int32_t colOne[4], colTwo[4], colThree[4], colFour[4];
    int32_t j;

    //2. 将4个32位字拆分为4个字节数组（每个数组代表一列）
    splitIntToArray(w[index],     colOne);   //2.1 第0列
    splitIntToArray(w[index + 1], colTwo);   //2.2 第1列
    splitIntToArray(w[index + 2], colThree); //2.3 第2列
    splitIntToArray(w[index + 3], colFour);  //2.4 第3列

    //3. 按列填充输出矩阵（列优先，即array[行][列]）
    for (j = 0; j < 4; j++) 
    {
        array[j][0] = colOne[j];
        array[j][1] = colTwo[j];
        array[j][2] = colThree[j];
        array[j][3] = colFour[j];
    }
}

#endif