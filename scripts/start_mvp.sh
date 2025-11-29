#!/bin/bash

# High-Performance Simulation System - Startup Script (MVP)

set -e

echo "========================================="
echo " Starting Simulation System (MVP)"
echo "========================================="
echo ""

# 配置
PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="${PROJECT_ROOT}/build"
DB_PATH="/tmp/simulation.db"
NETLIST_QUEUE="tcp://*:5555"
SIM_QUEUE="tcp://*:5556"

# Worker 数量
NUM_NETLIST_WORKERS=2
NUM_SIM_WORKERS=4

# PID 文件目录
PID_DIR="/tmp/lscs_pids"
mkdir -p "$PID_DIR"

echo "Project Root: $PROJECT_ROOT"
echo "Build Directory: $BUILD_DIR"
echo "Database: $DB_PATH"
echo ""

# 检查构建目录
if [ ! -d "$BUILD_DIR" ]; then
    echo "Error: Build directory not found. Please run:"
    echo "  mkdir build && cd build && cmake .. && make"
    exit 1
fi

# 检查可执行文件
check_executable() {
    if [ ! -f "$BUILD_DIR/$1" ]; then
        echo "Error: $1 not found. Please build the project first."
        exit 1
    fi
}

echo "Checking executables..."
check_executable "gui_process"
check_executable "netlist_worker"
check_executable "simulation_worker"
echo "  All executables found!"
echo ""

# 清理旧的数据库（可选）
if [ "$1" = "--clean" ]; then
    echo "Cleaning old database..."
    rm -f "$DB_PATH"
    echo "  Database cleaned!"
    echo ""
fi

# 启动 GUI Process
echo "Starting GUI Process..."
"$BUILD_DIR/gui_process" "$NETLIST_QUEUE" "$SIM_QUEUE" "$DB_PATH" --test > /tmp/gui_process.log 2>&1 &
GUI_PID=$!
echo "$GUI_PID" > "$PID_DIR/gui_process.pid"
echo "  GUI Process started (PID: $GUI_PID)"
echo "  Log: /tmp/gui_process.log"
sleep 2

# 启动 Netlist Workers
echo "Starting $NUM_NETLIST_WORKERS Netlist Workers..."
for i in $(seq 1 $NUM_NETLIST_WORKERS); do
    "$BUILD_DIR/netlist_worker" "tcp://localhost:5555" "tcp://localhost:5556" "$DB_PATH" \
        > "/tmp/netlist_worker_$i.log" 2>&1 &
    WORKER_PID=$!
    echo "$WORKER_PID" > "$PID_DIR/netlist_worker_$i.pid"
    echo "  Netlist Worker $i started (PID: $WORKER_PID)"
done

# 启动 Simulation Workers
echo "Starting $NUM_SIM_WORKERS Simulation Workers..."
for i in $(seq 1 $NUM_SIM_WORKERS); do
    "$BUILD_DIR/simulation_worker" "tcp://localhost:5556" "$DB_PATH" \
        > "/tmp/simulation_worker_$i.log" 2>&1 &
    WORKER_PID=$!
    echo "$WORKER_PID" > "$PID_DIR/simulation_worker_$i.pid"
    echo "  Simulation Worker $i started (PID: $WORKER_PID)"
done

echo ""
echo "========================================="
echo " System Started Successfully!"
echo "========================================="
echo ""
echo "Processes:"
echo "  - GUI Process (Scheduler): PID $GUI_PID"
echo "  - Netlist Workers: $NUM_NETLIST_WORKERS"
echo "  - Simulation Workers: $NUM_SIM_WORKERS"
echo ""
echo "Logs:"
echo "  - GUI: /tmp/gui_process.log"
echo "  - Workers: /tmp/*_worker_*.log"
echo ""
echo "To stop the system, run:"
echo "  ./scripts/stop_system.sh"
echo ""
echo "To watch logs:"
echo "  tail -f /tmp/gui_process.log"
echo "  tail -f /tmp/*_worker_*.log"
echo ""
