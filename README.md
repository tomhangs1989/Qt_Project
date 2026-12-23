# 智能宠物喂养与环境监测系统

《Qt 应用程序开发》课程设计 —— 选题 6：智能宠物喂养与环境监测系统。

以 **Qt Widgets 桌面应用**为核心，接入一个**独立运行的设备模拟器**（TCP + JSON），
实现宠物档案管理、喂食计划与远程投喂控制、环境监测与历史曲线、阈值告警、
通信日志与 SQLite 数据持久化的完整链路。

## 功能特性

| 页面 | 功能 |
| --- | --- |
| 首页看板 | 设备在线状态、实时温度/湿度/余粮/水位指标、一键投喂、最近事件 |
| 宠物档案 | 宠物增删改查（Model/View + QTableView） |
| 喂食控制 | 喂食计划管理、手动投喂命令下发、设备余量、投喂记录状态流转 |
| 环境监测 | 实时温湿度、近 60 分钟历史曲线（Qt Charts）、阈值配置、告警列表、真实天气接入 |
| 通信日志 | 监听启停、消息收发日志、关键字过滤（ProxyModel） |

核心功能（≥3 项）：① 宠物档案管理；② 喂食计划与远程投喂控制（命令下发→应答→投喂完成）；
③ 环境监测与阈值告警；④ 设备接入与在线状态监控（心跳）；⑤ 通信日志与数据持久化。

## 使用的 Qt 技术模块（≥3 类）

1. **界面与数据展示**：Qt Widgets + Model/View（自定义 `TableModel : QAbstractTableModel` + `QTableView`）
2. **网络通信**：`QTcpServer` / `QTcpSocket`（换行分隔 JSON 协议）+ `QNetworkAccessManager`（HTTP 真实天气）
3. **数据持久化**：Qt SQL / SQLite（pets、feeding_plans、feeding_records、env_history、events、config）
4. **数据可视化**：Qt Charts（`QLineSeries` + `QDateTimeAxis` + `QValueAxis`）
5. **异步与并发**：事件循环 + 信号与槽 + `QTimer`（网络收发不阻塞 UI；模拟器为独立进程）

## 真实天气接入

环境监测页额外接入了 **真实天气数据**（位置：广东省，坐标 22.94°N / 113.87°E）：

- 使用 `QNetworkAccessManager` 通过 HTTPS 请求 **Open-Meteo 免费接口**（无需 API Key），
  解析 JSON 后展示实时温度、湿度、风速、天气状况与 5 日预报（`WeatherService`）。
- 用户最初提供的 MSN 天气网址（www.msn.cn）为客户端渲染页面，其底层接口
  `api.msn.com/weather/overview` 需要 MSN 内部 apikey（实测返回 401），无法稳定接入，
  故采用同一定位的免费无密钥接口 Open-Meteo 作为真实数据源。

> 注意：Qt 5.12 的 HTTPS 请求依赖 OpenSSL 1.1.x 运行库
> （`libssl-1_1-x64.dll`、`libcrypto-1_1-x64.dll`）。Release 包已内置这两个 DLL；
> 自行重新部署时需确保它们与可执行文件在同一目录（可从 Qt Creator 的 `Tools\QtCreator\bin` 获取）。

## 目录结构

```
PetFeeder/
├── PetFeeder.pro           # 顶层子目录工程 (SUBDIRS)
├── app/                    # Qt 桌面端 PetFeederApp
│   ├── PetFeederApp.pro
│   ├── main.cpp
│   ├── mainwindow.{h,cpp}  # 主窗口 + 页面导航 + 业务逻辑
│   ├── devicelink.{h,cpp}  # 通信接入层（TCP 服务端 + 协议解析 + 心跳看门狗）
│   ├── databasemanager.{h,cpp}  # SQLite 数据持久化层
│   ├── petmodels.{h,cpp}   # 通用 TableModel（Model/View）
│   └── *page.{h,cpp}       # 5 个功能页面
├── simulator/              # 设备模拟器 FeederSimulator（独立控制台程序）
│   ├── FeederSimulator.pro
│   └── main.cpp
├── docs/
│   ├── protocol.md         # 通信协议说明
│   └── architecture.png    # 系统总体架构与数据流图
└── README.md
```

## 构建环境

- Qt 版本：**Qt 5.12.11（MinGW 7.3.0 64-bit，mingw73_64）**
- 编译器：MinGW-w64 g++ 7.3.0（`D:\app\Qt\Qt5.12.11\Tools\mingw730_64\bin`）
- C++ 标准：C++11
- 操作系统：Windows 10/11

## 构建步骤

在命令行（或 Qt Creator 使用对应 Kit）中执行：

```bat
set PATH=D:\app\Qt\Qt5.12.11\Tools\mingw730_64\bin;D:\app\Qt\Qt5.12.11\5.12.11\mingw73_64\bin;%PATH%

:: 桌面端
qmake app\PetFeederApp.pro -spec win32-g++ CONFIG+=release
mingw32-make -j4

:: 设备模拟器
qmake simulator\FeederSimulator.pro -spec win32-g++ CONFIG+=release
mingw32-make -j4
```

## 运行方式

1. 先启动桌面端 `PetFeederApp.exe`，程序监听 `127.0.0.1:8899`。
2. 再启动设备模拟器 `FeederSimulator.exe`，模拟器作为 TCP 客户端自动连接。
3. 连接后：模拟器每 2s 上报遥测、每 5s 上报心跳；在「喂食控制」页点击「立即投喂」
   或首页「一键投喂」，可下发投喂命令并观察「已发送 → 设备已响应 → 已完成」的状态流转。

模拟器运行日志写入当前目录 `simulator.log`（UTF-8）。

## 通信协议（摘要）

换行分隔的 JSON，每条消息以 `\n` 结尾。字段：`device_id`、`msg_type`、`timestamp`、
`seq`、`payload`（或 `command`/`params`）。详见 [docs/protocol.md](docs/protocol.md)。

## 数据持久化

SQLite 数据库默认生成在可执行文件目录 `petfeeder.db`，首次运行自动建表并写入演示数据
（宠物档案、喂食计划、近 60 分钟环境历史回放）。

## 截图模式

`PetFeederApp.exe --capture <输出目录>`：自动触发一次投喂并采集各页面截图后退出，
用于演示与文档生成。
