#!/usr/bin/env python3
"""Serial MCP server for ESP32 claw/arm control."""

from __future__ import annotations

import json
import os
import threading
import time
from typing import Any

import serial
from mcp.server.fastmcp import FastMCP


class SerialServoClient:
    def __init__(
        self,
        port: str,
        baudrate: int = 115200,
        read_timeout: float = 0.1,
        command_timeout: float = 8.0,
    ) -> None:
        self._port = port
        self._baudrate = baudrate
        self._read_timeout = read_timeout
        self._command_timeout = command_timeout
        self._serial: serial.Serial | None = None
        self._lock = threading.Lock()

    def _ensure_open(self) -> serial.Serial:
        if self._serial and self._serial.is_open:
            return self._serial

        self._serial = serial.Serial(
            port=self._port,
            baudrate=self._baudrate,
            timeout=self._read_timeout,
            write_timeout=self._read_timeout,
        )

        # Skip banner lines printed after MCU reset/boot.
        time.sleep(0.2)
        self._serial.reset_input_buffer()
        return self._serial

    @staticmethod
    def _parse_ok_line(line: str) -> dict[str, Any]:
        payload = line[2:].strip()
        result: dict[str, Any] = {"ok": True, "raw": line}

        if not payload:
            return result

        if payload.startswith("{"):
            result["status"] = json.loads(payload)
            return result

        if " {" in payload:
            message, maybe_json = payload.split(" ", 1)
            result["message"] = message
            if maybe_json.startswith("{"):
                result["status"] = json.loads(maybe_json)
            else:
                result["detail"] = maybe_json
            return result

        result["message"] = payload
        return result

    def send_command(self, command: str) -> dict[str, Any]:
        with self._lock:
            conn = self._ensure_open()
            conn.reset_input_buffer()
            conn.write(f"{command}\n".encode("utf-8"))
            conn.flush()

            lines: list[str] = []
            deadline = time.monotonic() + self._command_timeout

            while time.monotonic() < deadline:
                raw = conn.readline()
                if not raw:
                    continue

                line = raw.decode("utf-8", errors="replace").strip()
                if not line:
                    continue

                lines.append(line)
                if line.startswith("OK"):
                    response = self._parse_ok_line(line)
                    response["command"] = command
                    response["lines"] = lines
                    return response

                if line.startswith("ERR"):
                    error_code = line[3:].strip() or "UNKNOWN"
                    raise RuntimeError(
                        f"device error for command '{command}': {error_code}"
                    )

            raise TimeoutError(
                f"timeout waiting response for '{command}', lines={lines}"
            )


def _env_int(name: str, default: int) -> int:
    value = os.getenv(name)
    if value is None:
        return default
    return int(value)


def _env_float(name: str, default: float) -> float:
    value = os.getenv(name)
    if value is None:
        return default
    return float(value)


SERIAL_PORT = os.getenv("CLAW_SERIAL_PORT", "/dev/cu.usbserial-0001")
SERIAL_BAUDRATE = _env_int("CLAW_SERIAL_BAUDRATE", 115200)
SERIAL_READ_TIMEOUT = _env_float("CLAW_SERIAL_READ_TIMEOUT", 0.1)
SERIAL_COMMAND_TIMEOUT = _env_float("CLAW_SERIAL_COMMAND_TIMEOUT", 8.0)
CLAW_MIN_ANGLE = _env_int("CLAW_MIN_ANGLE", 75)
CLAW_MAX_ANGLE = _env_int("CLAW_MAX_ANGLE", 145)
ARM_MIN_ANGLE = _env_int("ARM_MIN_ANGLE", 80)
ARM_MAX_ANGLE = _env_int("ARM_MAX_ANGLE", 100)

CLAW_SAFE_MIN_ANGLE, CLAW_SAFE_MAX_ANGLE = sorted((CLAW_MIN_ANGLE, CLAW_MAX_ANGLE))
ARM_SAFE_MIN_ANGLE, ARM_SAFE_MAX_ANGLE = sorted((ARM_MIN_ANGLE, ARM_MAX_ANGLE))

client = SerialServoClient(
    port=SERIAL_PORT,
    baudrate=SERIAL_BAUDRATE,
    read_timeout=SERIAL_READ_TIMEOUT,
    command_timeout=SERIAL_COMMAND_TIMEOUT,
)

mcp = FastMCP("claw-serial-mcp")


@mcp.tool()
def ping() -> dict[str, Any]:
    """Check MCU serial link health."""
    return client.send_command("PING")


@mcp.tool()
def get_status() -> dict[str, Any]:
    """Get current claw/arm angle and busy state."""
    return client.send_command("STATUS")


@mcp.tool()
def claw_open() -> dict[str, Any]:
    """Move claw to calibrated OPEN angle."""
    return client.send_command("OPEN")


@mcp.tool()
def claw_close() -> dict[str, Any]:
    """Move claw to calibrated CLOSE angle."""
    return client.send_command("CLOSE")


@mcp.tool()
def arm_up() -> dict[str, Any]:
    """Move arm to calibrated UP angle."""
    return client.send_command("UP")


@mcp.tool()
def arm_down() -> dict[str, Any]:
    """Move arm to calibrated DOWN angle."""
    return client.send_command("DOWN")


@mcp.tool()
def move_servo(servo: str, angle: int) -> dict[str, Any]:
    """Move servo to an absolute angle within configured safe range."""
    servo_name = servo.strip().upper()
    if servo_name not in {"CLAW", "ARM"}:
        raise ValueError("servo must be 'CLAW' or 'ARM'")
    if not isinstance(angle, int):
        raise ValueError("angle must be int")

    if servo_name == "CLAW":
        min_angle, max_angle = CLAW_SAFE_MIN_ANGLE, CLAW_SAFE_MAX_ANGLE
    else:
        min_angle, max_angle = ARM_SAFE_MIN_ANGLE, ARM_SAFE_MAX_ANGLE

    if angle < min_angle or angle > max_angle:
        raise ValueError(
            f"{servo_name} angle {angle} out of safe range [{min_angle}, {max_angle}]"
        )

    return client.send_command(f"MOVE {servo_name} {angle}")


@mcp.tool()
def stop_motion() -> dict[str, Any]:
    """Request stop. Effective during ongoing movement."""
    return client.send_command("STOP")


if __name__ == "__main__":
    mcp.run()
