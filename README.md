# mySTM32watch

一个基于 STM32 的智能手表原型项目，包含手表端固件、Qt/QML 配套 App、PCB 工程与整理后的说明文档。

## 当前状态

- 单片机程序基于 `STM32F103C8T6` 编写，已通过面包板原型验证。
- PCB 基于 `STM32F030C8T6` 绘制，目前尚未经过实物打样和电气验证。

## 目录结构

| 路径 | 说明 |
| --- | --- |
| `stm32watch/` | STM32F103C8T6 Keil 工程源码 |
| `watchapp/` | Qt/QML 配套应用源码 |
| `watchapp/ppg/` | MATLAB Coder 生成的 PPG 算法代码 |
| `pcb/` | PCB 工程文件，目标主控为 STM32F030C8T6 |
| `docs/` | 项目说明、算法说明、硬件图片 |
| `docs/images/` | 原理图、PCB、面包板和 App 图片 |

## 功能概览

手表端固件实现了 OLED 页面显示、MAX30102 心率/血氧采样、MPU6050 记步、HC-05 蓝牙串口通信、RTC 闹钟、蜂鸣器和振动马达反馈。App 端使用 Qt/QML 编写，负责蓝牙连接、健康数据展示、PPG 波形显示、闹钟设置和用户参数管理。

通信采用蓝牙 SPP 串口透传，应用层使用 21 字节定长帧。

## 硬件说明

面包板验证版本：

![面包板测试](docs/images/breadboard-test.jpg)

PCB 设计版本：

![PCB 布局](docs/images/pcb-layout.png)

需要特别注意：当前固件工程面向 STM32F103C8T6，而 PCB 工程面向 STM32F030C8T6。两者外设库、引脚资源和寄存器配置不同，不能直接视作同一个硬件目标。PCB 打样前后应重新核对原理图、引脚映射、电源和下载接口。

更详细说明见 [硬件与原理图说明](docs/hardware.md)。

## 算法说明

固件端健康算法以低资源实时运行为目标，使用整数 EMA、过零检测、RMS 比值法等方法计算心率和血氧；记步算法使用 MPU6050 加速度数据，经一维卡尔曼滤波后通过迟滞阈值状态机计步。

App 端还包含 MATLAB Coder 生成的 PPG 算法，用于对更长窗口的数据做进一步处理。详见 [核心算法说明](docs/algorithms.md)。

## 构建提示

STM32 固件可使用 Keil uVision 打开 `stm32watch/Project.uvprojx`。

Qt App 可参考 `watchapp/BUILD_INSTRUCTIONS.md`。请根据自己的 Qt 安装位置设置 `CMAKE_PREFIX_PATH`。
