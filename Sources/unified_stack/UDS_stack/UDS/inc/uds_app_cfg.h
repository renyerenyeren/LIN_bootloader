/*
 * uds_app_cfg.h
 *
 *  Created on: 2026年5月6日
 *      Author: redmiX
 */

#ifndef UNIFIED_STACK_UDS_STACK_UDS_INC_UDS_APP_CFG_H_
#define UNIFIED_STACK_UDS_STACK_UDS_INC_UDS_APP_CFG_H_

#if defined (__cplusplus)
extern "C" {
#endif

//******************************** Includes *********************************//
#include <stdbool.h>
#include "includes.h"
#include "TP.h"
//******************************** Includes *********************************//
//---------------------------------------------------------------------------//
//******************************** Defines **********************************//
/****************************Bootloader version***************************/
#define BOOTLOADER_TYPE (0x0Fu)
#define BOOTLOADER_SW_VERSION {BOOTLOADER_TYPE, 0x02, 0x0, 0x00}
#define BOOTLOADER_HW_VERSION {BOOTLOADER_TYPE, 0x02, 0x0, 0x00}
/*************************************************************************/

/*S3定时器水位百分比*/
#ifndef S3_TIMER_WATERMARK_PERCENT
#define S3_TIMER_WATERMARK_PERCENT (90u)
#endif

#if (S3_TIMER_WATERMARK_PERCENT <= 0) || (S3_TIMER_WATERMARK_PERCENT >= 100)
#error "S3_TIMER_WATERMARK_PERCENT should config (0, 100)"
#endif

/*UDS否定响应码定义*/
#define NEGTIVE_ID (0x7Fu)
#define SNS (0x11u)          /*服务不支持*/
#define SFNS (0x12u)         /*子功能不支持*/
#define IMLOIF (0x13u)       /*消息长度错误或格式无效*/
#define BRR (0x21u)          /*忙，重复请求*/
#define CNC (0x22u)          /*条件不正确*/
#define RSE (0x24u)          /*请求序列错误*/
#define ROOR (0x31u)         /*请求超出范围*/
#define SAD (0x33u)          /*安全访问被拒绝*/
#define IK (0x35u)           /*无效密钥*/
#define ENOA (0x36u)         /*超出尝试次数*/
#define RCRRP (0x78u)        /*请求正确接收-响应挂起*/

/*会话模式定义*/
#define DEFALUT_SESSION (1u << 0u)       /*默认会话*/
#define PROGRAM_SESSION (1u << 1u)       /*编程会话*/
#define EXTEND_SESSION (1u << 2u)        /*扩展会话*/

/*辅助功能/物理ID请求*/
#define ERRO_REQUEST_ID (0u)             /*接收ID失败*/
#define SUPPORT_PHYSICAL_ADDR (1u << 0u) /*支持物理ID请求*/
#define SUPPORT_FUNCTION_ADDR (1u << 1u) /*支持功能ID请求*/

/*安全等级请求*/
#define NONE_SECURITY (1u << 0u)                          /*无安全等级*/
#define SECURITY_LEVEL_1 ((1u << 1u) | NONE_SECURITY)     /*安全等级1*/
#define SECURITY_LEVEL_2 ((1u << 2u) | SECURITY_LEVEL_1)  /*安全等级2*/
//******************************** Defines **********************************//
//---------------------------------------------------------------------------//
//******************************** Typedefs *********************************//
/**
 * @brief UDS时间类型定义
 */
typedef uint16_t tUdsTime;

/**
 * @brief UDS应用层消息信息结构体
 */
typedef struct
{
    tUdsId xUdsId;                  ///< UDS消息ID
    tUdsLen xDataLen;               ///< 数据长度
    uint8_t aDataBuf[150u];         ///< 数据缓冲区
    /**
     * @brief 发送消息完成回调函数指针
     * @param[in] i_status 发送状态
     */
    void (*pfUDSTxMsgServiceCallBack)(uint8_t);
} tUdsAppMsgInfo;

/**
 * @brief UDS服务配置信息结构体
 */
typedef struct UDSServiceInfo
{
    uint8_t serNum;                 ///< 服务编号，如0x3E/0x87等
    uint8_t sessionMode;            ///< 支持的会话模式
    uint8_t supReqMode;             ///< 支持的请求模式（物理/功能地址）
    uint8_t reqLevel;               ///< 请求安全级别
    /**
     * @brief 服务处理函数指针
     * @param[in,out] i_pstUDSServiceInfo 服务信息指针
     * @param[in,out] m_pstPDUMsg PDU消息指针
     */
    void (*pfSerNameFun)(struct UDSServiceInfo *,
                         tUdsAppMsgInfo *);
} tUDSService;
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
/**
 * @brief 设置当前会话模式
 * @param[in] i_setSessionMode 会话模式
 */
extern void UDS_SetCurrentSession(const uint8_t i_setSessionMode);

/**
 * @brief 判断当前是否为默认会话
 * @return true-默认会话，false-非默认会话
 */
extern uint8_t UDS_IsCurDefaultSession(void);

/**
 * @brief 判断S3服务器是否超时
 * @return true-已超时，false-未超时
 */
extern uint8_t UDS_IsS3ServerTimeout(void);

/**
 * @brief 重启S3服务器定时器
 */
extern void UDS_RestartS3Server(void);

/**
 * @brief 判断当前会话模式是否在允许的会话集合中
 * @param[in] i_sessionMode 服务配置中允许的会话模式组合位掩码（可包含多个会话位）
 * @return true-当前会话被允许，false-当前会话不被允许
 */
extern uint8_t UDS_IsCurSessionCanRequest(uint8_t i_sessionMode);

/**
 * @brief 判断当前接收ID是否可请求
 * @param[in] i_serRequestIdMode 请求ID模式
 * @return true-可请求，false-不可请求
 */
extern uint8_t UDS_IsCurRxIdCanRequest(uint8_t i_serRequestIdMode);

/**
 * @brief 判断当前安全级别是否满足请求
 * @param[in] i_securityLevel 请求的安全级别
 * @return true-满足，false-不满足
 */
extern uint8_t UDS_IsCurSecurityLevelRequest(uint8_t i_securityLevel);

/**
 * @brief 保存接收到的请求ID类型
 * @param[in] i_serRequestID 请求ID
 */
extern void UDS_SaveRequestIdType(const uint32_t i_serRequestID);

/**
 * @brief 设置安全级别
 * @param[in] i_setSecurityLevel 安全级别
 */
extern void UDS_SetSecurityLevel(const uint8_t i_setSecurityLevel);

/**
 * @brief 获取UDS服务配置信息
 * @param[out] m_pSupServItem 支持的服务项数量
 * @return 服务配置表指针
 */
tUDSService *UDS_GetUDSServiceInfo(uint8_t *m_pSupServItem);

/**
 * @brief 设置UDS消息接收标志
 * @param[in] i_setValue 设置值(true/false)
 */
extern void UDS_SetIsRxUdsMsg(const uint8_t i_setValue);

/**
 * @brief 判断是否接收到UDS消息
 * @return true-已接收，false-未接收
 */
extern uint8_t UDS_IsRxUdsMsg(void);

/**
 * @brief 设置否定响应码
 * @param[in] i_UDSServiceNum 服务编号
 * @param[in] i_erroCode 错误码
 * @param[out] m_pstPDUMsg PDU消息指针
 */
extern void UDS_SetNegativeErroCode(const uint8_t i_UDSServiceNum,
                                    const uint8_t i_erroCode,
                                    tUdsAppMsgInfo *m_pstPDUMsg);

/**
 * @brief UDS系统滴答控制，需在定时中断中调用
 */
extern void UDS_SystemTickCtl(void);

/**
 * @brief 获取UDS S3水印定时器时间(ms)
 * @return 水印定时器时间(ms)
 */
extern uint32_t UDS_GetUDSS3WatermarkTimerMs(void);

/**
 * @brief 向主机发送UDS消息请求进入bootloader模式
 * @return true-发送成功，false-发送失败
 */
extern bool UDS_TxMsgToHost(void);
//******************************** 函数声明 ***********************************//

#if defined (__cplusplus)
}
#endif


#endif /* UNIFIED_STACK_UDS_STACK_UDS_INC_UDS_APP_CFG_H_ */
