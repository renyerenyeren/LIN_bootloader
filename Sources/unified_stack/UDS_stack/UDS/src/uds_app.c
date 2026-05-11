/*
 * uds_app.c
 *
 *  Created on: 2026年5月11日
 *      Author: redmiX
 */

//******************************** Includes *********************************//
#include "uds_app.h"
#include "uds_alg_hal.h"
#include "fls_app.h"
#include "TP.h"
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
//******************************** Variables ********************************//
//---------------------------------------------------------------------------//
//******************************** Functions ********************************//

/**
 * @brief UDS 应用层初始化
 *
 * 完成上电时必要的初始化工作，包括：
 * - 若使能延时跳转，计算跳转延时计数
 * - 安全算法 HAL 层（随机数、AES）初始化
 */
void UDS_Init(void)
{
#ifdef EN_DELAY_TIME
    ///< 预计算跳转到 APP 所需的延时计数器值
    gs_stJumpAPPDelayTimeInfo.jumpToAPPDelayTime = UdsAppTimeToCount(DELAY_MAX_TIME_MS);
#endif

    ///< 初始化安全算法 HAL 层
    UDS_ALG_HAL_Init();
}

/**
 * @brief UDS 协议栈主循环处理函数（ISO 14229）
 *
 * 该函数应在主循环或定时任务中周期性调用，负责：
 * - 检查 S3 超时并自动切回默认会话、清除安全等级
 * - 从传输层读取一帧诊断请求
 * - 匹配服务 ID，并进行地址模式、会话、安全等级等权限校验
 * - 调用相应的服务处理函数构造响应
 * - 最终发送响应数据
 */
void UDS_MainFun(void)
{
 
    tUdsAppMsgInfo stUdsAppMsg = {0u, 0u, {0u}, NULL};
    uint8_t UDSSerIndex = 0u;
    uint8_t UDSSerNum = 0u;
    uint8_t SupSerItem = 0u;
    tUDSService *pstUDSService = NULL_PTR;
    uint8_t isFindService = FALSE;

#ifdef EN_ALG_SW
    ///< 维持软件算法内部定时计数（如安全访问超时管理）
    UDS_ALG_HAL_AddSWTimerTickCnt();
#endif

    //1. S3 超时处理
    if(true == UDS_IsS3ServerTimeout())
    {
        //1.1 超时后强制切回默认会话
        UDS_SetCurrentSession(DEFALUT_SESSION);

        //1.2 清除安全访问等级
        UDS_SetSecurityLevel(NONE_SECURITY);

        //1.3 复位下载状态机
        Flash_InitDowloadInfo();
    }

    //2. 从传输层读取诊断请求
    if(true != TP_ReadAFrameDataFromTP(&stUdsAppMsg.xUdsId,
                                       &stUdsAppMsg.xDataLen,
                                        stUdsAppMsg.aDataBuf))
    {
        //2.1 未收到任何诊断请求，直接退出
        return;
    }
    
    //2.2 置位“已收到 UDS 消息”标志
    UDS_SetIsRxUdsMsg(true);

    //2.3 非默认会话下收到请求，重启 S3 定时器（保活）
    if(true != UDS_IsCurDefaultSession())
    {
        UDS_RestartS3Server();
    }

    //2.4 保存本次请求的 ID 类型（物理寻址/功能寻址）
    UDS_SaveRequestIdType(stUdsAppMsg.xUdsId);

    //3. 服务匹配与权限校验
    pstUDSService = UDS_GetUDSServiceInfo(&SupSerItem);
    UDSSerNum = stUdsAppMsg.aDataBuf[0u];  ///< 请求的服务 ID

    while((UDSSerIndex < SupSerItem) && (NULL_PTR != pstUDSService))
    {
        if(UDSSerNum == pstUDSService[UDSSerIndex].serNum)
        {
            UDSSerIndex++;
            continue;
        }

        isFindService = true;

        //3.1 检查请求地址类型（物理/功能）是否允许
        if(true != UDS_IsCurRxIdCanRequest(pstUDSService[UDSSerIndex].supReqMode))
        {
            UDS_SetNegativeErroCode(stUdsAppMsg.aDataBuf[0u], SNS, &stUdsAppMsg);
            break;
        }

        //3.2 检查当前会话是否允许该服务
        if(true != UDS_IsCurSessionCanRequest(pstUDSService[UDSSerIndex].sessionMode))
        {
            UDS_SetNegativeErroCode(stUdsAppMsg.aDataBuf[0u], SNS, &stUdsAppMsg);
            break;
        }

        //3.3 检查当前安全等级是否满足要求
        if(true != UDS_IsCurSecurityLevelRequest(pstUDSService[UDSSerIndex].reqLevel))
        {
            UDS_SetNegativeErroCode(stUdsAppMsg.aDataBuf[0u], SNS, &stUdsAppMsg);
            break;
        }

        //3.4 清空发送回调（由具体服务函数按需设置）
        stUdsAppMsg.pfUDSTxMsgServiceCallBack = NULL_PTR;

        //4. 执行服务处理函数
        if(NULL_PTR != pstUDSService[UDSSerIndex].pfSerNameFun)
        {
            pstUDSService[UDSSerIndex].pfSerNameFun((tUDSService *)&pstUDSService[UDSSerIndex],
                                                    &stUdsAppMsg);
        }
        else
        {
            UDS_SetNegativeErroCode(stUdsAppMsg.aDataBuf[0u], SNS, &stUdsAppMsg);
        }

        break;
    }

    //5. 服务未找到时的否定响应
    if(true != isFindService)
    {
        UDS_SetNegativeErroCode(stUdsAppMsg.aDataBuf[0u], SNS, &stUdsAppMsg);
    }

    //6. 发送响应（仅当响应长度非零时发送）
    if(0u != stUdsAppMsg.xDataLen)
    {
        stUdsAppMsg.xUdsId = TP_GetConfigTxMsgID();

        (void)TP_WriteAFrameDataInTP(stUdsAppMsg.xUdsId,
                                     stUdsAppMsg.pfUDSTxMsgServiceCallBack,
                                     stUdsAppMsg.xDataLen,
                                     stUdsAppMsg.aDataBuf);
    }
}
