# 硬件与原理图说明

本仓库中的硬件资料分为两类：已在面包板上验证过的 STM32F103C8T6 原型，以及尚未打样验证的 STM32F030C8T6 PCB 设计。

## 验证状态

| 项目 | 主控 | 状态 |
| --- | --- | --- |
| 面包板原型 | STM32F103C8T6 | 已完成面包板连接与功能验证 |
| PCB 设计 | STM32F030C8T6 | 已绘制 PCB，尚未经过实物打样/焊接验证 |

## 原理图图片

原理图与测试图片已整理到 `docs/images/`：

| 模块 | 图片 |
| --- | --- |
| MCU | `docs/images/schematic-mcu.png` |
| 电源 | `docs/images/schematic-power.png` |
| 蓝牙 | `docs/images/schematic-bluetooth.png` |
| 串口通信 | `docs/images/schematic-uart.png` |
| 心率传感器 | `docs/images/schematic-heart-sensor.png` |
| 显示器 | `docs/images/schematic-display.png` |
| 运动传感器 | `docs/images/schematic-motion-sensor.png` |
| 蜂鸣器 | `docs/images/schematic-buzzer.png` |
| 马达 | `docs/images/schematic-motor.png` |
| 触控 | `docs/images/schematic-touch.png` |
| PCB 布局 | `docs/images/pcb-layout.png` |
| PCB 实物照片 | `docs/images/pcb-photo.jpg` |
| 面包板测试 | `docs/images/breadboard-test.jpg`、`docs/images/breadboard-test-1.jpg` |
| App 页面 | `docs/images/app-page.jpg` |

## 面包板原型

![面包板测试](images/breadboard-test.jpg)

面包板版本使用 STM32F103C8T6 作为主控，固件位于 `stm32watch/`。该版本用于验证 OLED 显示、MAX30102 心率/血氧采样、MPU6050 运动检测、HC-05 蓝牙通信、蜂鸣器/马达反馈与 RTC 闹钟等功能。

## PCB 设计

![PCB 布局](images/pcb-layout.png)

PCB 工程文件位于 `pcb/mywatch.epro2`，另保留 `pcb/mywatch.zip` 作为工程压缩包。该 PCB 是基于 STM32F030C8T6 绘制的硬件版本，与当前 `stm32watch/` 中的 STM32F103C8T6 固件并非完全同一目标芯片。使用 PCB 前需要重新核对引脚分配、电源、时钟、启动方式、下载接口与外设映射，并完成打样后的电气验证。

## 主要硬件模块

| 模块 | 当前用途 |
| --- | --- |
| STM32F103C8T6 | 面包板验证固件主控 |
| STM32F030C8T6 | PCB 设计主控，待验证 |
| SSD1306 OLED | 128x64 手表端信息显示 |
| MAX30102 | PPG 心率/血氧传感器 |
| MPU6050 | 加速度/姿态数据，当前用于记步 |
| HC-05 | 蓝牙 SPP 串口透传 |
| 蜂鸣器 | 按键/闹钟声音反馈 |
| 振动马达 | 闹钟和触觉反馈 |

## 注意事项

- PCB 尚未验证，不建议直接作为稳定硬件版本使用。
- F103 与 F030 外设资源、寄存器库和引脚映射不同，不能直接把当前 F103 工程当作 F030 PCB 固件烧录。
- 若后续要迁移到 PCB，需要新建或调整 STM32F030C8T6 工程，并逐项验证 I2C、UART、ADC、RTC、PWM 和下载接口。
