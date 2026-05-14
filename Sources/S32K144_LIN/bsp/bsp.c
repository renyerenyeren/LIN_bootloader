/*
 * bsp.c
 *
 *  Created on: 2026年5月12日
 *      Author: redmiX
 */

//******************************** Includes *********************************//
#include "bsp.h"
#include "lin_if.h"
//******************************** Includes *********************************//
//---------------------------------------------------------------------------//
//******************************** Defines **********************************//
#define LPIT_CHANNEL        0UL
#define LPIT_Channel_IRQn   LPIT0_Ch0_IRQn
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
  void LPIT_ISR(void)
{
    //1. 清除 LPIT 通道中断标志（必须在中断入口立即清除，防止重入）
    LPIT_DRV_ClearInterruptFlagTimerChannels(INST_LPIT1, (1u << LPIT_CHANNEL));

    //2. 调用 LIN 驱动超时服务（依赖严格 1ms 节拍）
    LIN_DRV_TimeoutService(INST_LIN1);
}


 void BSP_init()
 {
    //1. 初始化时钟管理器
    //1.1 加载 PE 生成的时钟配置（含 SIRC/FIRC/PLL 及 PCC 外设门控）
    CLOCK_SYS_Init(g_clockManConfigsArr, CLOCK_MANAGER_CONFIG_CNT, g_clockManCallbacksArr, CLOCK_MANAGER_CALLBACK_CNT);
    //1.2 切换到配置 0（Run 模式：CORE_CLK=48MHz, BUS_CLK=24MHz）
    CLOCK_SYS_UpdateConfiguration(0U, CLOCK_MANAGER_POLICY_AGREEMENT);

    //2. 初始化引脚复用配置
    PINS_DRV_Init(NUM_OF_CONFIGURED_PINS, g_pin_mux_InitConfigArr);

    //3. 初始化 LPIT 定时器（1ms 周期中断源）
    //3.1 加载 LPIT 全局配置（debug/doze 模式行为）
    LPIT_DRV_Init(INST_LPIT1, &lpit1_InitConfig);
    //3.2 配置通道 0 为周期计数器，周期 1000us
    LPIT_DRV_InitChannel(INST_LPIT1, LPIT_CHANNEL, &lpit1_ChnConfig0);
    //3.3 注册 LPIT 中断服务程序到 NVIC
    INT_SYS_InstallHandler(LPIT_Channel_IRQn, &LPIT_ISR, (isr_t *)0);
    //3.4 启动 LPIT 通道 0 计数器
    LPIT_DRV_StartTimerChannels(INST_LPIT1, (1u << LPIT_CHANNEL));

    //4. 初始化 LIN 模块
    //4.1 加载 LIN 驱动配置（波特率、校验方式等）
    LIN_DRV_Init(INST_LIN1, &lin1_InitConfig0, &lin1_State);
    //4.2 注册 LIN 事件回调（帧头/收发完成/错误处理）
    LIN_DRV_InstallCallback(INST_LIN1, LINCallBack);
    //4.3 使能 LIN 模块中断
    LIN_DRV_EnableIRQ(INST_LIN1);
    //4.4 使能 LPUART2 接收/发送中断（LIN 底层串口）
    INT_SYS_EnableIRQ(LPUART2_RxTx_IRQn);

    
    //6. 初始化 Flash 控制器（供后续 UDS 下载/擦除使用）
    InitFlash();

    //5. 使能全局中断
    INT_SYS_EnableIRQGlobal();

 }

 void HardFault_Handler(void)
{
    // 死循环在这里，你就能看到真的是 HardFault
    while(1);
}

void BusFault_Handler(void)
{
    while(1);
}

void UsageFault_Handler(void)
{
    while(1);
}

void MemManage_Handler(void)
{
    while(1);
}