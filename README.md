# 智能家居与环境物联网综合管理平台（SmartHome IoT Hub）

> **课程**：《Qt应用程序开发》2026秋季学期课程设计  
> **选题方向**：智能家居与环境物联网应用  
> **仓库地址**：[https://github.com/Levi-Whoang/qt_course_design](https://github.com/Levi-Whoang/qt_course_design)

本项目是一套以 **Qt 桌面应用为核心** 的智能家居与环境物联网监控管理平台，配套独立的 **Qt 设备模拟器与可视化调试端**。系统采用“软件模拟优先、实物设备可选”的工程架构，完整实现“**设备/模拟终端接入 → TCP/NDJSON 协议解析与校验 → 状态同步与界面可视化 → 远程控制与场景/规则联动 → SQLite 异步持久化 → 故障注入与异常恢复**”全链路。

---

## 一、系统架构与工程结构

项目采用 CMake 多目标构建，包含 3 个可执行目标与 1 个共享静态库：

- **`SmartHomeCommon`**（共享库）：统一设备领域模型、JSON 协议编解码、字段合法性校验、NDJSON 粘包/拆包器。
- **`SmartHomeClient`**（监控管理端）：主桌面应用，负责多房间设备管理、远程控制、场景联动、规则引擎、安防告警、可视化分析、异步存储与通信审计。
- **`SmartHomeSimulator`**（独立设备模拟器）：内置 5 个房间共 17 个虚拟设备，通过真实 TCP Socket 上报遥测/心跳、响应控制命令并返回 ACK，支持故障注入与报文录制回放。
- **`SmartHomeTests`**（集成测试套件）：基于 `Qt6::Test` 的端到端自动化测试（覆盖 T01–T08）。

```text
course_design/
├── CMakeLists.txt                     # 多目标 CMake 构建脚本
├── src/
│   ├── common/                        # 共享领域模型与 NDJSON 协议层
│   │   ├── AppInfo.h
│   │   ├── DeviceTypes.h/.cpp
│   │   └── ProtocolMessage.h/.cpp
│   ├── comm/                          # 网络通信接入层
│   │   ├── ICommAdapter.h             # 抽象通信适配接口（预留 MQTT/串口扩展）
│   │   └── TcpCommServer.h/.cpp       # QTcpServer 多连接、心跳检测、去重与命令超时重试
│   ├── storage/                       # 数据持久化与并发层
│   │   ├── DatabaseManager.h/.cpp     # SQLite 建表、CRUD、聚合查询与 CSV/JSON 导出
│   │   └── AsyncStorageWorker.h/.cpp  # 独立 QThread 后台事务批量落库
│   ├── core/                          # 业务逻辑与 Model/View 层
│   │   ├── SmartHomeController.h/.cpp # 设备调度、场景执行回执、规则引擎、安防与能耗监测
│   │   ├── DeviceTableModel.h/.cpp    # QAbstractTableModel + 多条件 ProxyModel
│   │   ├── AlertTableModel.h/.cpp
│   │   └── CommLogTableModel.h/.cpp
│   ├── ui/                            # 监控端 GUI 与自绘可视化控件
│   │   ├── Theme.h                    # Fusion 浅色主题、完整调色板与 QSS 样式
│   │   ├── StatusIndicator.h/.cpp     # QPainter 状态指示灯
│   │   ├── TrendChartWidget.h/.cpp    # QPainter 多曲线交互趋势图（带鼠标悬停读数）
│   │   ├── BarChartWidget.h/.cpp      # QPainter 多房间功率对比排行柱状图
│   │   ├── DashboardPage.h/.cpp       # 总览看板（KPI、快捷场景、房间卡片）
│   │   ├── DeviceControlPage.h/.cpp   # 设备筛选与分类精准控制（含植物/水箱/宠物模板）
│   │   ├── SceneRulePage.h/.cpp       # 场景一键联动、自定义场景、阈值规则与定时任务
│   │   ├── AnalyticsPage.h/.cpp       # 环境与能耗趋势分析、过载阈值配置、CSV/JSON 导出
│   │   ├── SecurityAlertPage.h/.cpp   # 安防布防撤防、门磁/PIR 卡片与分级告警闭环处理
│   │   ├── CommLogPage.h/.cpp         # TCP 监听配置、报文统计与 JSON 详情审计
│   │   └── MainWindow.h/.cpp
│   ├── simulator/                     # 独立设备模拟器
│   │   ├── VirtualDevice.h/.cpp       # 17 节点默认家居模型与窗帘/水泵状态机
│   │   ├── SimulatorEngine.h/.cpp     # TCP 自动重连、遥测/心跳、故障注入与录制回放
│   │   ├── SimulatorWindow.h/.cpp     # 模拟器可视化调试界面
│   │   └── sim_main.cpp
│   └── main.cpp
└── tests/
    └── IntegrationTests.cpp           # T01–T08 全量端到端自动化集成测试
```

---

## 二、核心功能与 Qt 技术模块应用

| 技术类别 | 采用的 Qt 模块与技术 | 核心实现位置 |
| --- | --- | --- |
| **界面与数据展示** | Qt Widgets、布局管理器、`QStackedWidget`、`QAbstractTableModel` + `QSortFilterProxyModel`、`Fusion` 主题 + QSS | `src/ui/`、`src/core/*TableModel.*` |
| **网络通信** | Qt Network（`QTcpServer`、`QTcpSocket`）、NDJSON 帧拆包、滑动窗口去重、心跳超时判定、命令 `seq` 超时重试 | `src/comm/TcpCommServer.*`、`src/simulator/SimulatorEngine.*` |
| **数据持久化** | Qt SQL（SQLite WAL 模式）、事务批量写入、`QJsonDocument`、UTF-8 CSV/JSON 导出 | `src/storage/DatabaseManager.*` |
| **异步与并发** | `QThread` 工作线程（`moveToThread`）、`QTimer`、跨线程队列信号槽 | `src/storage/AsyncStorageWorker.*`、`src/ui/MainWindow.*` |
| **数据可视化** | `QPainter` 自绘多曲线时间序列趋势图（支持悬停十字线与精确读数）及房间功率对比柱状图 | `src/ui/TrendChartWidget.*`、`src/ui/BarChartWidget.*` |

> **安全说明**：用电监测模块全部基于安全模拟数据，不接触任何真实市电。

---

## 三、开发环境与依赖说明

| 项目 | 配置说明 |
| --- | --- |
| **操作系统** | Windows 10 / Windows 11（64 位） |
| **Qt 版本** | Qt 6.12.0（兼容 Qt 6.5+） |
| **编译器** | MinGW 64-bit（GCC 13.1 / 15.1） |
| **C++ 标准** | C++17 |
| **构建工具** | CMake ≥ 3.16、Ninja / MinGW Makefiles |
| **Qt 模块依赖** | `Qt6::Core`、`Qt6::Gui`、`Qt6::Widgets`、`Qt6::Network`、`Qt6::Sql`、`Qt6::Test` |
| **第三方库** | **无**（纯 Qt 6 官方模块实现，零额外外部依赖） |

---

## 四、构建与运行指南

### 4.1 在 Qt Creator 中构建运行（推荐）
1. 使用 Qt Creator 打开 `course_design/CMakeLists.txt`，选择 `Desktop Qt 6.12.0 MinGW 64-bit` 构建套件并完成配置。
2. 在左下角运行目标选择器中选中 **`SmartHomeClient`**，点击运行（`Ctrl + R`），监控端启动并默认监听本地 TCP 端口 **`9000`**（数据库自动初始化在程序同级目录 `smarthome.db`）。
3. 保持监控端运行，将左下角目标切换为 **`SmartHomeSimulator`** 并再次点击运行。
4. 在模拟器窗口左上角点击 **“连接监控端”**（默认 `127.0.0.1:9000`），5 个房间共 17 个虚拟设备即刻上线并开始实时遥测与双向控制联调。

### 4.2 命令行构建与运行自动化测试
```powershell
cmake -S course_design -B course_design/build/release -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build course_design/build/release
```

运行全量端到端集成测试（T01–T08）：
```powershell
ctest --test-dir course_design/build/release --output-on-failure
```

### 4.3 Windows Release 独立打包（`windeployqt`）
在未安装 Qt 开发环境的 Windows 电脑上运行时，可将 Release 产物与依赖统一打包：
```powershell
mkdir release_pkg
copy course_design\build\release\SmartHomeClient.exe release_pkg\
copy course_design\build\release\SmartHomeSimulator.exe release_pkg\
windeployqt --release release_pkg\SmartHomeClient.exe
windeployqt --release release_pkg\SmartHomeSimulator.exe
```
> 若使用 MinGW 构建且 `windeployqt` 未自动复制运行时库，请确认目录内包含 `libgcc_s_seh-1.dll`、`libstdc++-6.dll`、`libwinpthread-1.dll` 以及 `sqldrivers\qsqlite.dll`。

---

## 五、通信协议说明（TCP + NDJSON）

监控端（TCP Server，默认端口 `9000`）与模拟器/设备端（TCP Client）采用 **每行一条紧凑 JSON（以 `\n` 结尾）** 进行双向通信，所有报文统一采用公共信封结构：

| 字段 | 类型 | 含义 |
| --- | --- | --- |
| `device_id` | string | 设备唯一标识（如 `light_living_01`、`curtain_living_01`） |
| `msg_type` | string | 消息类型：`register` / `heartbeat` / `telemetry` / `event` / `command` / `ack` |
| `timestamp` | int64 | Unix 毫秒级时间戳 |
| `seq` | int64 | 单调递增消息序号（用于去重与命令-应答匹配） |
| `payload` | object | 具体业务数据载荷 |

### 典型报文示例

**1. 设备遥测上报（设备 → 监控端）**
```json
{"device_id":"env_living_01","msg_type":"telemetry","timestamp":1796040010000,"seq":12,"payload":{"temperature":25.6,"humidity":54.2,"illuminance":320}}
```

**2. 远程控制下发（监控端 → 设备）**
```json
{"device_id":"curtain_living_01","msg_type":"command","timestamp":1796040012000,"seq":1001,"payload":{"command":"set_position","params":{"position":60,"source":"manual"}}}
```

**3. 命令执行应答（设备 → 监控端）**
```json
{"device_id":"curtain_living_01","msg_type":"ack","timestamp":1796040014000,"seq":1001,"payload":{"status":"ok","error_code":0,"error_msg":"","current_state":{"position":60,"motor_state":"idle"}}}
```

### 异常处理机制
- **心跳离线检测**：设备每 5 秒上报心跳，超过 15 秒无活跃报文或 TCP 断开即判定离线并触发离线告警。
- **命令超时与自动重试**：监控端追踪待应答 `seq`，超过 3 秒自动重试 1 次，仍无响应则回传超时状态并记录超时统计。
- **设备忙碌与手动优先**：窗帘行程运动中再次下发返回 `busy`；手动调节窗帘后 60 秒内优先保留手动位置，防止自动光照规则立即覆盖。
- **非法帧与重复帧防护**：非法 JSON、缺失字段、物理越界值（如温度 >100℃）和重复 `(device_id, msg_type, seq)` 均被拦截记录，不污染状态和数据库。

---

## 六、自动化测试验证摘要（T01–T08）

`SmartHomeTests` 覆盖 8 组端到端集成场景，实测 **10 passed / 0 failed**：

| 编号 | 测试场景 | 验证结果 |
| --- | --- | --- |
| T01 | 17 节点注册上线、状态同步与遥测持久化 | PASS |
| T02 | 远程灯光亮度/空调温控指令下发与 ACK 状态同步 | PASS |
| T03 | “回家模式”多设备场景批量下发与执行回执汇总 | PASS |
| T04 | 高温阈值自动制冷 + 布防门磁入侵告警联动开灯与闭环处置 | PASS |
| T05 | `QThread` 异步批量落库、房间平均功率统计与 CSV/JSON 导出 | PASS |
| T06 | 非法 JSON、越界温度拦截与重复 `seq` 报文去重 | PASS |
| T07 | 丢弃 ACK 命令超时处理与设备忙碌（`busy`）反馈 | PASS |
| T08 | 模拟断线离线告警检测与重连后自动恢复上线 | PASS |
