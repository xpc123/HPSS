# HPSS 用户手册

**High-Performance Simulation System - 分布式电路仿真任务调度系统**

---

## 快速开始

### 1. 构建项目

```bash
cd /ADE1/users/xpengche/project/HPSS
mkdir -p build && cd build
cmake ..
make -j4
```

### 2. 启动系统

```bash
cd /ADE1/users/xpengche/project/HPSS

# 方式1：单 Worker 模式（开发测试）
./scripts/start.sh

# 方式2：多 Worker 模式（生产环境，10 netlist + 20 simulation）
./scripts/start.sh 10 20
```

### 3. 使用 CLI 提交任务

```bash
# 提交任务
./build/sim_cli submit \
    --name "MyJob" \
    --user "username" \
    --schematic "/path/to/circuit.sch"

# 查询状态
./build/sim_cli status <JOB_ID>

# 获取结果
./build/sim_cli result <JOB_ID>

# 列出所有任务
./build/sim_cli list
```

### 4. 停止系统

```bash
./scripts/stop.sh
```

---

## 系统架构

```
CLI客户端 (gRPC) ──┐
                   │
GUI本地API ────────┼──→ GUI Process (调度中心)
                   │    ├─ gRPC Server
                   │    ├─ Task Scheduler
                   │    └─ SQLite Database
                   ↓
            ZeroMQ 消息队列
                   ↓
    ┌──────────────┴──────────────┐
    ↓                             ↓
Netlist Workers          Simulation Workers
(可启动多个)              (可启动多个)
    ↓                             ↓
         SQLite Database
```

### 核心组件

1. **GUI Process**: 任务调度中心，提供 gRPC 服务
2. **Netlist Worker**: 网表生成，支持多实例并行
3. **Simulation Worker**: 仿真执行，支持多实例并行
4. **CLI Client**: 命令行工具，通过 gRPC 远程调用
5. **ZeroMQ**: 消息队列，自动负载均衡
6. **SQLite**: 数据库，存储任务状态和结果

---

## 使用指南

### 启动系统

#### 单 Worker 模式（开发/测试）
```bash
./scripts/start.sh
# 启动：1 GUI + 1 Netlist Worker + 1 Simulation Worker
```

#### 多 Worker 模式（生产环境）
```bash
./scripts/start.sh 10 20
# 启动：1 GUI + 10 Netlist Workers + 20 Simulation Workers

# 常用配置
./scripts/start.sh 5 10   # 小规模
./scripts/start.sh 20 40  # 大规模
```

### CLI 命令详解

#### 提交任务
```bash
./build/sim_cli submit \
    --name "Amplifier_Sim" \
    --user "engineer1" \
    --schematic "/data/circuits/amp.sch" \
    --corners "TT,SS,FF" \
    --temps "27,85" \
    --voltages "1.8,1.62,1.98" \
    --analyses "DC_SWEEP,AC_ANALYSIS" \
    --priority 5
```

#### 查询任务状态
```bash
./build/sim_cli status <JOB_ID>

# 输出示例：
# Job ID: job_1733184000
# Status: COMPLETED
# Progress: 8/8 tasks completed
# Created: 2024-12-02 10:30:00
```

#### 获取仿真结果
```bash
./build/sim_cli result <JOB_ID>

# 输出示例：
# Job: job_1733184000
# Results:
#   - DC_SWEEP_TT_27_1.8: gain=45dB, power=2.5mW
#   - AC_ANALYSIS_TT_27_1.8: bandwidth=1.2GHz
```

#### 列出所有任务
```bash
# 列出当前用户的所有任务
./build/sim_cli list

# 列出特定用户的任务
./build/sim_cli list --user "engineer1"

# 按状态过滤
./build/sim_cli list --status RUNNING
```

### 监控系统

#### 查看日志
```bash
# GUI 进程日志
tail -f /tmp/hpss_logs/gui.log

# Netlist Worker 日志
tail -f /tmp/hpss_logs/netlist_worker_*.log

# Simulation Worker 日志
tail -f /tmp/hpss_logs/simulation_worker_*.log
```

#### 查看进程状态
```bash
ps aux | grep -E "gui_process|netlist_worker|simulation_worker"
```

