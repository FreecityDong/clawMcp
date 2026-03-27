# 串口 MCP Server（ESP32 舵机）

该目录提供 `MCP Server <-> 串口 <-> ESP32` 的第一版实现。

## 1. 安装依赖

```bash
cd mcp_server
python3 -m venv .venv
source .venv/bin/activate
pip install -r requirements.txt
```

## 2. 配置串口参数

通过环境变量配置：

- `CLAW_SERIAL_PORT`：串口设备名（必改，例如 macOS 常见 `/dev/cu.usbserial-xxxx`）
- `CLAW_SERIAL_BAUDRATE`：默认 `115200`
- `CLAW_SERIAL_READ_TIMEOUT`：默认 `0.1`（秒）
- `CLAW_SERIAL_COMMAND_TIMEOUT`：默认 `8.0`（秒）
- `CLAW_MIN_ANGLE`：夹爪最小安全角度，默认 `75`
- `CLAW_MAX_ANGLE`：夹爪最大安全角度，默认 `145`
- `ARM_MIN_ANGLE`：机械臂最小安全角度，默认 `80`
- `ARM_MAX_ANGLE`：机械臂最大安全角度，默认 `100`

示例：

```bash
export CLAW_SERIAL_PORT=/dev/cu.usbserial-0001
export CLAW_SERIAL_BAUDRATE=115200
export ARM_MIN_ANGLE=80
export ARM_MAX_ANGLE=100
```

## 3. 启动 Server

```bash
cd mcp_server
source .venv/bin/activate
python servo_mcp_server.py
```

## 4. 已暴露工具

- `ping`
- `get_status`
- `claw_open`
- `claw_close`
- `arm_up`
- `arm_down`
- `move_servo(servo, angle)`（`servo` 仅支持 `CLAW` 或 `ARM`，并且角度必须在安全范围内）
- `stop_motion`

## 5. 串口协议约定

固件返回：

- `OK ...`
- `ERR ...`

MCP Server 会忽略中间调试行，读取到最终 `OK` 或 `ERR` 作为命令结果。
