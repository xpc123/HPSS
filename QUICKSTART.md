# MVP 快速编译和运行指南

## 依赖安装

```bash
# Ubuntu/Debian
sudo apt-get update
sudo apt-get install -y \
    cmake \
    g++ \
    libzmq3-dev \
    libsqlite3-dev \
    nlohmann-json3-dev

# 如果 nlohmann-json 不可用，可以手动下载
# wget https://github.com/nlohmann/json/releases/download/v3.11.2/json.hpp
# sudo mkdir -p /usr/include/nlohmann
# sudo mv json.hpp /usr/include/nlohmann/
```

## 编译

```bash
cd /ADE1/users/xpengche/project/lscs

# 创建构建目录
mkdir -p build
cd build

# 配置和编译
cmake ..
make -j4

# 检查编译结果
ls -lh gui_process netlist_worker simulation_worker
```

## 运行

### 方式1：使用启动脚本（推荐）

```bash
cd /ADE1/users/xpengche/project/lscs

# 启动系统（带测试Job）
chmod +x scripts/start_mvp.sh scripts/stop_mvp.sh
./scripts/start_mvp.sh --clean

# 查看日志
tail -f /tmp/gui_process.log
tail -f /tmp/netlist_worker_1.log
tail -f /tmp/simulation_worker_1.log

# 停止系统
./scripts/stop_mvp.sh
```

### 方式2：手动启动

```bash
cd /ADE1/users/xpengche/project/lscs/build

# Terminal 1: GUI Process
./gui_process tcp://*:5555 tcp://*:5556 /tmp/simulation.db --test

# Terminal 2-3: Netlist Workers
./netlist_worker tcp://localhost:5555 tcp://localhost:5556 /tmp/simulation.db
./netlist_worker tcp://localhost:5555 tcp://localhost:5556 /tmp/simulation.db

# Terminal 4-7: Simulation Workers
./simulation_worker tcp://localhost:5556 /tmp/simulation.db
./simulation_worker tcp://localhost:5556 /tmp/simulation.db
./simulation_worker tcp://localhost:5556 /tmp/simulation.db
./simulation_worker tcp://localhost:5556 /tmp/simulation.db
```

## 验证运行

### 检查进程
```bash
ps aux | grep -E "(gui_process|netlist_worker|simulation_worker)"
```

### 检查数据库
```bash
sqlite3 /tmp/simulation.db "SELECT * FROM jobs;"
sqlite3 /tmp/simulation.db "SELECT task_id, status FROM tasks;"
sqlite3 /tmp/simulation.db "SELECT * FROM results;"
```

### 查看输出文件
```bash
ls -lh /tmp/netlist_*.scs
ls -lh /tmp/sim_*.raw
```

## 测试Job的预期流程

1. GUI Process 创建测试 Job (--test 参数)
2. 生成 1 个 Netlist 任务 + 4 个 Simulation 任务
   - 2 corners (TT, SS) × 2 temperatures (27°C, 85°C) × 1 voltage × 2 analyses = 8 tasks
3. Netlist Worker 处理 Netlist 任务 (~1-2秒)
4. Scheduler 自动派发 Simulation 任务
5. Simulation Workers 并行处理 (~2-5秒/任务)
6. 所有任务完成

总耗时约：10-30秒（取决于Worker数量）

## 故障排查

### 问题：ZeroMQ 连接失败
```bash
# 检查端口
netstat -an | grep 555

# 确保使用正确的地址
# GUI: tcp://*:5555 (bind)
# Worker: tcp://localhost:5555 (connect)
```

### 问题：数据库锁定
```bash
# 删除数据库重新开始
rm -f /tmp/simulation.db
```

### 问题：编译错误
```bash
# 缺少 nlohmann/json.hpp
# 手动下载并放到 /usr/include/nlohmann/

# 缺少 ZeroMQ
sudo apt-get install libzmq3-dev

# 缺少 filesystem 库
# 在 CMakeLists.txt 中添加 stdc++fs
```

## 性能调优

### 增加 Worker 数量
编辑 `scripts/start_mvp.sh`:
```bash
NUM_NETLIST_WORKERS=4
NUM_SIM_WORKERS=16
```

### 调整调度间隔
在 gui_process/main.cpp 中:
```cpp
g_scheduler->setScheduleInterval(50);  // 50ms instead of 100ms
```

## 下一步

- 实现 gRPC 接口进行远程控制
- 添加 Web UI 展示任务状态
- 集成真实的 Spectre/HSPICE 仿真器
- 添加分布式部署支持
