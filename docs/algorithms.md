# 核心算法说明

本文描述 STM32 手表固件中使用的主要健康与运动算法。相关源码位于 `stm32watch/MyDrivers/MAX30102/health_algo.c`、`stm32watch/MyDrivers/KalmanFilter/Kalman.c` 和 `stm32watch/User/main.c`。

## PPG 心率与血氧算法

固件端基于 MAX30102 红外/红光 PPG 传感器，采样率约为 100 Hz。为适配无硬件 FPU 的 STM32F103C8T6，固件端算法以整数运算为主。

### DC 跟踪

使用指数移动平均去除 PPG 信号直流分量，系数为 `1/128`，时间常数约为 1.3 s：

```text
DC[n] = DC[n-1] + (x[n] - DC[n-1]) / 128
      = 127/128 * DC[n-1] + 1/128 * x[n]
```

源码参考：`health_algo.c`

### AC 信号提取

交流分量由原始采样减去 DC 基线得到：

```text
AC[n] = x[n] - DC[n]
```

### AC 包络跟踪

包络用于判断信号是否足够强，峰值立即跟随，非峰值时缓慢衰减：

```text
env[n] = |AC[n]|                                  , |AC[n]| > env[n-1]
env[n] = env[n-1] - env[n-1] / 256                , otherwise
```

当包络过低时停止峰值检测，避免手指未贴合或信号过弱时输出无效心率。

### 峰值检测与心率计算

固件检测 AC 信号由负到正的过零点作为心跳峰候选，并限制合法峰间隔：

```text
DeltaT_min = 100 * 60 / 200 = 30 samples
DeltaT_max = 100 * 60 / 40  = 150 samples
```

取最近若干个合法峰间隔求平均后计算心率：

```text
HR = fs * 60 / mean(DeltaT_peak_to_peak)
```

其中 `fs = 100 Hz`，结果限制在 40 到 200 BPM 范围内。

### SpO2 血氧估算

每一段采样窗口内分别计算红光和红外通道的 AC/DC 比值，再使用经验公式估算血氧：

```text
R = (AC_red / DC_red) / (AC_ir / DC_ir)
SpO2 = 110 - 25 * R
```

固件端输出限制在 94% 到 100% 的可显示范围内。

## 记步算法

记步算法基于 MPU6050 三轴加速度计，当前主要使用垂直方向加速度，经一维卡尔曼滤波后进行迟滞阈值检测。

### 一维卡尔曼滤波

预测：

```text
x_hat_minus[k] = x_hat[k-1]
P_minus[k] = P[k-1] + Q
```

更新：

```text
K[k] = P_minus[k] / (P_minus[k] + R)
x_hat[k] = x_hat_minus[k] + K[k] * (z[k] - x_hat_minus[k])
P[k] = (1 - K[k]) * P_minus[k]
```

项目中使用的主要参数：

| 参数 | 含义 | 当前值 |
| --- | --- | --- |
| `Q` | 过程噪声协方差 | `0.8` |
| `R` | 测量噪声协方差 | `900` |

源码参考：`Kalman.c`

### 迟滞阈值状态机

为避免传感器抖动重复计步，使用上下两个阈值形成迟滞区间：

| 条件 | 动作 |
| --- | --- |
| `x_hat >= -150` 且 `pedFlag == 0` | 步数加 1，`pedFlag = 1` |
| `x_hat < -250` 且 `pedFlag == 1` | `pedFlag = 0`，等待下一次触发 |

源码参考：`main.c`

### 距离换算

固件端使用固定步距近似：

```text
distance_km = steps * 0.00006
```

Qt App 端可按用户步幅计算：

```text
distance_km = steps * stride_cm / 100000
```

## App 端 PPG 算法

`watchapp/ppg/` 中包含 MATLAB Coder 生成的 C++ 算法，主要用于手机端对采集到的 PPG 数据做更重的离线/批量计算。它与固件端算法的定位不同：

| 位置 | 特点 |
| --- | --- |
| STM32 固件端 | EMA、过零检测、整数运算，适合实时低资源运行 |
| Qt App 端 | MATLAB Coder 生成算法，计算量更大，适合手机端处理更长数据窗口 |

## 数据流概览

| 步骤 | 模块 | 输出 |
| --- | --- | --- |
| PPG 采样 | MAX30102 | 红光/红外原始采样 |
| 固件健康算法 | `health_algo.c` | 心率、血氧 |
| 运动采样 | MPU6050 | 三轴加速度 |
| 运动滤波 | `Kalman.c` | 平滑后的加速度 |
| 状态机检测 | `main.c` | 步数 |
| 蓝牙协议 | USART2 + HC-05 | 21 字节定长帧 |
| Qt App | `BluetoothService` / `WatchDataManager` | UI 显示、历史/统计、闹钟配置 |
