# ESP32 舵机控制 MCP 化技术方案

更新日期：2026-03-27  
项目：`clawMcp`

## 1. 背景与目标

当前固件已完成机械结构角度标定，参数如下：

- `CLAW_OPEN_ANGLE = 145`
- `CLAW_CLOSE_ANGLE = 75`
- `ARM_DOWN_ANGLE = 80`
- `ARM_UP_ANGLE = 100`

目标是将现有“循环测试模式”升级为“外部指令控制模式”，并通过 MCP Server 暴露标准工具接口，供 AI 客户端调用。

## 2. 总体架构

调用链路：

1. MCP Client（例如 IDE/Agent）
2. MCP Server（运行在电脑）
3. Serial 串口（USB）
4. ESP32 Firmware（执行舵机动作并回传状态）

分层职责：

- 固件层：执行动作、约束安全边界、上报状态。
- 协议层：定义串口命令与响应格式。
- 服务层：将 MCP tools 映射为串口命令，并处理超时/重连。

## 3. 固件改造方案（ESP32）

### 3.1 控制模式改造

- 移除 `loop()` 中自动循环动作。
- 改为串口按行解析（`\n` 结尾）的命令驱动。

### 3.2 命令集（最小可用）

- `PING`
- `OPEN` / `CLOSE`
- `UP` / `DOWN`
- `MOVE CLAW <angle>`
- `MOVE ARM <angle>`
- `STATUS`
- `STOP`

### 3.3 响应协议

- 成功：`OK {"claw":75,"arm":80,"busy":0}`
- 失败：`ERR <error_code>`

建议错误码：

- `INVALID_CMD`
- `INVALID_ARG`
- `OUT_OF_RANGE`
- `BUSY`
- `TIMEOUT`

### 3.4 安全机制

- 限制角度范围为机械结构安全窗：
  - `CLAW`：`75-145`
  - `ARM`：`80-100`
- `MOVE` 命令必须按舵机类型分别校验范围，超出返回 `OUT_OF_RANGE`。
- 单命令执行超时保护。
- `STOP` 命令可中断当前动作。
- 上电初始化到安全位（建议 `OPEN + DOWN`）。

## 4. MCP Server 设计

### 4.1 模块划分

- `serial_transport`：串口连接、读写、重连、超时。
- `device_protocol`：命令封装与响应解析。
- `mcp_server`：对外暴露 tools。

### 4.2 Tools 设计（第一版）

- `claw_open()`
- `claw_close()`
- `arm_up()`
- `arm_down()`
- `move_servo(servo, angle)`
- `get_status()`
- `stop_motion()`
- `run_sequence(name)`（可选，二期）

`run_sequence(name)` 推荐内置序列：

- `grab`：`OPEN -> DOWN -> CLOSE -> UP`
- `release`：`DOWN -> OPEN -> UP`

## 5. 迭代计划

### 阶段 A：固件指令化

- 完成串口命令解析。
- 保留当前已标定角度常量作为默认参数。
- 用串口终端人工验证全部命令。

### 阶段 B：MCP Server 最小闭环

- 实现 `PING/STATUS/OPEN/CLOSE`。
- 与 MCP Client 联调基础调用链。

### 阶段 C：能力完善

- 增加 `MOVE`、序列动作、`STOP`。
- 增加掉线重连与 busy 状态控制。
- 记录调用日志（命令、耗时、结果）。

## 6. 验收标准

- MCP 调用 `claw_close` 后，夹爪稳定到 `75°` 且返回 `OK`。
- 连续 50 次调用无死机、无串口阻塞。
- USB 拔插后，服务能自动恢复并继续控制。
- 异常指令返回明确 `ERR` 错误码。

## 7. 风险与对策

- 串口端口变化：按 VID/PID 或端口探测自动重连。
- 舵机卡阻电流过大：动作分步、加延时，必要时加硬件限流。
- 命令并发冲突：服务端串行执行并维护 `busy` 状态。

## 8. 建议的下一步

1. 先完成固件串口协议版本（替换当前循环测试逻辑）。
2. 在本机启动最小 MCP Server，先打通 `PING/STATUS/OPEN/CLOSE`。
3. 联调通过后，再加 `MOVE` 和 `run_sequence`。