#### 数据库查询
```bash
sqlite3 /tmp/simulation.db

# 查询任务
SELECT * FROM jobs ORDER BY created_at DESC LIMIT 10;

# 统计状态
SELECT status, COUNT(*) FROM jobs GROUP BY status;
```

---

## 系统配置

### Worker 数量配置

编辑启动脚本或使用命令行参数：

```bash
# 方法1：命令行参数
./scripts/start.sh <NUM_NETLIST> <NUM_SIM>

# 方法2：手动启动额外 Worker
./build/netlist_worker tcp://localhost:5555 tcp://localhost:5556 /tmp/simulation.db &
./build/simulation_worker tcp://localhost:5556 /tmp/simulation.db &
```

### 推荐配比

根据公式：`Netlist : Simulation = 1 : (tasks_per_job × netlist_time / sim_time)`

| 场景 | Netlist | Simulation | 总计 |
|------|---------|------------|------|
| 开发测试 | 1 | 2 | 3 |
| 小规模 | 5 | 10 | 15 |
| 标准生产 | 10 | 20 | 30 |
| 大规模 | 20 | 40 | 60 |

### 端口配置

| 服务 | 端口 | 协议 |
|------|------|------|
| gRPC Server | 50051 | gRPC |
| Netlist Queue | 5555 | ZeroMQ |
| Simulation Queue | 5556 | ZeroMQ |

---

## 性能指标

### 吞吐量

- **单 Worker**：~30 jobs/分钟
- **10 Netlist + 20 Simulation**：~300 jobs/分钟（netlist），~240 tasks/分钟（simulation）

### 扩展性

- 支持数百个 Workers 并行
- ZeroMQ 自动负载均衡
- 近线性性能提升

---

## 故障排查

### 系统启动失败

**症状**：启动脚本报错  
**原因**：端口被占用  
**解决**：
```bash
# 检查端口
netstat -tuln | grep -E '5555|5556|50051'

# 清理旧进程
./scripts/stop.sh
killall gui_process netlist_worker simulation_worker
```

### 任务卡在 QUEUED

**症状**：任务长时间停留在 QUEUED 状态  
**原因**：Worker 未启动或崩溃  
**解决**：
```bash
# 检查 Worker 进程
ps aux | grep worker

# 查看日志
tail -f /tmp/hpss_logs/*.log

# 重启系统
./scripts/stop.sh
./scripts/start.sh 10 20
```

### gRPC 连接失败

**症状**：sim_cli 报 "failed to connect"  
**原因**：GUI Process 未启动  
**解决**：
```bash
# 检查 GUI 进程
ps aux | grep gui_process

# 查看日志
tail -f /tmp/hpss_logs/gui.log

# 重启 GUI
./scripts/stop.sh
./scripts/start.sh
```

### 数据库错误

**症状**：数据库锁定或损坏  
**原因**：多个进程并发写入  
**解决**：
```bash
# 停止系统
./scripts/stop.sh

# 备份数据库
cp /tmp/simulation.db /tmp/simulation.db.bak

# 删除数据库重新初始化
rm -f /tmp/simulation.db
./scripts/start.sh
```

---

## 技术参考

### 消息队列（ZeroMQ）

- **模式**：PUSH/PULL（单向消息传递）
- **负载均衡**：自动分发到空闲 Worker
- **消息格式**：`jobId|taskData`

### 数据库（SQLite）

**Schema**:
- `jobs`: 任务信息（job_id, user, status, 时间戳）
- `tasks`: 子任务信息（task_id, job_id, type, status）
- `results`: 仿真结果（metrics, 执行时间）

**索引**:
- `idx_jobs_user`, `idx_jobs_status`
- `idx_tasks_job`, `idx_tasks_status`

### gRPC API

**服务接口**:
- `SubmitJob`: 提交任务
- `GetJobStatus`: 查询状态
- `GetJobResults`: 获取结果
- `ListJobs`: 列出任务
- `CancelJob`: 取消任务

---

## 开发指南

### GUI 本地 API 调用

```cpp
// 在 GUI 进程中直接调用
#include "task_scheduler.h"
#include "database.h"

TaskScheduler scheduler(queue1, queue2, db);

Job job;
job.name = "MyJob";
job.user = "local_user";
job.schematic_path = "/path/to/schematic";
job.priority = 5;

int job_id = scheduler.submitJob(job);

// 查询状态
Job result = db->getJob(job_id);
```

