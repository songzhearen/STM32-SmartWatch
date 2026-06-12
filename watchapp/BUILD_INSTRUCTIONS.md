# OpenWatch Qt 应用 - 编译说明

## Phase 2 代码完成情况

已完成的代码实现（但在当前 GCC 8.1.0 环境中无法编译）：

### 新增文件（Phase 2 Bluetooth 层）

1. **BluetoothService.{h,cpp}** ✅
   - 完整的 QtBluetooth 集成
   - RFCOMM 连接管理（连接、断开、重连）
   - 发送 CONNECTION_KEY、HEART_KEY、名字、时间、健康数据包
   - 连接状态管理和信号发射

2. **ProtocolParser.{h,cpp}** ✅
   - 环形缓冲区（最大 811 字节）
   - 帧界限检测（0xA0）
   - PPG 数据聚合（5 × 800 字节包）
   - 帧就绪信号

3. **BluetoothProtocolBridge.{h,cpp}** ✅
   - 常数定义：设备地址、RFCOMM UUID、缓冲区大小、计时器间隔
   - 与 Android 源码保持字节级一致

4. **更新的文件**

   - [BluetoothService.h](BluetoothService.h) - 扩展信号/槽定义
   - [BluetoothService.cpp](BluetoothService.cpp) - 实现完整的蓝牙逻辑
   - [main.cpp](main.cpp) - 更正信号连接
   - [CMakeLists.txt](CMakeLists.txt) - 添加 Qt6::Bluetooth

### 编译问题

**GCC 8.1.0 与 Qt 6.9.3 MinGW 不兼容**

错误：Qt 6.9.3 中的 `static_assert` 检查需要特定的 noexcept 处理，而 GCC 8.1.0 不支持。

```
<Qt installation>/include/QtCore/qmetatype.h:534:5: error: static assertion failed:
Use *_NON_NOEXCEPT version of the macro, or make the helper function noexcept
```

## 推荐编译环境

### 选项 1：Qt Creator（推荐）
1. 下载安装 [Qt 在线安装程序](https://www.qt.io/download-open-source)
2. 安装 Qt 6.9.3 with MinGW 13.1.0（自动包含兼容编译器）
3. 在 Qt Creator 中打开 `CMakeLists.txt`
4. 构建（Qt Creator 会自动处理依赖）

### 选项 2：手动 MinGW 升级（当前系统）
1. 升级 MinGW 中的 GCC 到 13+
   ```powershell
   # 使用 msys2 或下载 mingw-w64-x86_64-gcc-13.x.x
   ```
2. 验证 g++ 版本
   ```bash
   g++ --version  # 应显示 GCC 13.x.x 或更新
   ```
3. 清理并重新配置
   ```bash
   cd watchandroidappQT
   rm -Recurse build
   cmake -B build -G "MinGW Makefiles" -DCMAKE_PREFIX_PATH="<Qt>/mingw_64"
   cd build
   mingw32-make -j4
   ```

### 选项 3：Qt for Android
适用于 Android 设备/模拟器：
```bash
cmake -B build_android \
  -DCMAKE_TOOLCHAIN_FILE="<Qt>/android_arm64_v8a/lib/cmake/Qt6/qt.toolchain.cmake" \
  -G "MinGW Makefiles"
cd build_android
mingw32-make
```

### 选项 4：MSVC 编译器
如果已安装 Visual Studio：
```bash
cmake -B build_msvc -G "Visual Studio 17 2022"
cmake --build build_msvc --config Release
```

## 编译步骤（假设使用 GCC 13+ 或 Qt Creator）

1. **配置**
   ```bash
   cd "<project>/watchapp"
   mkdir build
   cd build
   cmake .. -DCMAKE_PREFIX_PATH="<Qt>/mingw_64"
   ```

2. **编译**
   ```bash
   mingw32-make -j4
   ```

3. **运行**
   ```bash
   appwatchandroidappQT.exe
   ```

## Phase 2 实现细节

### 协议流程（字节级与 Android 一致）

```
状态机：
1. WAITING → 连接设备
2. CONNECT → 发送 CONNECTION_KEY (0xA0)
3. 设备回复 → 检查 rxBuffer[4] == 0x01
   - 若接受：发送 NAME + TIME 包，启动 800ms 心率定时器
   - 若拒绝：发送 REJECT 信号，断开
4. DATA → 聚合 5 个 800 字节的 PPG 包
5. 触发算法 → 发送 HEALTH 包（心率、SpO2）
```

### 关键参数（从 Android 原型提取）

| 参数 | 值 | 来源 |
|------|-----|------|
| RX_BUFFER_SIZE | 811 | PPGAlgorithms.java |
| EACH_PACKET_SIZE | 800 | BluetoothThread.java |
| SUM_PACKET_COUNT | 5 | rxParser 聚合逻辑 |
| HEART_REFRESH_TIME | 800ms | 定时器间隔 |
| 设备地址 | 00:00:00:00:00:00 | 请替换为自己的手表蓝牙地址 |
| RFCOMM UUID | 00001101-0000-1000-8000-00805F9B34FB | 标准 RFCOMM |
| 连接重试 | 最多 5 次 | 500ms 间隔 |

### 信号流

```
BluetoothService
├─ connectionEstablished()     → WatchDataManager.setIsConnected(true)
├─ dataReceived(frame)        → QML 更新
├─ firstPacketReceived()      → 启动心率定时器、发送名字时间包
├─ healthDataReady(hr, spo2)  → AlgorithmBridge
└─ disconnected()             → WatchDataManager.setIsConnected(false)
```

## 验证编译成功

编译完成后应生成：
- `build/appwatchandroidappQT.exe` （Windows）
- 或 `build/appwatchandroidappQT` （Linux）

执行 `./appwatchandroidappQT --help` 验证可执行文件有效。

## 下一步 (Phase 3+)

- 集成 PPG 算法库 (app/src/main/jni/ppg/)
- 实现 AlarmService 持久化
- 添加 QML UI 控件与 Bluetooth 状态同步
- Android 特定权限处理 (Manifest.xml)

## 故障排除

| 错误 | 解决方案 |
|-----|--------|
| `Could NOT find Qt6` | 检查 `-DCMAKE_PREFIX_PATH` 指向正确的 Qt 安装目录 |
| `QBluetoothSocket: not found` | 确保 Qt6 包含 Bluetooth 模块 |
| MOC 生成失败 | 升级 MinGW GCC 版本到 13+ |
| 设备连接超时 | 检查蓝牙设备地址 (`00:00:00:00:00:00`) 和 RFCOMM UUID |

