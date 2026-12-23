# 智能宠物喂养与环境监测系统 —— 通信协议说明

## 1. 概述

桌面端 `PetFeederApp` 作为 **TCP 服务端**，监听 `127.0.0.1:8899`；
设备模拟器 `FeederSimulator` 作为 **TCP 客户端**主动连接。

- 传输格式：**换行分隔的 JSON**，每条消息一行、以 `\n` 结尾。
- 消息公共字段：`device_id`（设备标识）、`msg_type`（消息类型）、
  `timestamp`（Unix 秒级时间戳）、`seq`（消息序号，单调递增）。
- 上行（设备→Qt）：`telemetry`、`heartbeat`、`event`、`response`。
- 下行（Qt→设备）：控制消息，含 `command`、`params`、`seq`。

## 2. 上行消息

### 2.1 遥测 telemetry

```json
{"device_id":"feeder-001","msg_type":"telemetry","timestamp":1798024015,"seq":3,
 "payload":{"feeding":false,"food_level":72,"humidity":48.97,"temperature":26.66,"water_level":65}}
```

| 字段 | 类型 | 含义 |
| --- | --- | --- |
| temperature | number | 环境温度（℃） |
| humidity | number | 环境湿度（%） |
| food_level | number | 余粮百分比（0–100） |
| water_level | number | 饮水水位百分比（0–100） |
| feeding | bool | 是否正在投喂 |

### 2.2 心跳 heartbeat

```json
{"device_id":"feeder-001","msg_type":"heartbeat","timestamp":1798024013,"seq":1,"payload":{"status":"online"}}
```

### 2.3 事件 event

```json
{"device_id":"feeder-001","msg_type":"event","timestamp":1798024019,"seq":8,
 "payload":{"amount":30,"event":"feed_completed","food_level":60.4,"result":"ok"}}
```

### 2.4 命令应答 response

```json
{"cmd_seq":1,"command":"feed","device_id":"feeder-001","msg_type":"response","timestamp":1798024016,"seq":4,
 "payload":{"message":"投喂指令已接收，开始投喂 30g","result":"ok"}}
```

`cmd_seq` 回填对应下行命令的 `seq`，用于命令与应答的配对。

## 3. 下行消息（控制命令）

```json
{"command":"feed","device_id":"feeder-001","params":{"amount":30},"seq":1}
```

| command | params | 说明 |
| --- | --- | --- |
| feed | amount(g) | 远程投喂，模拟器 3s 后返回 `feed_completed` 事件 |
| set_threshold | temp_high/temp_low/hum_high/hum_low/food_low/water_low | 更新阈值并应答 |
| get_status | — | 查询当前状态并应答 |

## 4. 异常处理

- **心跳超时**：Qt 端 8s 未收到心跳/遥测即判定设备离线（`DeviceLink::onWatchdog`）。
- **命令超时**：Qt 端命令发出 3s 未收到 `response` 触发 `commandTimeout`，投喂记录标记「超时」。
- **非法消息**：JSON 解析失败的消息记录到通信日志并丢弃。
- **断线重连**：模拟器断开后每 2s 自动重连；Qt 端释放连接并更新在线状态。
