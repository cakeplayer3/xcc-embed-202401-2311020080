# 实验三 · PWM 呼吸灯（STM32F103ZET6 版）

原工程来自 `luoxueshangcheng/xcc-embed-202401-2411020015`（STM32F407ZET6 / HAL），
这里改写为 **STM32F103ZET6 + HAL + Keil MDK-ARM**，功能与实验要求一致：
三种模式（常亮 / 1Hz 闪烁 / 呼吸），按 K1 循环切换，LCD 实时显示模式、CCR 与占空比。

## 一、硬件与引脚（沿用实验板丝印）

| 功能 | 引脚 | 说明 |
|---|---|---|
| K1 | **PE0** | 上拉输入，下降沿中断（EXTI0） |
| L7 | **PF6** | 低电平点亮，软件 PWM 输出 |
| LCD | FSMC Bank1 **NE4** | ILI9341，16 位总线，RS = FSMC_A6 |
| 数码管 | FSMC Bank1 NE3 | 本实验未使用，FSMC 时序里已配好 |

## 二、与 F407 版的差异（关键）

| 项目 | F407 原版 | F103 本版 |
|---|---|---|
| 主频 | 168 MHz | **72 MHz**（F103 上限） |
| LED 驱动 | **TIM10_CH1** 硬件 PWM（PF6 是 TIM10 通道） | F103 **没有 TIM10**，PF6 也没有定时器通道 → 用 **TIM3 20 kHz 中断做软件 PWM**，100 级占空比 ≈ 200 Hz 刷新，肉眼无闪烁 |
| 时基 | TIM6 1 ms | TIM6 1 ms（PSC=71, ARR=999） |
| FSMC | 直接写 BCR/BTR/BWTR | 同样直接写寄存器（F1/F4 的 FSMC 寄存器结构一致），只是 GPIO 没有 Alternate 字段 |

> 软件 PWM 的开销：20 kHz 中断，每次只做一次比较和写 BSRR，约占 CPU 1~2%，不影响按键与 LCD。

## 三、编译

```
MDK-ARM\08-10_02_PWM_BreathingLED.uvprojx
```
- 器件：STM32F103ZE
- 编译器：ARMCC / ARMCLANG 均可
- 实测：`Code=6144  RO=2252  RW=48  ZI=1168`，**0 Error 0 Warning**

命令行编译：
```bat
"C:\Keil_v5\UV4\UV4.exe" -b "08-10_02_PWM_BreathingLED.uvprojx" -j0 -o build_out.txt
```

## 四、现象

- 上电：L7 常亮（模式 ON），LCD 显示 `PWM BREATHING LED / MODE: ON / CCR1: 100/100 / DUTY: 100%`
- 按 K1：切换 BLINK（1 Hz）→ BREATH（2 秒一个来回）→ ON
- 呼吸时 LCD 上的 CCR / DUTY 同步变化

## 五、目录

```
08-10_02_PWM_BreathingLED/
├─ Core/Inc, Core/Src        应用 + HAL 配置（F103）
├─ Drivers/                  STM32F1xx HAL + CMSIS（F103）
└─ MDK-ARM/                  Keil 工程 + startup_stm32f103xe.s
```

> 说明：本工程是**手工移植**，没有重新用 CubeMX 生成 `.ioc`；
> 因此目录里没有 `.ioc` 文件，时钟与外设配置直接写在 `main.c / gpio.c / fsmc.c` 里。
