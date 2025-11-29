#!/bin/bash

# High-Performance Simulation System - Stop Script

echo "Stopping Simulation System..."
echo ""

PID_DIR="/tmp/lscs_pids"

# 停止函数
stop_process() {
    local pid_file="$PID_DIR/$1.pid"
    if [ -f "$pid_file" ]; then
        local pid=$(cat "$pid_file")
        if kill -0 "$pid" 2>/dev/null; then
            echo "Stopping $1 (PID: $pid)..."
            kill "$pid"
            rm -f "$pid_file"
        else
            echo "$1 not running (stale PID file)"
            rm -f "$pid_file"
        fi
    else
        echo "$1 PID file not found"
    fi
}

# 停止所有 Workers
for pid_file in "$PID_DIR"/*.pid; do
    if [ -f "$pid_file" ]; then
        process_name=$(basename "$pid_file" .pid)
        stop_process "$process_name"
    fi
done

echo ""
echo "All processes stopped!"
echo ""

# 清理 PID 目录
rm -rf "$PID_DIR"
