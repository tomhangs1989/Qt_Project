# 系统设计说明（模块划分与职责）

## 分层架构

| 层次 | 模块 | 主要职责 | 关键类/技术 |
| --- | --- | --- | --- |
| 设备/通信接入层 | 设备模拟器（独立进程） | 生成遥测/心跳，响应控制命令 | FeederSimulator（TCP 客户端，QTimer） |
| 设备/通信接入层 | DeviceLink | TCP 服务端、JSON 解析、心跳看门狗、命令超时 | QTcpServer/QTcpSocket |
| 业务逻辑层 | MainWindow | 状态同步、阈值告警、投喂控制、统计 | 信号与槽、QTimer |
| 后台任务/数据处理层 | DatabaseManager | 建表、CRUD、环境历史与事件持久化 | Qt SQL / SQLite |
| 界面展示层 | 5 个功能页面 | 看板、档案、喂食、监测、日志展示 | QWidget、Model/View、Qt Charts |

## 线程与异步

- 桌面端所有网络收发均基于 `QTcpSocket` 的 `readyRead`/`disconnected` 信号与事件循环，
  无阻塞 I/O，不额外开工作线程。
- 设备模拟器为独立进程，遥测（2s）、心跳（5s）由 `QTimer` 驱动，投喂完成（3s）由单次定时器驱动。
- UI 更新全部通过信号与槽在 GUI 线程执行，符合线程安全要求。
