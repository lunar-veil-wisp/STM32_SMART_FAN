# STM32 智能温控小风扇 (Smart Fan V2.0)

[![MCU](https://img.shields.io/badge/MCU-STM32F103C8T6-03234B?style=flat-square&logo=stmicroelectronics)](https://www.st.com/en/microcontrollers-microprocessors/stm32f103c8.html)
[![Framework](https://img.shields.io/badge/Library-STM32%20HAL-007ACC?style=flat-square)](https://www.st.com/)
[![Toolchain](https://img.shields.io/badge/IDE-Keil%20MDK--ARM%20AC5-2E8B57?style=flat-square)](https://www.keil.com/)
[![Version](https://img.shields.io/badge/Release-V2.0%20Hardware%20Verified-success?style=flat-square)](#迭代路线图-roadmap)
[![License](https://img.shields.io/badge/License-MIT-blue?style=flat-square)](LICENSE)

基于 **STM32F103C8T6 + HAL 库** 实现的闭环智能温控风扇系统。系统集成热敏电阻温度采集、旋转编码器人机交互、TB6612 PWM 无级调速、0.96 寸硬件 I2C OLED 实时显示以及 RGB / 有源蜂鸣器三级声光状态反馈。

> 本项目重点实践了真实硬件环境下的**抗干扰与信号调理**——包括针对直流有刷电机电刷火花 EMI 的隔离排查与软硬协同滤波，以及针对 1 kHz PWM 拍频导致 ADC 抖动的二级复合滤波设计。

---

## 目录

- [核心功能特性 (V2.0)](#核心功能特性-v20)
- [系统架构与控制状态机](#系统架构与控制状态机)
- [硬件引脚分配与电路设计](#硬件引脚分配与电路设计)
- [工程排错与优化亮点 (Debugging Log)](#工程排错与优化亮点-debugging-log)
- [快速构建与烧录](#快速构建与烧录)
- [迭代路线图 (Roadmap)](#迭代路线图-roadmap)

---

## 核心功能特性 (V2.0)

- **双模式无缝切换 (`AUTO / MANUAL`)**：`PB1` 微动按键消抖切换工作模式；手动风速独立记忆 (`manual_speed`)，切入自动模式后再切回手动不会丢失原风速设定。
- **旋转编码器“一钮两用”**：
  - `AUTO` 模式：顺/逆时针调节起转温度阈值 `LIM`（步长 `1`，`0~100` 限幅防下溢）；
  - `MANUAL` 模式：顺/逆时针调节目标风速 `SPD`（步长 `5`，`0~100` 限幅防下溢）。
- **死区补偿自动温控调速**：在 `AUTO` 模式下，温度低于阈值停转（TB6612 自由滑停）；达到阈值后以基础起转占空比 `30%` 跨越 130 电机启动死区，并按温差线性加速（`30 + (TEMP - LIM) × 5`，封顶 `100%`）。
- **复合抗干扰与信号滤波**：
  - 编码器外部中断 (`EXTI3`)：`15 ms` 时间戳门卫 + `0.2 ms` 延时二次采样，彻底滤除电机电刷微秒级毛刺；
  - 温度采集 (`ADC1_IN0`)：单周期 `16` 次均值滤波 + 跨周期一阶惯性低通滤波（`7/8` 旧值阻尼 + `1/8` 新值，带冷启动初始化）。
- **声光三级安全联动**：
  - 🟢 **绿灯常亮 + 静音**：低温待机（`fan_speed == 0` 且未超温）；
  - 🔵 **蓝灯常亮 + 静音**：正常吹风运转（`fan_speed > 0` 且未超温）；
  - 🔴 **红灯常亮 + 蜂鸣器报警**：高温警戒（`temp_index >= 55`，**最高优先级**，即使手动停转仍强制报警）。
- **硬件 I2C OLED V2 界面**：`400 kHz` 硬件 I2C 驱动 SSD1306，自定义精简 `5×7` 点阵字库，同屏实时刷新模式、风速、当前温度与起转阈值。

---

## 系统架构与控制状态机

### 1. 信号流与模块交互

```mermaid
flowchart LR
    subgraph Input["传感与输入层"]
        NTC["热敏电阻模块<br/>PA0 · ADC1_IN0"]
        ENC["旋转编码器<br/>PA3 EXTI3 / PA1 DIR"]
        KEY["模式按键<br/>PB1 · Pull-up"]
    end

    subgraph Core["STM32F103C8T6 控制核心 (72 MHz)"]
        FILT["二级温度滤波<br/>16次均值 + 7/8 一阶低通"]
        EMI["EXTI 抗毛刺门卫<br/>15ms + 0.2ms 二次确认"]
        CTRL["温控决策 & 死区补偿<br/>AUTO / MANUAL 双态机"]
        SAFE["安全仲裁器<br/>超温最高优先级"]
    end

    subgraph Output["执行与人机反馈层"]
        MOTOR["TB6612 + 130 电机<br/>PA2 1kHz PWM + PB12/13"]
        OLED["0.96寸 OLED (0x78)<br/>PB6/PB7 · I2C1 400kHz"]
        RGB["共阳极 RGB 灯<br/>PB15(R) PA8(G) PA11(B)"]
        BUZ["有源蜂鸣器<br/>PB14 · 低电平有效"]
    end

    NTC --> FILT --> CTRL
    ENC --> EMI --> CTRL
    KEY --> CTRL
    CTRL --> MOTOR
    CTRL --> OLED
    FILT --> SAFE
    CTRL --> SAFE
    SAFE --> RGB
    SAFE --> BUZ
```

### 2. 声光状态优先级逻辑

```mermaid
flowchart TD
    A["读取滤波后 temp_index 与当前 fan_speed"] --> B{"temp_index >= temp_alarm (55) ?"}
    B -- 是 (最高优先级) --> C["🔴 红灯亮 + 蜂鸣器报警<br/>RGB_set(1,0,0) / buzzer_Set(1)"]
    B -- 否 --> D{"fan_speed == 0 ?"}
    D -- 是 --> E["🟢 绿灯待机 + 静音<br/>RGB_set(0,1,0) / buzzer_Set(0)"]
    D -- 否 --> F["🔵 蓝灯吹风 + 静音<br/>RGB_set(0,0,1) / buzzer_Set(0)"]
```

---

## 硬件引脚分配与电路设计

<p align="center">
  <img src="docs/pinout.svg" alt="STM32F103C8T6 LQFP48 Pinout" width="100%"/>
</p>

### 外设与时钟参数
- **系统时钟**：HSE `8 MHz` 经 PLL `×9` 倍频至 `72 MHz`；`APB1 = 36 MHz`，`APB2 = 72 MHz`，`ADC = 12 MHz`（`PCLK2 / 6`）。
- **PWM 定时器**：`TIM2_CH3`，`PSC = 71`，`ARR = 999` → 精准 `1 kHz` PWM，比较值 `CCR3 = speed × 10`。

### 完整引脚清单

| 模块名称 | 模块引脚 | STM32 / 电源引脚 | CubeMX 配置 | 硬件防坑说明 |
| :--- | :--- | :--- | :--- | :--- |
| **ST-LINK V2** | `SWDIO / SWCLK` | `PA13 / PA14` | `SYS -> Serial Wire` | `3.3V` 供逻辑，`5.0V` 独立供电机 `VM`（共地） |
| **0.96 寸 OLED** | `SCL / SDA` | `PB6 / PB7` | `I2C1` (`Fast 400 kHz`) | 设备地址 `0x78`，`3.3V` 供电 |
| **热敏电阻模块** | `AO` | `PA0` | `ADC1_IN0` | 上电校准 (`HAL_ADCEx_Calibration_Start`) |
| **模式按键** | 微动开关 | `PB1` / `GND` | `GPIO_Input` (`Pull-up`) | 按下为低电平，切换 `AUTO / MANUAL` |
| **5 脚旋转编码器** | `A` (脉冲) / `B` (方向) | `PA3` / `PA1` | `EXTI3` (`Falling+PU`, Prio `2`) / `Input (PU)` | 避开 `PB1` 占用的 `EXTI1`；`VCC` 严禁接 `5V` |
| **TB6612 + 130 电机** | `PWMA` / `AIN1, AIN2` | `PA2` / `PB12, PB13` | `TIM2_CH3` / `Output (Low)` | `VM` 接独立 `5V`，`STBY` 接 `3.3V`；停机双低自由滑停 |
| **有源蜂鸣器** | `I/O` | `PB14` | `GPIO_Output` (**默认 `High`**) | 板载 PNP 驱动低电平响；默认高电平防上电乱叫 |
| **共阳极 RGB 灯** | `R / G / B` | `PB15 / PA8 / PA11` | `GPIO_Output` (**默认 `High`**) | 公共脚接 `3.3V`，三路各串 `1kΩ` 限流电阻，低电平点亮 |

> **远期引脚规划**：已全局预留 `PB8` (`TIM4_CH3` 摇头舵机)、`PB10` (按键 2)、`PA9/PA10` (`USART1`)、`PA4~PA7` (`SPI1` W25Q Flash)，后续迭代零重布线成本。

---

## 工程排错与优化亮点 (Debugging Log)

### 1. 130 直流电机电刷 EMI 导致编码器误触发狂飙
- **异常现象**：电机一旦起转，即使完全不碰旋转编码器，风速值每隔 `~15 ms` 自动加一档，迅速直冲 `100%`。
- **排查定位（控制变量隔离法）**：怀疑电机启动反电动势或电刷换向火花通过电源/空间耦合至 `PA3` 中断脚。拔除电机两根动力线后仅保留 TB6612 空载 PWM 输出，误触发瞬间消失——**实锤为有刷电机电刷 EMI 微秒级负向毛刺触发了 `EXTI3` 下降沿中断**。
- **软硬协同解决方案**：
  1. **物理隔离**：将电机供电线与编码器信号线在面包板上物理分开，动力电源 `5V` 与逻辑 `3.3V` 分路供电并单点共地；
  2. **软件二级滤毛刺**（[Core/Src/main.c](Core/Src/main.c) `HAL_GPIO_EXTI_Callback`）：
     - 第一道门卫：`HAL_GetTick()` 判断距上次有效脉冲 `< 15 ms` 直接丢弃（中断内严禁调用 `HAL_Delay`）；
     - 第二道确认：插入 `for (volatile uint16_t i = 0; i < 2000; i++);` 约 `0.2 ms` 短延时后二次回读 `PA3`，若引脚已弹回高电平，则判定为微秒级电刷假毛刺直接 `return`。
- **工程权衡**：实测彻底消除误触发，极快连拧时偶发漏计 1 格属于纯软件延时滤波的合理权衡。

### 2. 1 kHz PWM 拍频引起 ADC 温度读数抖动与风速快闪
- **异常现象**：电机运转在 `TEMP ≈ 60` 附近时，`TEMP` 在 `57~62` 之间高频来回跳变，经调速斜率 `×5` 放大后，`SPD` 在 `70~90` 之间剧烈快闪。
- **根因分析**：
  - 最初引入 **16 次连续均值滤波**（`Read_Temp_ADC`），但实测抖动仍未彻底平息；
  - 计算采样耗时：`ADC` 时钟 `12 MHz`，单次转换仅微秒级，16 次连续采样总耗时仅约 **`0.1 ms`**，远小于电机 **`1 kHz` PWM 的 `1 ms` 周期**。因此 16 次采样全部落在 PWM 导通（电源压降）或关断（电压回弹）的同一相位内，与 `100 ms` 主循环形成**拍频混叠**。
- **二级复合滤波方案**：
  - 在内层 16 次均值滤波（`uint32_t` 累加防溢出、`16` 为 $2^4$ 利于移位优化）的基础上，外层叠加 **跨周期一阶惯性低通滤波（EMA）**：
    ```c
    smooth_adc = (smooth_adc * 7 + raw_adc) / 8;
    ```
  - 配合 `if (smooth_adc == 0) smooth_adc = raw_adc;` **冷启动初始化**，避免上电时温度示数从 `0` 缓慢爬坡。
- **效果**：跨约 `0.8 s` 时间常数平滑掉 PWM 拍频与电刷电源纹波，温度与风速示数稳定，且手捏升温响应灵敏。

### 3. 其他嵌入式底层细节实践
- **EXTI 中断线避让**：STM32 同尾号引脚共享 EXTI 线（`PA1` 与 `PB1` 共用 `EXTI1`），因此将编码器中断脚定于 `PA3 (EXTI3)`、`B` 脚定于 `PA1`，规避中断冲突。
- **中断安全与无符号防下溢**：所有跨中断共享状态变量（`work_mode`、`fan_speed`、`temp_limit`、`manual_speed`）均显式标注 `volatile`；`uint8_t` 递减前严格执行下界判断，杜绝无符号下溢回绕至 `255`。
- **驱动层硬件抽象**：封装 `RGB_set(R, G, B)` 与 `buzzer_Set(on)`，将共阳极 LED / PNP 蜂鸣器的“低电平有效”逻辑屏蔽在底层，同时在 CubeMX 中将 4 个输出脚默认电平设为 `High`，避免上电瞬间误亮误鸣。

---

## 快速构建与烧录

> 为保持仓库轻量整洁，本仓库未提交约 65 MB 的 ST 官方 `Drivers/` 库文件及 Keil 编译中间产物。

1. **恢复 HAL 驱动库**：使用 **STM32CubeMX (6.11.1+)** 打开根目录的 [`project1.ioc`](project1.ioc)，直接点击 **`GENERATE CODE`** 自动补全 `Drivers/`。
2. **编译工程**：使用 **Keil MDK-ARM (AC5 / V5.06)** 打开 `MDK-ARM/project1.uvprojx`，按 `F7` 编译。
3. **烧录调试**：连接 ST-LINK V2（SWD 模式），按 `F8` 烧录运行。

---

## 迭代路线图 (Roadmap)

- [x] **V1.0 基础框架**：HSE 72 MHz 时钟树、硬件 I2C1 OLED 驱动、ADC1 温度采集、模式按键、TIM2 PWM 电机调速。
- [x] **V2.0 闭环温控与声光反馈**（当前版本）：
  - [x] 旋转编码器 `EXTI3` 一钮两用 + 电机 EMI 软硬协同滤波；
  - [x] 16 次均值 + 一阶低通二级温度滤波 + 电机死区补偿自动调速；
  - [x] 共阳极 RGB 三态指示 + 有源蜂鸣器最高优先级超温报警；
  - [x] OLED V2 同屏显示模式/风速/温度/阈值。
- [ ] **V3.0 工程化重构与进阶外设**（规划中）：
  - [ ] 驱动代码模块化拆分（`bsp_oled / bsp_motor / bsp_sensor / bsp_alarm`）；
  - [ ] 基于 `HAL_GetTick()` 的非阻塞时间片调度与按键状态机（消除 `HAL_Delay` 与 `while` 阻塞）；
  - [ ] `USART1` 串口协议交互（上位机曲线监测与指令遥控）；
  - [ ] `SPI1` 外接 W25Q Flash 实现阈值掉电保存；
  - [ ] `TIM4_CH3` 舵机自动摇头功能。
