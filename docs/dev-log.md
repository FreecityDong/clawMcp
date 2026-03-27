# clawMcp 开发日志

## 2026-03-27

- 10:42 CST：启动“`MCP Server <-> 串口 <-> ESP32`”开发，范围包含固件串口命令化、MCP Server 骨架、联调文档。
- 10:45 CST：完成 `src/main.cpp` 第一版改造，固件由循环测试模式切换为串口命令模式，新增命令 `PING/STATUS/OPEN/CLOSE/UP/DOWN/MOVE/STOP`，并统一 `OK/ERR` 响应。
- 10:45 CST：新增 `mcp_server/servo_mcp_server.py`，实现串口传输、命令超时、`OK/ERR` 解析与 MCP tools 暴露。
- 10:45 CST：新增 `mcp_server/requirements.txt` 与 `mcp_server/README.md`，补充依赖安装、串口参数配置与启动说明。
- 10:45 CST：完成基础校验：`python3 -m py_compile mcp_server/servo_mcp_server.py` 通过；当前终端仍无 `pio` 命令，尚未在本环境执行固件编译/烧录验证。
- 10:52 CST：检测本机串口设备，识别到 ESP32 端口为 `/dev/cu.usbserial-110`；已更新 `~/.codex/config.toml` 新增 `mcp_servers.claw_serial` 并设置 `CLAW_SERIAL_PORT`。
- 10:54 CST：创建 `mcp_server/.venv` 并安装 `mcp`、`pyserial` 依赖；更新 `~/.codex/config.toml` 中 `claw_serial.command` 为 `.venv/bin/python`；依赖导入验证通过（`deps-ok`）。
- 11:10 CST：按机械安全窗收紧角度校验：固件 `MOVE` 改为按舵机分别限制（`CLAW 75-145`、`ARM 80-100`）；`mcp_server` 同步增加服务端预校验与可配置环境变量（`CLAW_MIN/MAX_ANGLE`、`ARM_MIN/MAX_ANGLE`）。
