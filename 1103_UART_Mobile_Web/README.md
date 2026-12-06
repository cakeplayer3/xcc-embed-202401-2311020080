# 实验四 · 串口上报 + 手机网页监测（STM32F103ZET6 版）

原工程来自 `luoxueshangcheng/xcc-embed-202401-2411020015`（STM32F407ZET6 / HAL），
这里改写为 **STM32F103ZET6 + HAL + Keil MDK-ARM**，功能保持一致：

- 6 位数码管显示时间（TIM7 逐位扫描，1 ms/位）
- TFT LCD（ILI9341，FSMC NE4）显示大字时间、日期、温湿度、串口状态
- DHT11 单总线读温湿度（PC13，DWT 计周期测脉宽）
- USART1（PA9/PA10，115200）与 WiFi/上位机通信：上行 `ACK` / `ENV`，下行日期包校时
- 三个按键：PE0 = 时+，PE1 = 分+，PE2 = 秒+（EXTI，主循环消抖）
- PF0 心跳灯（每秒翻转，肉眼确认程序在跑）

## 一、引脚

| 功能 | 引脚 |
|---|---|
| USART1 TX / RX | **PA9 / PA10**（115200-8-N-1） |
| 数码管（FSMC NE3） | 0x6800 0000，16 位 |
| LCD（FSMC NE4） | 0x6C00 0000，RS = FSMC_A6 |
| DHT11 数据 | **PC13**（开漏 + 上拉） |
| 按键 K1/K2/K3 | **PE0 / PE1 / PE2** |
| 心跳灯 | **PF0** |

## 二、与 F407 版的差异（关键）

| 项目 | F407 原版 | F103 本版 |
|---|---|---|
| 主频 | 168 MHz（PLL 4/168/2/4） | **72 MHz**（HSE 8 MHz × 9） |
| APB 分频 | APB1 /4、APB2 /2 | APB1 /2（36 MHz，定时器 72 MHz）、APB2 /1（72 MHz） |
| TIM6（1 s 时钟） | PSC=0 / ARR=65535（原工程默认值） | **PSC=7199 / ARR=9999 → 精确 1 s** |
| TIM7（1 ms 扫描） | PSC=0 / ARR=65535 | **PSC=71 / ARR=999 → 精确 1 ms** |
| GPIO | 需要 `.Alternate = GPIO_AFx` | F1 无此字段，复用模式由外设固定 |
| GPIOH 时钟 | F407 有 GPIOH | **F103ZE 没有 GPIOH**，已删除该行 |
| FSMC | 寄存器 BCR/BTR/BWTR | 相同（F1/F4 结构一致） |
| MSP | AFSEL 选择复用号 | 改为直接 AF_PP + 固定复用，并打开 AFIO 时钟 |

> 时间基准修正说明：原工程的 TIM6/TIM7 初值是 CubeMX 默认的「预分频 0 / 周期 65535」，
> 直接搬到 F103 会导致走时严重偏快；本版按 72 MHz 重新计算了 PSC/ARR，使 TIM6 = 1 s、TIM7 = 1 ms，
> 与代码里 `tick_1s` / `Dsg_ScanStep()` 的设计意图一致。

## 三、编译

```
MDK-ARM\1103_UART_Mobile_Web.uvprojx
```
- 器件：STM32F103ZE
- 实测：`Code=10644  RO=2396  RW=44  ZI=1676`，**0 Error 0 Warning**

## 四、上电现象

```
串口 115200 输出：
HELLO,STM32F103ZET6,LAB7
ACK,<序号>,<时>,<分>,<秒>
ENV,<温度>,<湿度>
```

- LCD：左侧大字时间、日期，右侧温湿度与串口状态
- 数码管：与 LCD 同步显示 HH-MM-SS
- PF0：1 Hz 心跳闪烁
- 按 K1/K2/K3：时/分/秒 +1，并立即回一包 ACK

## 五、目录

```
1103_UART_Mobile_Web/
├─ Core/Inc, Core/Src    main / gpio / usart / tim / fsmc / lcd / dsg / dht11 / it / msp
├─ Drivers/              STM32F1xx HAL + CMSIS
└─ MDK-ARM/              Keil 工程 + startup_stm32f103xe.s
```

> 说明：手工移植，未用 CubeMX 重新生成 `.ioc`；配置都写在源码里。
