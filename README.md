# STM32 智能温控小风扇 (Smart Fan V2.0)

[![MCU](https://img.shields.io/badge/MCU-STM32F103C8T6-03234B?style=flat-square&logo=stmicroelectronics)](https://www.st.com/en/microcontrollers-microprocessors/stm32f103c8.html)
[![Framework](https://img.shields.io/badge/Library-STM32%20HAL-007ACC?style=flat-square)](https://www.st.com/)
[![Toolchain](https://img.shields.io/badge/IDE-Keil%20MDK--ARM%20AC5-2E8B57?style=flat-square)](https://www.keil.com/)
[![Version](https://img.shields.io/badge/Release-V2.0%20Hardware%20Verified-success?style=flat-square)](https://github.com/lunar-veil-wisp/STM32_SMART_FAN/releases/tag/v2.0)
[![License](https://img.shields.io/badge/License-MIT-blue?style=flat-square)](LICENSE)

基于 **STM32F103C8T6 + HAL 库** 开发的闭环智能温控风扇系统。系统集成热敏电阻温度采集、旋转编码器人机交互、TB6612 PWM 无级调速、0.96 寸硬件 I2C OLED 实时显示以及 RGB / 有源蜂鸣器三级声光状态反馈。

> 本项目的核心工程实践聚焦于**真实硬件环境下的抗干扰与信号调理**：通过控制变量隔离法定位并治理 130 有刷电机电刷火花 EMI，并针对 1 kHz PWM 拍频引起的 ADC 读数抖动设计了 **16 次均值 + 7/8 一阶惯性低通二级复合滤波**。

---

## 实物演示 (Hardware Demo)

> **▶ 720P 30fps 带原声闭环实测视频**（点击播放器即可高清播放，开启右下角喇叭可听真实运转声）
> 演示流程：`手动模式切挡与调速` → `自动模式旋钮调 LIM 阈值 (50→52→49)` → `🟢 绿灯待机 / 🔵 蓝灯自动起转 (SPD: 30)` → `🌡️ 手捏升温实时线性加速 (TEMP: 49→54 · SPD: 30→55)`

https://github.com/user-attachments/assets/0d614de5-fda1-4421-be6b-856b03c5b310

<p align="center">
  <a href="https://github.com/lunar-veil-wisp/STM32_SMART_FAN/releases/download/v2.0/smart_fan_v2_demo.mp4">
    <img src="https://img.shields.io/badge/%E2%AC%87%20%E4%B8%8B%E8%BD%BD%20720P%20%E5%B8%A6%E5%A3%B0%E5%8E%9F%E7%89%88%E8%A7%86%E9%A2%91-40s%20%C2%B7%207.9MB%20MP4-E53935?style=for-the-badge" alt="Download Full 720P H.264 Demo Video"/>
  </a>
  &nbsp;
  <a href="https://github.com/lunar-veil-wisp/STM32_SMART_FAN/releases/tag/v2.0">
    <img src="https://img.shields.io/badge/GitHub%20Release-V2.0%20%E9%87%8C%E7%A8%8B%E7%A2%91-0366D6?style=for-the-badge&logo=github&logoColor=white" alt="V2.0 Release"/>
  </a>
</p>

<table>
  <tr>
    <td align="center" width="50%">
      <img src="docs/demo_running.jpg" alt="Smart Fan V2.0 Running Demo" width="100%"/><br/>
      <sub><b>上电实测特写</b>：OLED V2 实时显示 <code>MODE: AUTO / SPD: 0 / TEMP: 49 LIM: 50</code>，RGB 绿灯点亮（低温待机态）</sub>
    </td>
    <td align="center" width="50%">
      <img src="docs/demo_hardware.jpg" alt="Smart Fan V2.0 Full Hardware Topology" width="100%"/><br/>
      <sub><b>整机硬件拓扑</b>：STM32F103C8T6、ST-LINK V2、OLED、旋转编码器、TB6612 + 130 电机、热敏电阻与声光报警模块</sub>
    </td>
  </tr>
</table>

---

## 目录

- [核心功能特性 (V2.0)](#核心功能特性-v20)
- [系统架构与控制状态机](#系统架构与控制状态机)
- [硬件引脚分配与电路设计](#硬件引脚分配与电路设计)
- [核心源码亮点与工程排错 (Code & Debugging Highlights)](#核心源码亮点与工程排错-code--debugging-highlights)
- [快速构建与烧录](#快速构建与烧录)
- [迭代路线图 (Roadmap)](#迭代路线图-roadmap)

---

## 核心功能特性 (V2.0)

- **双模式无缝切换 (`AUTO / MANUAL`)**：`PB1` 微动按键消抖切换工作模式；手动风速独立记忆 (`manual_speed`)，切入自动模式后再切回手动不会丢失原风速设定。
- **旋转编码器“一钮两用”**：
  - `AUTO` 模式：顺/逆时针调节起转温度阈值 `LIM`（步长 `1`，`0~100` 限幅防下溢）；
  - `MANUAL` 模式：顺/逆时针调节目标风速 `SPD`（步长 `5`，`0~100` 限幅防下溢）。
- **死区补偿自动温控调速**：在 `AUTO` 模式下，温度低于阈值停转（TB6612 自由滑停）；达到阈值后以基础起转占空比 `30%` 跨越 130 电机启动死区，并按温差线性加速（`30 + (TEMP - LIM) × 5`，封顶 `100%`）。
- **二级抗干扰与信号滤波**：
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

## 核心源码亮点与工程排错 (Code & Debugging Highlights)

> 以下核心片段均摘自完整源码 [`Core/Src/main.c`](Core/Src/main.c)，点击小节标题中的链接即可直达对应源码行号。

### 1. 攻克 1 kHz PWM 拍频：ADC 16 次均值 + 7/8 一阶惯性低通二级滤波
- **真实问题**：电机运转在 `TEMP ≈ 60` 附近时，`TEMP` 在 `57~62` 间高频跳动，经温控斜率 `×5` 放大后导致 `SPD` 在 `70~90` 之间剧烈快闪。
- **根因定位**：先引入 `16` 次连续均值滤波后发现抖动仍未彻底消除——因为 ADC 时钟为 `12 MHz`，连续 16 次采样仅耗时约 **`0.1 ms`**，远小于电机 **`1 kHz` PWM 的 `1 ms` 周期**。整批采样容易全部落入 PWM 导通（电源微压降）或关断（电压回弹）的同一相位，与 `100 ms` 主循环形成**拍频混叠**。
- **解决方案**：在单次 16 点均值（压高频白噪声、`uint32_t` 防溢出、$2^4$ 移位优化）外层，叠加**跨周期一阶惯性低通滤波（`7/8` 旧值阻尼 + `1/8` 新值）**并加入冷启动初始化防上电爬坡：

> 源码直达：[`Read_Temp_ADC()` (`main.c#L178-L189`)](Core/Src/main.c#L178-L189) · [一阶低通平滑 (`main.c#L287-L298`)](Core/Src/main.c#L287-L298)

```c
// 第一级：16 次连续均值滤波（uint32_t 防溢出，16 = 2^4 利于编译器移位优化）
uint16_t Read_Temp_ADC(void)
{
    uint32_t sum = 0;
    for (uint8_t i = 0; i < 16; i++)
    {
        HAL_ADC_Start(&hadc1);
        HAL_ADC_PollForConversion(&hadc1, 50);
        sum += HAL_ADC_GetValue(&hadc1);
        HAL_ADC_Stop(&hadc1);
    }
    return (uint16_t)(sum / 16);
}

// 第二级：跨周期一阶惯性低通滤波（7/8 旧值阻尼，时间常数 ~0.8s，彻底消除 1kHz PWM 拍频）
static uint32_t smooth_adc = 0;
uint16_t raw_adc = Read_Temp_ADC();
if (smooth_adc == 0)
{
    smooth_adc = raw_adc; // 冷启动初始化：首帧直接锁定室温，避免从 0 缓慢爬坡
}
else
{
    smooth_adc = (smooth_adc * 7 + raw_adc) / 8;
}
adc_val = (uint16_t)smooth_adc;
temp_index = (uint8_t)((4095 - adc_val) * 100 / 4095);
```

---

### 2. 130 有刷电机电刷 EMI 隔离排查与 `EXTI3` 二级抗毛刺滤波
- **真实问题**：电机起转后，即使不碰旋钮，风速仍每隔 `~15 ms` 误触发自增并直冲 `100%`。
- **排查手段（控制变量隔离法）**：拔除电机两根动力线仅保留 TB6612 空载输出，误触发立即消失——**实锤为有刷电机电刷换向火花产生的微秒级负向毛刺触发了 `PA3` 下降沿中断**。
- **软硬协同治理**：强弱电线物理分离、独立 `5V` 动力供电共地；软件在 `HAL_GPIO_EXTI_Callback` 中实施 **`15 ms` 时间戳门卫 + `0.2 ms` `volatile` 空循环后二次电平确认**（中断内严禁 `HAL_Delay`），并同时完成编码器**一钮两用**与无符号防下溢保护：

> 源码直达：[`HAL_GPIO_EXTI_Callback()` (`main.c#L615-L657`)](Core/Src/main.c#L615-L657)

```c
void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
    if (GPIO_Pin == GPIO_PIN_3)
    {
        static uint32_t last_tick = 0;
        uint32_t now = HAL_GetTick();
        if (now - last_tick < 15) return;                     // 第一道门卫：15ms 机械消抖

        for (volatile uint16_t i = 0; i < 2000; i++);         // ~0.2ms 短延时（volatile 防优化）
        if (HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_3) != GPIO_PIN_RESET)
            return;                                           // 第二道门卫：滤除电机微秒级 EMI 毛刺
        last_tick = now;

        if (work_mode == 1) {                                 // MANUAL 模式：调节 manual_speed (±5)
            if (HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_1) == GPIO_PIN_SET)
                manual_speed = (manual_speed <= 95) ? (manual_speed + 5) : 100;
            else
                manual_speed = (manual_speed >= 5) ? (manual_speed - 5) : 0; // 防无符号下溢
        } else {                                              // AUTO 模式：调节 temp_limit (±1)
            if (HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_1) == GPIO_PIN_SET)
                temp_limit = (temp_limit <= 99) ? (temp_limit + 1) : 100;
            else
                temp_limit = (temp_limit >= 1) ? (temp_limit - 1) : 0;
        }
    }
}
```
*(注：跨中断共享的 `work_mode`、`fan_speed`、`temp_limit`、`manual_speed` 均已声明为 `volatile`；`PA3` 避开了 `PB1` 占用的 `EXTI1` 中断线。)*

---

### 3. 130 电机死区补偿调速、底层极性抽象与超温最高优先级仲裁
- **死区补偿**：130 直流电机在占空比 `< 20%` 时静摩擦过大易堵转嗡鸣，跨过 `temp_limit` 后以 `30%` 起步并按温差 `×5` 线性加速，用 `uint16_t calc_speed` 防止乘法溢出再封顶至 `100%`。
- **底层硬件抽象与安全优先**：在 [`RGB_set()`](Core/Src/main.c#L202-L218) / [`buzzer_Set()`](Core/Src/main.c#L219-L225) 中统一封装共阳极与 PNP 低电平有效逻辑，主循环直接以语义化开关控制，并保证高温报警 `alarm_flag == 1` 享有最高抢占优先级：

> 源码直达：[温控决策与声光安全仲裁 (`main.c#L300-L349`)](Core/Src/main.c#L300-L349)

```c
if (work_mode == 1)
{
    fan_speed = manual_speed; // 手动风速独立记忆，切模式不丢失
}
else
{
    if (temp_index < temp_limit)
    {
        fan_speed = 0;        // 低温自由滑停 (TB6612 AIN1=0, AIN2=0)
    }
    else
    {
        uint16_t calc_speed = (uint16_t)(temp_index - temp_limit) * 5 + 30;
        fan_speed = (calc_speed > 100) ? 100 : (uint8_t)calc_speed;
    }
}
Motor_SetSpeed(fan_speed);

// 超温报警拥有最高优先级（即使手动停转仍强制红灯 + 蜂鸣器报警）
alarm_flag = (temp_index >= temp_alarm) ? 1 : 0;
if (alarm_flag == 1)       { RGB_set(1, 0, 0); buzzer_Set(1); } // 🔴 过热报警
else if (fan_speed == 0)   { RGB_set(0, 1, 0); buzzer_Set(0); } // 🟢 低温待机
else                       { RGB_set(0, 0, 1); buzzer_Set(0); } // 🔵 正常运转
```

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
  - [x] 16 次均值 + `7/8` 一阶低通二级温度滤波 + 电机死区补偿自动调速；
  - [x] 共阳极 RGB 三态指示 + 有源蜂鸣器最高优先级超温报警；
  - [x] OLED V2 同屏显示模式/风速/温度/阈值。
- [ ] **V3.0 工程化重构与进阶外设**（规划中）：
  - [ ] 驱动代码模块化拆分（`bsp_oled / bsp_motor / bsp_sensor / bsp_alarm`）；
  - [ ] 基于 `HAL_GetTick()` 的非阻塞时间片调度与按键状态机（消除 `HAL_Delay` 与 `while` 阻塞）；
  - [ ] `USART1` 串口协议交互（上位机曲线监测与指令遥控）；
  - [ ] `SPI1` 外接 W25Q Flash 实现阈值掉电保存；
  - [ ] `TIM4_CH3` 舵机自动摇头功能。
