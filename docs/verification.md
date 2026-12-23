# 通信与数据验证记录

运行 `PetFeederApp.exe`（服务端）与 `FeederSimulator.exe`（模拟器）后，
`simulator.log` 截取的一段完整投喂链路（字段已按 UTF-8 展示）：

```
[19:06:53] connected to Qt server.
[19:06:53] TX: {"device_id":"feeder-001","msg_type":"heartbeat",...,"seq":1,...}
[19:06:53] TX: {"device_id":"feeder-001","msg_type":"telemetry","payload":{"feeding":false,"food_level":72,"humidity":48.75,"temperature":26.63,"water_level":65},"seq":2,...}
[19:06:56] RX: {"command":"feed","device_id":"feeder-001","params":{"amount":30},"seq":1}
[19:06:56] TX: {"cmd_seq":1,"command":"feed","msg_type":"response","payload":{"message":"投喂指令已接收，开始投喂 30g","result":"ok"},"seq":4,...}
[19:06:57] TX: {"msg_type":"telemetry","payload":{"feeding":true,"food_level":71.2,...},"seq":5,...}
[19:06:59] TX: {"msg_type":"event","payload":{"amount":30,"event":"feed_completed","food_level":60.4,"result":"ok"},"seq":8,...}
[19:06:59] TX: {"msg_type":"telemetry","payload":{"feeding":false,"food_level":60.4,...},"seq":9,...}
```

对应 SQLite `feeding_records` 记录：

```
(1, '豆豆', 30, '手动', '已完成', '2026-12-23 19:06:56')
```

结论：设备上报 → Qt 接收解析 → 状态更新 → 命令下发 → 设备应答 → 投喂完成 → 余粮同步，
完整链路可复现。
