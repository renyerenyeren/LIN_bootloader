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
 * @brief 获取字节高4位
 */
static int32_t getLeft4Bit(int32_t num)
{
    int32_t temp = num & 0x000000f0;
    return temp >> 4;
}

/**
 * @brief 获取字节低4位
 */
static int32_t getRight4Bit(int32_t num)
{
    return num & 0x0000000f;
}

/**
 * @brief 从S盒中查表取值
 */
static int32_t getNumFromSBox(int32_t index)
{
    int32_t row = getLeft4Bit(index);
    int32_t col = getRight4Bit(index);
    return AES_S_BOX[row][col];
}

/**
 * @brief 从逆S盒中查表取值
 */
static int32_t getNumFromInvSBox(int32_t index)
{
    int32_t row = getLeft4Bit(index);
    int32_t col = getRight4Bit(index);
    return AES_INV_S_BOX[row][col];
}

/**
 * @brief 字符转无符号整数
 */
static int32_t getIntFromChar(int8_t c)
{
    int32_t ret = (int32_t)c;
    return ret & 0x000000ff;
}

/**
 * @brief 将字符串转为4x4状态矩阵，按列填充
 */
static void convertToIntArray(int8_t *str, int32_t pa[4][4])
{
    int32_t i, j;

    for(i=0; i<4; i++)
        for(j=0; j<4; j++)
            pa[j][i] = getIntFromChar(str[i*4+j]);
}

/**
 * @brief 从字符串中取一个字(4字节)
 */
static int32_t getWordFromStr(int8_t *str)
{
    int32_t one, two, three, four;
    one = getIntFromChar(str[0]) << 24;
    two = getIntFromChar(str[1]) << 16;
    three = getIntFromChar(str[2]) << 8;
    four = getIntFromChar(str[3]);
    return one | two | three | four;
}

/**
 * @brief 将一个字拆分为4字节数组
 */
static void splitIntToArray(int32_t num, int32_t array[4])
{
	array[0] = (num >> 24) & 0xFF;
	array[1] = (num >> 16) & 0xFF;
	array[2] = (num >> 8) & 0xFF;
	array[3] = num & 0xFF;
}

/**
 * @brief 4字节数组循环左移
 */
static void leftLoop4int(int32_t array[4], int32_t step)
{
    step %= 4;
    if(1 == step) 
    {
        int32_t tmp = array[0];
        array[0] = array[1];
        array[1] = array[2];
        array[2] = array[3];
        array[3] = tmp;
    }
    else if(2 == step) 
    {
        int32_t tmp0 = array[0];
        int32_t tmp1 = array[1];
        array[0] = array[2];
        array[1] = array[3];
        array[2] = tmp0;
        array[3] = tmp1;
    } 
    else if(3 == step)
    {
        int32_t tmp = array[3];
        array[3] = array[2];
        array[2] = array[1];
        array[1] = array[0];
        array[0] = tmp;
    }
}

/**
 * @brief 4字节数组循环右移
 */
static void rightLoop4int(int32_t array[4], int32_t step)
{
    step %= 4;
    if(1 == step)
    {
        int32_t temp = array[3];
        array[3] = array[2];
        array[2] = array[1];
        array[1] = array[0];
        array[0] = temp;
    }
    else if(2 == step)
    {
        int32_t temp0 = array[3];
        int32_t temp1 = array[2];
        array[3] = array[1];
        array[2] = array[0];
        array[1] = temp0;
        array[0] = temp1;
    }
    else if(3 == step) 
    {
        int32_t temp = array[0];
        array[0] = array[1];
        array[1] = array[2];
        array[2] = array[3];
        array[3] = temp;
    }
}

/**
 * @brief 4字节数组合并为一个字
 */
static int32_t mergeArrayToInt(int32_t array[4])
{
    int32_t one = array[0] << 24;
	int32_t two = array[1] << 16;
	int32_t three = array[2] << 8;
	int32_t four = array[3];
	return one | two | three | four;
}

/**
 * @brief 密钥扩展T函数
 */
static int32_t T(int32_t num, int32_t round)
{
    int32_t numArray[4];
    int32_t i;
    int32_t ret;

    splitIntToArray(num, numArray);
	leftLoop4int(numArray, 1);

	for (i = 0; i < 4; i++)
		numArray[i] = getNumFromSBox(numArray[i]);

	ret = mergeArrayToInt(numArray);
	return ret ^ Rcon[round];
}

/**
 * @brief AES 密钥扩展
 */
static void extendKey(int8_t *key)
{
	int32_t i;
	int32_t j = 0;

	for (i = 0; i < 4; i++)
		w[i] = getWordFromStr(key + i * 4);

	for (i = 4; i < 44; i++) 
    {
		if (i % 4 == 0) 
        {
			w[i] = w[i - 4] ^ T(w[i - 1], j);
			j++;
		} 
        else 
        {
			w[i] = w[i - 4] ^ w[i - 1];
		}
	}
}

/**
 * @brief 轮密钥加
 */
static void addRoundKey(int32_t array[4][4], int32_t round)
{
    int32_t i, j;
    int32_t warray[4];

    for(i = 0; i <4; i++)
    {
        splitIntToArray(w[round * 4 + i], warray);
        for(j = 0; j < 4; j++)
        {
            array[j][i] ^= warray[j];
        }
    }
}

/**
 * @brief 字节代换
 */
static void subBytes(int32_t array[4][4])
{
    int32_t i, j;
    for(i = 0; i <4; i++)
        for(j = 0; j<4; j++)
            array[i][j] = getNumFromSBox(array[i][j]);
}

/**
 * @brief 行移位
 */
static void shiftRows(int32_t array[4][4])
{
    int32_t rowTwo[4], rowThree[4], rowFour[4];
    int32_t i;

    for(i = 0; i < 4; i++)
    {
        rowTwo[i] = array[1][i];
        rowThree[i] = array[2][i];
        rowFour[i] = array[3][i];
    }

    leftLoop4int(rowTwo, 1);
	leftLoop4int(rowThree, 2);
	leftLoop4int(rowFour, 3);

	for (i = 0; i < 4; i++) 
    {
		array[1][i] = rowTwo[i];
		array[2][i] = rowThree[i];
		array[3][i] = rowFour[i];
	}
}

#endif