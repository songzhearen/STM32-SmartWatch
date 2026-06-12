import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

ApplicationWindow {
    visible: true
    width: 320
    height: 480
    title: qsTr("STM32Watch")

    // Apple Watch 风格：纯黑沉浸式背景
    color: "#000000"

    // PPG 波形数据缓存（带默认演示数据）
    property var irWaveformData: []
    property var redWaveformData: []

    // 蓝牙设备列表模型
    ListModel { id: btDeviceModel }

    // 蓝牙信号连接
    Connections {
        target: bluetoothService
        function onDeviceDiscovered(name, address) {
            // Avoid duplicates
            for (var i = 0; i < btDeviceModel.count; i++) {
                if (btDeviceModel.get(i).address === address) return
            }
            btDeviceModel.append({"name": name, "address": address})
        }
        function onDiscoveryFinished() {
            scanBtn.text = "扫描设备"
            scanBtn.enabled = true
        }
        function onConnectionEstablished() {
            btStatusText.text = "已连接"
            btStatusText.color = "#32D74B"
        }
        function onDisconnected() {
            btStatusText.text = "未连接"
            btStatusText.color = "#FF453A"
        }
        function onConnectionFailed(reason) {
            btStatusText.text = "连接失败: " + reason
            btStatusText.color = "#FF453A"
        }
    }

    // 生成默认 PPG 波形数据（模拟心跳波形）
    function generateDemoPpgData(sampleCount, baseline, amplitude) {
        var data = []
        for (var i = 0; i < sampleCount; i++) {
            var t = i / sampleCount
            // 模拟 PPG 心跳波形：主峰 + 重搏波
            var phase = (t * 8) % 1.0  // ~8个心跳周期
            var systolicPeak = Math.exp(-Math.pow((phase - 0.2) * 12, 2)) * amplitude
            var diastolicPeak = Math.exp(-Math.pow((phase - 0.45) * 16, 2)) * amplitude * 0.35
            var diastolicNotch = -Math.exp(-Math.pow((phase - 0.35) * 20, 2)) * amplitude * 0.08
            var noise = (Math.random() - 0.5) * amplitude * 0.05
            data.push(baseline + systolicPeak + diastolicPeak + diastolicNotch + noise)
        }
        return data
    }

    // 生成默认 HRV 散点数据
    function generateDemoHrvData(count) {
        var data = []
        var baseHr = 72
        for (var i = 0; i < count; i++) {
            var variation = Math.sin(i * 0.3) * 8 + (Math.random() - 0.5) * 12
            data.push(Math.max(55, Math.min(110, baseHr + variation)))
        }
        return data
    }

    Component.onCompleted: {
        // 初始化 PPG 默认波形数据
        irWaveformData = generateDemoPpgData(200, 0.3, 1.0)
        redWaveformData = generateDemoPpgData(200, 0.25, 0.8)
        irCanvas.requestPaint()
        redCanvas.requestPaint()

        // 初始化 HRV 默认散点数据
        hrvCanvas.hrPoints = generateDemoHrvData(30)
        hrvCanvas.requestPaint()
    }

    // 顶部状态栏
    RowLayout {
        id: statusBar
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.margins: 15

        Text {
            text: watchData.isConnected ? "已连接" : "未连接"
            color: watchData.isConnected ? "#32D74B" : "#FF453A"
            font.pixelSize: 14
            font.bold: true
        }
        Item { Layout.fillWidth: true }
        Text {
            text: watchData.stepCount + " 步"
            color: "#BF5AF2"
            font.pixelSize: 13
        }
        Text {
            text: watchData.battery + "%"
            color: watchData.battery > 20 ? "#FFFFFF" : "#FF453A"
            font.pixelSize: 14
        }
    }

    // 主内容区：平滑翻页视图
    SwipeView {
        id: swipeView
        anchors.top: statusBar.bottom
        anchors.bottom: pageIndicator.top
        anchors.left: parent.left
        anchors.right: parent.right
        clip: true

        // 页面 1：蓝牙设备选择
        Item {
            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 15
                spacing: 12

                // 页面标题
                Text {
                    text: "🔗 蓝牙设备选择"
                    color: "#FFFFFF"
                    font.pixelSize: 18
                    font.bold: true
                    Layout.alignment: Qt.AlignHCenter
                }

                // 当前连接状态卡片
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 80
                    color: "#1C1C1E"
                    radius: 16

                    RowLayout {
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 12

                        // 状态指示灯
                        Rectangle {
                            Layout.preferredWidth: 12
                            Layout.preferredHeight: 12
                            radius: 6
                            color: bluetoothService.isConnected ? "#32D74B" : "#FF453A"
                        }

                        // 连接信息
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 4

                            Text {
                                id: btStatusText
                                text: bluetoothService.isConnected ? "已连接设备" : "未连接"
                                color: "#FFFFFF"
                                font.pixelSize: 14
                                font.bold: true
                            }

                            Text {
                                text: bluetoothService.isConnected ? "数据传输中..." : "请选择要连接的设备"
                                color: "#8E8E93"
                                font.pixelSize: 11
                            }
                        }

                        // 断开按钮
                        Button {
                            text: "断开"
                            Layout.preferredWidth: 60
                            Layout.preferredHeight: 30
                            visible: bluetoothService.isConnected

                            background: Rectangle {
                                color: "#FF453A"
                                radius: 8
                            }

                            contentItem: Text {
                                text: parent.text
                                color: "#FFFFFF"
                                font.pixelSize: 11
                                font.bold: true
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                            }

                            onClicked: {
                                bluetoothService.disconnectDevice()
                            }
                        }
                    }
                }

                // 扫描控制区域
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 50
                    color: "#1C1C1E"
                    radius: 12

                    RowLayout {
                        anchors.fill: parent
                        anchors.margins: 8
                        spacing: 10

                        // 扫描按钮
                        Button {
                            id: scanBtn
                            text: "扫描设备"
                            Layout.fillWidth: true
                            Layout.preferredHeight: 36

                            background: Rectangle {
                                color: scanBtn.enabled ? "#0A84FF" : "#48484A"
                                radius: 18
                            }

                            contentItem: Text {
                                text: parent.text
                                color: "#FFFFFF"
                                font.pixelSize: 13
                                font.bold: true
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                            }

                            onClicked: {
                                btDeviceModel.clear()
                                text = "扫描中..."
                                enabled = false
                                bluetoothService.startDiscovery()
                            }
                        }

                        // 设备数量指示
                        Text {
                            text: btDeviceModel.count + " 台"
                            color: "#8E8E93"
                            font.pixelSize: 12
                            Layout.preferredWidth: 40
                            horizontalAlignment: Text.AlignRight
                        }
                    }
                }

                // 设备列表
                Rectangle {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    color: "#1C1C1E"
                    radius: 16

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 10
                        spacing: 8

                        // 列表标题
                        RowLayout {
                            Layout.fillWidth: true

                            Text {
                                text: "可用设备"
                                color: "#FFFFFF"
                                font.pixelSize: 14
                                font.bold: true
                            }

                            Item { Layout.fillWidth: true }

                            Text {
                                text: "点击连接"
                                color: "#8E8E93"
                                font.pixelSize: 11
                            }
                        }

                        // 设备列表视图
                        ListView {
                            id: deviceListView
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            clip: true
                            spacing: 6

                            model: btDeviceModel

                            delegate: Rectangle {
                                width: deviceListView.width
                                height: 60
                                radius: 12
                                color: deviceMouseArea.containsMouse ? "#2C2C2E" : "#1C1C1E"

                                // 设备项内容
                                RowLayout {
                                    anchors.fill: parent
                                    anchors.margins: 12
                                    spacing: 12

                                    // 设备图标
                                    Rectangle {
                                        Layout.preferredWidth: 40
                                        Layout.preferredHeight: 40
                                        radius: 20
                                        color: "#2C2C2E"

                                        Text {
                                            anchors.centerIn: parent
                                            text: "🔗"
                                            font.pixelSize: 20
                                        }
                                    }

                                    // 设备信息
                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        spacing: 4

                                        Text {
                                            text: name || "未知设备"
                                            color: "#FFFFFF"
                                            font.pixelSize: 14
                                            font.bold: true
                                        }

                                        Text {
                                            text: address
                                            color: "#8E8E93"
                                            font.pixelSize: 11
                                        }
                                    }

                                    // 连接状态指示
                                    Text {
                                        text: ">"
                                        color: "#8E8E93"
                                        font.pixelSize: 16
                                    }
                                }

                                // 点击区域
                                MouseArea {
                                    id: deviceMouseArea
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    onClicked: {
                                        btStatusText.text = "连接中..."
                                        btStatusText.color = "#FFD60A"
                                        bluetoothService.connectDevice(address)
                                    }
                                }
                            }

                            // 空状态提示
                            Text {
                                anchors.centerIn: parent
                                text: "点击\"扫描设备\"搜索附近蓝牙设备"
                                color: "#48484A"
                                font.pixelSize: 12
                                visible: btDeviceModel.count === 0
                            }
                        }
                    }
                }

                // 手动输入地址连接
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 50
                    color: "#1C1C1E"
                    radius: 12

                    RowLayout {
                        anchors.fill: parent
                        anchors.margins: 8
                        spacing: 8

                        TextField {
                            id: manualAddrInput
                            Layout.fillWidth: true
                            placeholderText: "手动输入地址 (如 00:00:00:00:00:00)"
                            placeholderTextColor: "#48484A"
                            color: "#FFFFFF"
                            font.pixelSize: 12
                            background: Rectangle { color: "transparent" }
                        }

                        Button {
                            text: "连接"
                            Layout.preferredWidth: 60
                            Layout.preferredHeight: 34

                            background: Rectangle {
                                color: "#30D158"
                                radius: 8
                            }

                            contentItem: Text {
                                text: parent.text
                                color: "#FFFFFF"
                                font.pixelSize: 12
                                font.bold: true
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                            }

                            onClicked: {
                                if (manualAddrInput.text.length > 0) {
                                    btStatusText.text = "连接中..."
                                    btStatusText.color = "#FFD60A"
                                    bluetoothService.connectDevice(manualAddrInput.text.trim())
                                }
                            }
                        }
                    }
                }
            }
        }

        // 页面 2：健康数据仪表盘
        Item {
            ColumnLayout {
                anchors.centerIn: parent
                spacing: 12

                // 心率卡片
                Rectangle {
                    Layout.preferredWidth: 260
                    Layout.preferredHeight: 80
                    color: "#1C1C1E"
                    radius: 16

                    RowLayout {
                        anchors.fill: parent
                        anchors.margins: 16
                        spacing: 12

                        Text {
                            text: "\u2764"
                            color: "#FF453A"
                            font.pixelSize: 28
                        }

                        ColumnLayout {
                            Text {
                                text: "心率"
                                color: "#FF453A"
                                font.pixelSize: 12
                                font.bold: true
                            }
                            RowLayout {
                                Text {
                                    text: watchData.heartRate
                                    color: "#FFFFFF"
                                    font.pixelSize: 30
                                    font.bold: true
                                }
                                Text {
                                    text: "BPM"
                                    color: "#8E8E93"
                                    font.pixelSize: 12
                                    Layout.alignment: Qt.AlignBottom
                                    Layout.bottomMargin: 4
                                }
                            }
                        }

                        Item { Layout.fillWidth: true }

                        // 健康指数指示灯
                        ColumnLayout {
                            Text {
                                text: "健康"
                                color: "#8E8E93"
                                font.pixelSize: 10
                            }
                            Row {
                                spacing: 3
                                Repeater {
                                    model: 4
                                    Rectangle {
                                        width: 8
                                        height: 8
                                        radius: 4
                                        color: index <= watchData.healthIndex
                                               ? ["#FF453A", "#FF9F0A", "#FFD60A", "#32D74B"][watchData.healthIndex]
                                               : "#2C2C2E"
                                    }
                                }
                            }
                        }
                    }
                }

                // 血氧卡片
                Rectangle {
                    Layout.preferredWidth: 260
                    Layout.preferredHeight: 80
                    color: "#1C1C1E"
                    radius: 16

                    RowLayout {
                        anchors.fill: parent
                        anchors.margins: 16
                        spacing: 12

                        Text {
                            text: "O\u2082"
                            color: "#0A84FF"
                            font.pixelSize: 28
                            font.bold: true
                        }

                        ColumnLayout {
                            Text {
                                text: "血氧"
                                color: "#0A84FF"
                                font.pixelSize: 12
                                font.bold: true
                            }
                            RowLayout {
                                Text {
                                    text: watchData.spO2Precise.toFixed(1)
                                    color: "#FFFFFF"
                                    font.pixelSize: 30
                                    font.bold: true
                                }
                                Text {
                                    text: "%"
                                    color: "#8E8E93"
                                    font.pixelSize: 12
                                    Layout.alignment: Qt.AlignBottom
                                    Layout.bottomMargin: 4
                                }
                            }
                        }

                        Item { Layout.fillWidth: true }

                        // SpO2 状态标签
                        Text {
                            text: watchData.spO2Precise >= 95 ? "正常" : watchData.spO2Precise >= 90 ? "偏低" : "过低"
                            color: watchData.spO2Precise >= 95 ? "#32D74B" : watchData.spO2Precise >= 90 ? "#FFD60A" : "#FF453A"
                            font.pixelSize: 12
                            font.bold: true
                        }
                    }
                }

                // 步数和电池卡片（横向两列）
                RowLayout {
                    Layout.preferredWidth: 260
                    spacing: 12

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 70
                        color: "#1C1C1E"
                        radius: 16

                        ColumnLayout {
                            anchors.centerIn: parent
                            spacing: 2

                            Text {
                                text: "\uD83C\uDFC3"
                                font.pixelSize: 20
                                Layout.alignment: Qt.AlignHCenter
                            }
                            Text {
                                text: watchData.stepCount
                                color: "#BF5AF2"
                                font.pixelSize: 20
                                font.bold: true
                                Layout.alignment: Qt.AlignHCenter
                            }
                            Text {
                                text: watchData.distanceKm > 0
                                      ? watchData.distanceKm.toFixed(2) + " km"
                                      : "步"
                                color: "#8E8E93"
                                font.pixelSize: 10
                                Layout.alignment: Qt.AlignHCenter
                            }
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 70
                        color: "#1C1C1E"
                        radius: 16

                        ColumnLayout {
                            anchors.centerIn: parent
                            spacing: 2

                            Text {
                                text: "\uD83D\uDD0B"
                                font.pixelSize: 20
                                Layout.alignment: Qt.AlignHCenter
                            }
                            Text {
                                text: watchData.battery + "%"
                                color: watchData.battery > 20 ? "#30D158" : "#FF453A"
                                font.pixelSize: 20
                                font.bold: true
                                Layout.alignment: Qt.AlignHCenter
                            }
                            Text {
                                text: "电量"
                                color: "#8E8E93"
                                font.pixelSize: 10
                                Layout.alignment: Qt.AlignHCenter
                            }
                        }
                    }
                }
            }
        }

        // 页面 2：PPG 波形图
        Item {
            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 15
                spacing: 10

                // 标题
                Text {
                    text: "PPG 波形"
                    color: "#FFFFFF"
                    font.pixelSize: 16
                    font.bold: true
                }

                // IR 波形 Canvas
                Rectangle {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    color: "#1C1C1E"
                    radius: 12

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 8
                        spacing: 4

                        Text {
                            text: "IR 通道"
                            color: "#FF453A"
                            font.pixelSize: 11
                            font.bold: true
                        }

                        Canvas {
                            id: irCanvas
                            Layout.fillWidth: true
                            Layout.fillHeight: true

                            onPaint: {
                                var ctx = getContext("2d");
                                ctx.clearRect(0, 0, width, height);

                                if (irWaveformData.length === 0) {
                                    ctx.fillStyle = "#8E8E93";
                                    ctx.font = "12px sans-serif";
                                    ctx.textAlign = "center";
                                    ctx.fillText("等待数据...", width / 2, height / 2);
                                    return;
                                }

                                // Find min/max for scaling
                                var min = Infinity, max = -Infinity;
                                for (var i = 0; i < irWaveformData.length; i++) {
                                    if (irWaveformData[i] < min) min = irWaveformData[i];
                                    if (irWaveformData[i] > max) max = irWaveformData[i];
                                }
                                var range = max - min;
                                if (range < 0.001) range = 1.0;

                                // Draw waveform
                                ctx.strokeStyle = "#FF453A";
                                ctx.lineWidth = 1.5;
                                ctx.beginPath();
                                for (var j = 0; j < irWaveformData.length; j++) {
                                    var x = (j / (irWaveformData.length - 1)) * width;
                                    var y = height - ((irWaveformData[j] - min) / range) * (height * 0.9) - height * 0.05;
                                    if (j === 0) ctx.moveTo(x, y);
                                    else ctx.lineTo(x, y);
                                }
                                ctx.stroke();
                            }
                        }
                    }
                }

                // RED 波形 Canvas
                Rectangle {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    color: "#1C1C1E"
                    radius: 12

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 8
                        spacing: 4

                        Text {
                            text: "RED 通道"
                            color: "#0A84FF"
                            font.pixelSize: 11
                            font.bold: true
                        }

                        Canvas {
                            id: redCanvas
                            Layout.fillWidth: true
                            Layout.fillHeight: true

                            onPaint: {
                                var ctx = getContext("2d");
                                ctx.clearRect(0, 0, width, height);

                                if (redWaveformData.length === 0) {
                                    ctx.fillStyle = "#8E8E93";
                                    ctx.font = "12px sans-serif";
                                    ctx.textAlign = "center";
                                    ctx.fillText("等待数据...", width / 2, height / 2);
                                    return;
                                }

                                var min = Infinity, max = -Infinity;
                                for (var i = 0; i < redWaveformData.length; i++) {
                                    if (redWaveformData[i] < min) min = redWaveformData[i];
                                    if (redWaveformData[i] > max) max = redWaveformData[i];
                                }
                                var range = max - min;
                                if (range < 0.001) range = 1.0;

                                ctx.strokeStyle = "#0A84FF";
                                ctx.lineWidth = 1.5;
                                ctx.beginPath();
                                for (var j = 0; j < redWaveformData.length; j++) {
                                    var x = (j / (redWaveformData.length - 1)) * width;
                                    var y = height - ((redWaveformData[j] - min) / range) * (height * 0.9) - height * 0.05;
                                    if (j === 0) ctx.moveTo(x, y);
                                    else ctx.lineTo(x, y);
                                }
                                ctx.stroke();
                            }
                        }
                    }
                }
            }
        }

        // 页面 3：闹钟设置
        Item {
            ColumnLayout {
                anchors.centerIn: parent
                spacing: 20

                Text {
                    text: "\u23F0 闹钟"
                    color: "#FFFFFF"
                    font.pixelSize: 20
                    font.bold: true
                    Layout.alignment: Qt.AlignHCenter
                }

                // 闹钟时间选择器
                Rectangle {
                    Layout.preferredWidth: 260
                    Layout.preferredHeight: 120
                    color: "#1C1C1E"
                    radius: 16

                    ColumnLayout {
                        anchors.centerIn: parent
                        spacing: 12

                        RowLayout {
                            Layout.alignment: Qt.AlignHCenter
                            spacing: 8

                            SpinBox {
                                id: hourSpinBox
                                from: 0
                                to: 23
                                value: alarmService.hasAlarm ? alarmService.alarmHour : 7
                                editable: true

                                textFromValue: function(value) {
                                    return value.toString().padStart(2, '0')
                                }

                                valueFromText: function(text) {
                                    return parseInt(text, 10)
                                }
                            }

                            Text {
                                text: ":"
                                color: "#FFFFFF"
                                font.pixelSize: 28
                                font.bold: true
                            }

                            SpinBox {
                                id: minuteSpinBox
                                from: 0
                                to: 59
                                value: alarmService.hasAlarm ? alarmService.alarmMinute : 0
                                editable: true

                                textFromValue: function(value) {
                                    return value.toString().padStart(2, '0')
                                }

                                valueFromText: function(text) {
                                    return parseInt(text, 10)
                                }
                            }
                        }

                        // 开关
                        RowLayout {
                            Layout.alignment: Qt.AlignHCenter
                            spacing: 10

                            Text {
                                text: "闹钟"
                                color: "#FFFFFF"
                                font.pixelSize: 14
                            }

                            Switch {
                                id: alarmSwitch
                                checked: alarmService.hasAlarm
                            }
                        }
                    }
                }

                // 星期选择
                Rectangle {
                    Layout.preferredWidth: 260
                    Layout.preferredHeight: 50
                    color: "#1C1C1E"
                    radius: 16

                    RowLayout {
                        anchors.centerIn: parent
                        spacing: 4

                        Repeater {
                            model: ["日", "一", "二", "三", "四", "五", "六"]

                            Rectangle {
                                width: 30
                                height: 34
                                radius: 8
                                color: alarmDaySelected[index] ? "#0A84FF" : "#2C2C2E"

                                property var alarmDaySelected: [
                                    alarmSun.checked, alarmMon.checked, alarmTue.checked,
                                    alarmWed.checked, alarmThu.checked, alarmFri.checked,
                                    alarmSat.checked
                                ]

                                Text {
                                    anchors.centerIn: parent
                                    text: modelData
                                    color: parent.alarmDaySelected[index] ? "#FFFFFF" : "#8E8E93"
                                    font.pixelSize: 11
                                    font.bold: true
                                }

                                MouseArea {
                                    anchors.fill: parent
                                    onClicked: {
                                        var switches = [alarmSun, alarmMon, alarmTue, alarmWed, alarmThu, alarmFri, alarmSat]
                                        switches[index].checked = !switches[index].checked
                                    }
                                }
                            }
                        }
                    }
                }

                // 隐藏的星期开关
                Row {
                    visible: false
                    Switch { id: alarmSun; checked: true }
                    Switch { id: alarmMon; checked: true }
                    Switch { id: alarmTue; checked: true }
                    Switch { id: alarmWed; checked: true }
                    Switch { id: alarmThu; checked: true }
                    Switch { id: alarmFri; checked: true }
                    Switch { id: alarmSat; checked: true }
                }

                // 设置按钮
                Button {
                    text: alarmSwitch.checked ? "设置闹钟" : "清除闹钟"
                    Layout.alignment: Qt.AlignHCenter
                    Layout.preferredWidth: 180
                    Layout.preferredHeight: 44

                    background: Rectangle {
                        color: alarmSwitch.checked ? "#0A84FF" : "#FF453A"
                        radius: 22
                    }

                    contentItem: Text {
                        text: parent.text
                        color: "#FFFFFF"
                        font.pixelSize: 15
                        font.bold: true
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }

                    onClicked: {
                        if (alarmSwitch.checked) {
                            var dayFlags = 0
                            if (alarmSun.checked) dayFlags |= 0x01
                            if (alarmMon.checked) dayFlags |= 0x02
                            if (alarmTue.checked) dayFlags |= 0x04
                            if (alarmWed.checked) dayFlags |= 0x08
                            if (alarmThu.checked) dayFlags |= 0x10
                            if (alarmFri.checked) dayFlags |= 0x20
                            if (alarmSat.checked) dayFlags |= 0x40
                            alarmService.setAlarmWithDays(hourSpinBox.value, minuteSpinBox.value, dayFlags)
                        } else {
                            alarmService.clearAlarm()
                        }
                    }
                }

                // 当前闹钟状态
                Rectangle {
                    Layout.preferredWidth: 260
                    Layout.preferredHeight: 50
                    color: "#1C1C1E"
                    radius: 12
                    visible: alarmService.hasAlarm

                    Text {
                        anchors.centerIn: parent
                        text: "当前闹钟: " + alarmService.alarmHour.toString().padStart(2, '0')
                              + ":" + alarmService.alarmMinute.toString().padStart(2, '0')
                        color: "#30D158"
                        font.pixelSize: 16
                        font.bold: true
                    }
                }
            }
        }

        // 页面 4：用户设置
        Item {
            ColumnLayout {
                anchors.centerIn: parent
                spacing: 16

                Text {
                    text: "\u2699 个人设置"
                    color: "#FFFFFF"
                    font.pixelSize: 20
                    font.bold: true
                    Layout.alignment: Qt.AlignHCenter
                }

                // 姓名输入
                Rectangle {
                    Layout.preferredWidth: 260
                    Layout.preferredHeight: 50
                    color: "#1C1C1E"
                    radius: 12

                    RowLayout {
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 10

                        Text {
                            text: "姓名"
                            color: "#8E8E93"
                            font.pixelSize: 14
                            Layout.preferredWidth: 40
                        }

                        TextField {
                            id: nameInput
                            Layout.fillWidth: true
                            placeholderText: "请输入姓名"
                            placeholderTextColor: "#48484A"
                            color: "#FFFFFF"
                            font.pixelSize: 15
                            background: Rectangle { color: "transparent" }

                            Component.onCompleted: text = settingsRepository.userName

                            onAccepted: {
                                settingsRepository.setUserName(text)
                                focus = false
                            }
                            onEditingFinished: {
                                settingsRepository.setUserName(text)
                            }
                        }
                    }
                }

                // 性别选择
                Rectangle {
                    Layout.preferredWidth: 260
                    Layout.preferredHeight: 50
                    color: "#1C1C1E"
                    radius: 12

                    RowLayout {
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 10

                        Text {
                            text: "性别"
                            color: "#8E8E93"
                            font.pixelSize: 14
                            Layout.preferredWidth: 40
                        }

                        Button {
                            id: genderButton
                            Layout.fillWidth: true
                            Layout.preferredHeight: 34

                            background: Rectangle {
                                radius: 8
                                color: settingsRepository.userGender ? "#0A84FF" : "#FF375F"
                            }

                            contentItem: Text {
                                text: settingsRepository.userGender ? "男 \u2642" : "女 \u2640"
                                color: "#FFFFFF"
                                font.pixelSize: 14
                                font.bold: true
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                            }

                            onClicked: {
                                settingsRepository.setUserGender(!settingsRepository.userGender)
                            }
                        }
                    }
                }

                // 年龄输入
                Rectangle {
                    Layout.preferredWidth: 260
                    Layout.preferredHeight: 50
                    color: "#1C1C1E"
                    radius: 12

                    RowLayout {
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 10

                        Text {
                            text: "年龄"
                            color: "#8E8E93"
                            font.pixelSize: 14
                            Layout.preferredWidth: 40
                        }

                        SpinBox {
                            id: ageSpinBox
                            Layout.fillWidth: true
                            from: 1
                            to: 120
                            editable: true

                            textFromValue: function(value) {
                                return value + " 岁"
                            }

                            valueFromText: function(text) {
                                return parseInt(text, 10)
                            }

                            Component.onCompleted: {
                                value = settingsRepository.userAge > 0 ? settingsRepository.userAge : 25
                            }

                            onValueModified: {
                                settingsRepository.setUserAge(value)
                            }

                            Connections {
                                target: settingsRepository
                                function onUserAgeChanged() {
                                    if (ageSpinBox.value !== settingsRepository.userAge)
                                        ageSpinBox.value = settingsRepository.userAge
                                }
                            }
                        }
                    }
                }

                // 步长输入
                Rectangle {
                    Layout.preferredWidth: 260
                    Layout.preferredHeight: 50
                    color: "#1C1C1E"
                    radius: 12

                    RowLayout {
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 10

                        Text {
                            text: "步长"
                            color: "#8E8E93"
                            font.pixelSize: 14
                            Layout.preferredWidth: 40
                        }

                        SpinBox {
                            id: stepSizeSpinBox
                            Layout.fillWidth: true
                            from: 30
                            to: 150
                            editable: true

                            textFromValue: function(value) {
                                return value + " cm"
                            }

                            valueFromText: function(text) {
                                return parseInt(text, 10)
                            }

                            Component.onCompleted: {
                                value = settingsRepository.stepLength > 0 ? settingsRepository.stepLength : 70
                            }

                            onValueModified: {
                                settingsRepository.setStepLength(value)
                            }

                            Connections {
                                target: settingsRepository
                                function onStepLengthChanged() {
                                    if (stepSizeSpinBox.value !== settingsRepository.stepLength)
                                        stepSizeSpinBox.value = settingsRepository.stepLength
                                }
                            }
                        }
                    }
                }

                // 保存状态提示
                Rectangle {
                    Layout.preferredWidth: 260
                    Layout.preferredHeight: 40
                    color: settingsRepository.isProfileComplete ? "#1C3A1E" : "#3A1C1E"
                    radius: 12

                    Text {
                        anchors.centerIn: parent
                        text: settingsRepository.isProfileComplete
                               ? "\u2713 资料已完善，自动保存"
                               : "\u26A0 请完善个人资料"
                        color: settingsRepository.isProfileComplete ? "#32D74B" : "#FF453A"
                        font.pixelSize: 13
                        font.bold: true
                    }
                }
            }
        }

        // 页面 5：HRV 统计面板
        Item {
            ColumnLayout {
                anchors.centerIn: parent
                spacing: 12

                Text {
                    text: "\uD83D\uDCC8 HRV 统计"
                    color: "#FFFFFF"
                    font.pixelSize: 20
                    font.bold: true
                    Layout.alignment: Qt.AlignHCenter
                }

                // 采样次数
                Rectangle {
                    Layout.preferredWidth: 260
                    Layout.preferredHeight: 45
                    color: "#1C1C1E"
                    radius: 12

                    RowLayout {
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 10

                        Text {
                            text: "\uD83D\uDD2C 采样次数"
                            color: "#8E8E93"
                            font.pixelSize: 13
                        }
                        Item { Layout.fillWidth: true }
                        Text {
                            text: algorithmBridge.hrvSampleCount
                            color: "#BF5AF2"
                            font.pixelSize: 18
                            font.bold: true
                        }
                    }
                }

                // 平均心率
                Rectangle {
                    Layout.preferredWidth: 260
                    Layout.preferredHeight: 80
                    color: "#1C1C1E"
                    radius: 16

                    ColumnLayout {
                        anchors.centerIn: parent
                        spacing: 4

                        Text {
                            text: "\u2764 平均心率"
                            color: "#FF453A"
                            font.pixelSize: 12
                            font.bold: true
                            Layout.alignment: Qt.AlignHCenter
                        }
                        Text {
                            text: algorithmBridge.hrvSampleCount > 0
                                  ? algorithmBridge.averageHeartRate.toFixed(1) + " BPM"
                                  : "-- BPM"
                            color: "#FFFFFF"
                            font.pixelSize: 24
                            font.bold: true
                            Layout.alignment: Qt.AlignHCenter
                        }
                        Text {
                            text: algorithmBridge.hrvSampleCount > 0
                                  ? "当前: " + watchData.heartRate + " BPM"
                                  : "等待数据..."
                            color: "#8E8E93"
                            font.pixelSize: 11
                            Layout.alignment: Qt.AlignHCenter
                        }
                    }
                }

                // 平均血氧
                Rectangle {
                    Layout.preferredWidth: 260
                    Layout.preferredHeight: 80
                    color: "#1C1C1E"
                    radius: 16

                    ColumnLayout {
                        anchors.centerIn: parent
                        spacing: 4

                        Text {
                            text: "O\u2082 平均血氧"
                            color: "#0A84FF"
                            font.pixelSize: 12
                            font.bold: true
                            Layout.alignment: Qt.AlignHCenter
                        }
                        Text {
                            text: algorithmBridge.hrvSampleCount > 0
                                  ? algorithmBridge.averageSpO2.toFixed(1) + " %"
                                  : "-- %"
                            color: "#FFFFFF"
                            font.pixelSize: 24
                            font.bold: true
                            Layout.alignment: Qt.AlignHCenter
                        }
                        Text {
                            text: algorithmBridge.hrvSampleCount > 0
                                  ? "当前: " + watchData.spO2Precise.toFixed(1) + " %"
                                  : "等待数据..."
                            color: "#8E8E93"
                            font.pixelSize: 11
                            Layout.alignment: Qt.AlignHCenter
                        }
                    }
                }

                // HRV 散点图
                Rectangle {
                    Layout.preferredWidth: 260
                    Layout.preferredHeight: 100
                    color: "#1C1C1E"
                    radius: 12

                    Canvas {
                        id: hrvCanvas
                        anchors.fill: parent
                        anchors.margins: 8

                        property var hrPoints: []

                        onPaint: {
                            var ctx = getContext("2d");
                            ctx.clearRect(0, 0, width, height);

                            // Draw grid
                            ctx.strokeStyle = "#2C2C2E";
                            ctx.lineWidth = 0.5;
                            for (var gx = 0; gx < width; gx += 30) {
                                ctx.beginPath();
                                ctx.moveTo(gx, 0);
                                ctx.lineTo(gx, height);
                                ctx.stroke();
                            }
                            for (var gy = 0; gy < height; gy += 20) {
                                ctx.beginPath();
                                ctx.moveTo(0, gy);
                                ctx.lineTo(width, gy);
                                ctx.stroke();
                            }

                            // Draw scatter points
                            if (hrPoints.length === 0) {
                                ctx.fillStyle = "#8E8E93";
                                ctx.font = "11px sans-serif";
                                ctx.textAlign = "center";
                                ctx.fillText("HRV 散点图 - 等待数据", width / 2, height / 2);
                                return;
                            }

                            for (var i = 0; i < hrPoints.length; i++) {
                                var px = (i / Math.max(hrPoints.length - 1, 1)) * (width - 10) + 5;
                                var hr = hrPoints[i];
                                var py = height - ((hr - 40) / 180) * (height - 10) - 5;
                                py = Math.max(5, Math.min(height - 5, py));

                                ctx.fillStyle = hr < 60 ? "#0A84FF" : hr < 100 ? "#32D74B" : hr < 140 ? "#FFD60A" : "#FF453A";
                                ctx.beginPath();
                                ctx.arc(px, py, 3, 0, Math.PI * 2);
                                ctx.fill();
                            }
                        }
                    }
                }

                // 重置按钮
                Button {
                    text: "重置统计"
                    Layout.alignment: Qt.AlignHCenter
                    Layout.preferredWidth: 120
                    Layout.preferredHeight: 36

                    background: Rectangle {
                        color: "#FF453A"
                        radius: 18
                    }

                    contentItem: Text {
                        text: parent.text
                        color: "#FFFFFF"
                        font.pixelSize: 13
                        font.bold: true
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }

                    onClicked: {
                        algorithmBridge.resetHrvStats()
                        hrvCanvas.hrPoints = []
                        hrvCanvas.requestPaint()
                    }
                }
            }
        }
    }

    // 页面指示器
    PageIndicator {
        id: pageIndicator
        count: swipeView.count
        currentIndex: swipeView.currentIndex
        anchors.bottom: parent.bottom
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottomMargin: 8
    }

    // 波形数据信号连接
    Connections {
        target: algorithmBridge
        function onWaveformDataReady(irData, redData) {
            irWaveformData = irData
            redWaveformData = redData
            irCanvas.requestPaint()
            redCanvas.requestPaint()
        }
        function onHrvUpdated() {
            if (algorithmBridge.hrvSampleCount > 0) {
                var points = hrvCanvas.hrPoints
                points.push(algorithmBridge.averageHeartRate)
                // Keep last 50 points for display
                if (points.length > 50) points.shift()
                hrvCanvas.hrPoints = points
                hrvCanvas.requestPaint()
            }
        }
    }
}