### CLI 远程调用

```bash
# CLI 通过 gRPC 调用 GUI Process
./build/sim_cli submit --name "MyJob" --user "remote_user" --schematic "/path"

# 内部流程：
# sim_cli → gRPC → GUI Process → TaskScheduler → Database
```

---

## 常见问题 (FAQ)

**Q: 如何确定最优 Worker 数量？**  
A: 运行性能测试，观察 CPU 使用率。通常 Netlist:Simulation = 1:2~4。

**Q: Worker 数量是否越多越好？**  
A: 不是。过多 Worker 会导致 CPU 上下文切换开销增加。

**Q: 支持跨机器部署吗？**  
A: 当前版本不支持。需要修改 ZeroMQ 地址为公网 IP。

**Q: 如何持久化消息队列？**  
A: ZeroMQ 不持久化。生产环境建议升级到 RabbitMQ/Kafka。

**Q: 支持任务优先级吗？**  
A: 当前版本支持设置优先级，但调度器未实现。需要后续开发。

---

## 项目文件结构

```
HPSS/
├── build/                          # 编译输出
│   ├── gui_process
│   ├── netlist_worker
│   ├── simulation_worker
│   └── sim_cli
├── common/                         # 公共库
│   ├── database.{h,cpp}
│   ├── message_queue.{h,cpp}
│   └── task_types.{h,cpp}
├── gui_process/                    # GUI 进程
│   ├── main.cpp
│   ├── task_scheduler.h
│   ├── dag_manager.{h,cpp}
│   └── grpc_server.{h,cpp}
├── netlist_worker/                 # Netlist Worker
│   ├── main.cpp
│   ├── worker.{h,cpp}
│   └── netlist_generator.{h,cpp}
├── simulation_worker/              # Simulation Worker
│   ├── main.cpp
│   ├── worker.{h,cpp}
│   └── simulator.{h,cpp}
├── client/                         # CLI 客户端
│   └── sim_cli.cpp
├── proto/                          # gRPC 协议
│   └── simulation_control.proto
├── scripts/                        # 脚本
│   ├── start.sh                    # 启动脚本
│   ├── stop.sh                     # 停止脚本
│   └── setup_db.sql                # 数据库初始化
└── docs/                           # 文档
    └── USER_GUIDE.md               # 本文档
```

---

## 附录：完整示例

### 完整工作流程

```bash
# 1. 构建
cd /ADE1/users/xpengche/project/HPSS
mkdir -p build && cd build
cmake .. && make -j4
cd ..

# 2. 启动系统（10 netlist + 20 simulation）
./scripts/start.sh 10 20

# 3. 提交任务
./build/sim_cli submit \
    --name "ProductionRun_001" \
    --user "prod_user" \
    --schematic "/data/circuits/amplifier.sch" \
    --corners "TT,SS,FF" \
    --temps "27,85" \
    --voltages "1.8" \
    --analyses "DC_SWEEP,AC_ANALYSIS"

# 4. 监控（获取 JOB_ID）
./build/sim_cli list

# 5. 查询状态
./build/sim_cli status job_1733184000

# 6. 获取结果
./build/sim_cli result job_1733184000

# 7. 停止系统
./scripts/stop.sh
```

### 批量任务提交

```bash
#!/bin/bash
# 批量提交 100 个任务

for i in {1..100}; do
    ./build/sim_cli submit \
        --name "Job_$i" \
        --user "batch_user" \
        --schematic "/data/circuits/circuit_$i.sch" \
        --priority $(( $i % 10 ))
    
    echo "Submitted Job $i"
    sleep 0.1
done
```

---

## 版本历史

- **v1.0** (2024-12): 初始版本
  - 支持多 Worker 并行
  - 双操作模式（GUI API + CLI gRPC）
  - ZeroMQ 消息队列
  - SQLite 数据库

---

## 技术支持

- **项目路径**: `/ADE1/users/xpengche/project/HPSS`
- **日志位置**: `/tmp/hpss_logs/`
- **数据库位置**: `/tmp/simulation.db`
- **联系人**: xpengche

---

**文档版本**: v1.0  
**最后更新**: 2024-12-02
