# clawMcp

一个基于 **ESP32 + 串口 + MCP Server** 的机械爪控制项目。  
目标是让 AI 客户端（如 Codex/IDE Agent）通过 MCP 工具，稳定控制机械臂升降与夹爪开合。

## 项目特性

- 固件采用串口命令驱动（不再在 `loop()` 内自动循环）
- 支持基础动作：开爪、合爪、抬臂、落臂、按角度移动
- 支持运行中 `STOP` 中断
- 固件与 MCP Server 双层安全角度校验
- MCP 工具接口简单，便于在 Agent 中编排连续动作

## 仓库结构

```text
clawMcp/
├─ src/main.cpp                  # ESP32 固件（串口命令解析 + 舵机控制）
├─ platformio.ini                # PlatformIO 工程配置
├─ mcp_server/
│  ├─ servo_mcp_server.py        # MCP Server（串口桥接）
│  ├─ requirements.txt
│  └─ README.md
└─ docs/
   ├─ servo-mcp-technical-plan.md
   └─ dev-log.md
```

## 系统架构

调用链路：

1. MCP Client（Codex / IDE Agent）
2. `mcp_server/servo_mcp_server.py`
3. USB Serial
4. ESP32 固件（`src/main.cpp`）
5. 舵机动作执行

## 硬件与接线

### 硬件

- ESP32 开发板（`esp32dev`）
- 2 路舵机：
  - CLAW（夹爪开合）
  - ARM（机械臂升降）
- 独立稳定电源（推荐，不建议直接由开发板 5V 给大扭矩舵机供电）
- USB 数据线

### 引脚定义（当前固件）

- `CLAW_PIN = 16`
- `ARM_PIN = 17`

请确保 **舵机电源地与 ESP32 GND 共地**。

## 动作标定与安全范围（当前默认）

来自 `src/main.cpp`：

- 夹爪：
  - `OPEN = 145`
  - `CLOSE = 75`
  - 安全范围：`75 ~ 145`
- 机械臂：
  - `DOWN = 80`
  - `UP = 100`
  - 安全范围：`80 ~ 100`

> 如果机械结构不同，请先修改角度常量并重新烧录，再通过 MCP 侧环境变量同步安全窗。

## 固件编译与烧录（PlatformIO）

### 1) 安装 PlatformIO

可用 VS Code PlatformIO 插件，或命令行 `pio`。

### 2) 编译

```bash
pio run
```

### 3) 烧录

```bash
pio run -t upload
```

### 4) 查看串口日志（可选）

```bash
pio device monitor -b 115200
```

启动后你会看到类似：

- `=== ESP32 机械爪串口控制模式 ===`
- `可用命令: PING | STATUS | OPEN | CLOSE | UP | DOWN | MOVE CLAW <angle> | MOVE ARM <angle> | STOP`

## 串口协议

### 输入命令

- `PING`
- `STATUS`
- `OPEN`
- `CLOSE`
- `UP`
- `DOWN`
- `MOVE CLAW <angle>`
- `MOVE ARM <angle>`
- `STOP`

### 返回格式

- 成功：`OK ...`
- 失败：`ERR <error_code>`

典型成功响应：

```text
OK {"claw":145,"arm":80,"busy":0}
```

## MCP Server 使用

### 1) 安装依赖

```bash
cd mcp_server
python3 -m venv .venv
source .venv/bin/activate
pip install -r requirements.txt
```

### 2) 配置环境变量

```bash
export CLAW_SERIAL_PORT=/dev/cu.usbserial-xxxx
export CLAW_SERIAL_BAUDRATE=115200
export CLAW_SERIAL_READ_TIMEOUT=0.1
export CLAW_SERIAL_COMMAND_TIMEOUT=8.0
export CLAW_MIN_ANGLE=75
export CLAW_MAX_ANGLE=145
export ARM_MIN_ANGLE=80
export ARM_MAX_ANGLE=100
```

### 3) 启动 MCP Server

```bash
cd mcp_server
source .venv/bin/activate
python servo_mcp_server.py
```

### 4) 当前暴露的 MCP tools

- `ping`
- `get_status`
- `claw_open`
- `claw_close`
- `arm_up`
- `arm_down`
- `move_servo(servo, angle)`
- `stop_motion`

## 在 Codex 中配置（示例）

可在 `~/.codex/config.toml` 增加：

```toml
[mcp_servers.claw_serial]
command = "/absolute/path/to/clawMcp/mcp_server/.venv/bin/python"
args = ["/absolute/path/to/clawMcp/mcp_server/servo_mcp_server.py"]

[mcp_servers.claw_serial.env]
CLAW_SERIAL_PORT = "/dev/cu.usbserial-xxxx"
CLAW_SERIAL_BAUDRATE = "115200"
CLAW_MIN_ANGLE = "75"
CLAW_MAX_ANGLE = "145"
ARM_MIN_ANGLE = "80"
ARM_MAX_ANGLE = "100"
```

## 示例：连续动作编排（客户端侧）

当前版本没有内建“一键舞蹈”命令，但可以通过连续调用 tool 实现：

1. `arm_up`
2. `claw_close`
3. `arm_down`
4. `claw_open`

按上述序列循环 N 轮即可。

## 常见问题

### 1) 找不到串口设备

- macOS 常见为 `/dev/cu.usbserial-*` 或 `/dev/cu.SLAB_USBtoUART`
- 先拔插设备再 `ls /dev/cu.*`

### 2) `OUT_OF_RANGE`

- 说明 `MOVE` 角度超出安全窗
- 同时检查固件角度常量与 MCP 环境变量是否一致

### 3) 运动中断或卡顿

- 检查舵机供电是否充足
- 确认共地
- 必要时增大 `CLAW_SERIAL_COMMAND_TIMEOUT`

## 开发文档

- 技术方案：[docs/servo-mcp-technical-plan.md](docs/servo-mcp-technical-plan.md)
- 开发日志：[docs/dev-log.md](docs/dev-log.md)
- MCP 子目录说明：[mcp_server/README.md](mcp_server/README.md)

## 路线图（建议）

- `run_sequence(name)`：固化抓取/释放序列
- `start_dance / stop_dance`：服务端连续动作线程
- 自动串口探测与重连
- 命令耗时与错误统计日志

