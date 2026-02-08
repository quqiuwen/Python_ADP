# DAP Server 日志功能

## 概述

服务器端现在支持完整的日志记录功能，可以记录所有与 VSCode 之间收发的 DAP 消息。

## 日志文件位置

- **日志文件**: `logs/dap_server.log`
- 日志文件会在服务器启动时自动创建
- 每次启动会创建一个新的会话记录

## 记录的内容

### 1. 接收的消息 (RECEIVED)
- 所有从 VSCode 接收到的请求 (requests)
- 完整的 JSON 内容
- 请求的序列号和命令类型

### 2. 发送的消息 (SENT)
- 发送给 VSCode 的响应 (responses)
- 发送的事件 (events)
- 完整的消息内容

### 3. 日志格式

```
[timestamp] [direction] [message_type] message_content
```

**示例**:
```
[2026-02-08 12:56:14.228] [RECEIVED] [request] {"seq": 1, "type": "request", "command": "initialize"...}
[2026-02-08 12:56:14.228] [SENT] [response] {"seq": 1, "command": "initialize", "success": true...}
[2026-02-08 12:56:14.229] [SENT] [event] {"event": "terminated"...}
```

## 消息类型

| 方向 | 类型 | 描述 |
|------|------|------|
| RECEIVED | request | 来自 VSCode 的 DAP 请求 |
| SENT | response | 返回给 VSCode 的 DAP 响应 |
| SENT | event | 发送给 VSCode 的 DAP 事件 |
| SENT | output event | 程序输出事件 |
| SENT | terminated event | 程序终止事件 |

## 如何使用

### 1. 自动启用

日志功能在服务器启动时自动启用，无需额外配置。

### 2. 查看日志

```bash
# 实时查看日志
tail -f logs/dap_server.log

# 查看最近的日志
tail -50 logs/dap_server.log

# 搜索特定消息
grep "initialize" logs/dap_server.log
grep "CONTENTS" logs/dap_server.log
```

### 3. 日志示例

#### 调试会话日志
```
========================================
DAP Server Log - Session Started
========================================
[2026-02-08 12:56:14.228] DAP Server starting...
[2026-02-08 12:56:14.228] TCP server created

[2026-02-08 12:56:14.228] [RECEIVED] [request] {"seq": 1, "type": "request", "command": "initialize"...}
[2026-02-08 12:56:14.228] [SENT] [response] {"command": "initialize", "success": true...}

[2026-02-08 12:56:14.229] [RECEIVED] [request] {"seq": 2, "type": "request", "command": "launch"...}
[2026-02-08 12:56:14.334] [SENT] [response] {"command": "launch", "success": true...}

[2026-02-08 12:56:14.229] [SENT] [terminated event] {"event": "terminated"...}

========================================
DAP Server Log - Session Ended
========================================
```

## 日志文件特性

- ✅ **线程安全**: 使用互斥锁保护文件写入
- ✅ **时间戳**: 精确到毫秒的时间戳
- ✅ **会话标记**: 清晰标记每个调试会话的开始和结束
- ✅ **自动截断**: 超长消息会被截断（显示总字符数）
- ✅ **自动创建**: 日志目录和文件自动创建

## 文件大小考虑

- 每条消息平均约 500-1000 字节
- 典型的调试会话产生 50-200 条消息
- 日志文件大小约 25KB - 200KB

建议定期清理旧日志文件：
```bash
# 清理日志文件
rm logs/dap_server.log

# 或者只保留最近的日志
tail -100 logs/dap_server.log > logs/dap_server.log.bak
mv logs/dap_server.log.bak logs/dap_server.log
```

## 配置

日志功能可以通过修改 `main.cpp` 来禁用：

```cpp
// 在 main() 函数中注释掉初始化代码
// Logger& logger = Logger::getInstance();
// if (!logger.init(logFile)) {
//     std::cerr << "Warning: Failed to initialize logger" << std::endl;
// }
```

## 调试问题时的使用

当调试 DAP 协议问题时，日志文件非常有用：

1. **检查消息顺序**: 验证请求和响应的顺序是否正确
2. **查看错误消息**: 找到失败的请求和错误响应
3. **分析时序**: 了解消息发送和接收的时间关系
4. **重现问题**: 使用日志文件重现调试会话

## 示例：查找特定命令的所有记录

```bash
# 查找所有 initialize 相关的日志
grep -i "initialize" logs/dap_server.log

# 查找所有 launch 请求
grep '"command": "launch"' logs/dap_server.log

# 查找所有错误响应
grep '"success": false' logs/dap_server.log
```
