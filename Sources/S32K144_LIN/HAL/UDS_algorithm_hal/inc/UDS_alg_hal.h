/*
 * UDS_alg_hal.h
 *
 *  Created on: 2026年4月22日
 *      Author: redmiX
 */

#ifndef S32K144_LIN_HAL_UDS_ALGORITHM_HAL_INC_UDS_ALG_HAL_H_
#define S32K144_LIN_HAL_UDS_ALGORITHM_HAL_INC_UDS_ALG_HAL_H_

#if defined (__cplusplus)
extern "C" {
#endif

//******************************** Includes *********************************//
#include <stdint.h>
#include <stdbool.h>
//******************************** Includes *********************************//
//---------------------------------------------------------------------------//
//******************************** Defines **********************************//
//******************************** Defines **********************************//
//---------------------------------------------------------------------------//
//******************************** Typedefs *********************************//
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
extern void UDS_ALG_HAL_Init             (void);
extern void UDS_ALG_HAL_Deinit           (void);
extern bool UDS_ALG_HAL_EncryptData      (const uint8_t *i_pPlainText, 
                                          const uint32_t i_dataLen, 
                                          uint8_t *o_pCipherText);
extern bool UDS_ALG_HAL_DecryptData      (const uint8_t *i_pCipherText, 
                                          const uint32_t i_dataLen, 
                                          uint8_t *o_pPlainText);
extern bool UDS_ALG_HAL_GetRandom        (const uint32_t i_needRandomDataLen, 
                                          uint8_t *o_pRandomDataBuf);
extern void UDS_ALG_HAL_AddSWTimerTickCnt(void);
//******************************** 函数声明 ***********************************//

#if defined (__cplusplus)
}
#endif

#endif /* S32K144_LIN_HAL_UDS_ALGORITHM_HAL_INC_UDS_ALG_HAL_H_ */
