# 项目骨架说明

## 项目概述

本项目是一个**高性能仿真计算系统**的完整骨架代码，包含了核心架构设计和关键组件的实现框架。虽然部分功能是框架性代码，但完整展示了系统的架构、工作流程和关键技术点。

## 已实现的核心组件

### ✅ 完整实现的部分

1. **架构设计** (100%)
   - 多进程架构设计
   - DAG任务调度机制
   - 消息队列通信模式
   - 数据库存储方案

2. **核心头文件** (100%)
   - `common/task_types.h` - 任务类型和数据结构定义
   - `common/message_queue.h` - 消息队列接口定义
   - `common/database.h` - 数据库访问接口定义
   - `gui_process/dag_manager.h` - DAG管理器接口
   - `gui_process/task_scheduler.h` - 任务调度器接口
   - `netlist_worker/worker.h` - Netlist Worker接口
   - `simulation_worker/worker.h` - Simulation Worker接口

3. **核心实现** (骨架完整)
   - `gui_process/dag_manager.cpp` - DAG构建、拓扑排序、环路检测
   - `gui_process/task_scheduler.cpp` - 任务调度循环、状态同步
   - `netlist_worker/worker.cpp` - Netlist任务处理流程
   - `netlist_worker/netlist_generator.cpp` - Netlist生成示例

4. **配置文件** (100%)
   - `proto/simulation_control.proto` - gRPC接口定义
   - `scripts/setup_db.sql` - 数据库表结构
   - `examples/amplifier.json` - Job配置示例
   - `CMakeLists.txt` - 构建配置

5. **文档** (100%)
   - `README.md` - 项目总览
   - `docs/architecture.md` - 详细架构文档
   - `docs/workflow.md` - 工作流程说明
   - `interview_questions.md` - 技术面试题

6. **脚本** (100%)
   - `scripts/start_system.sh` - 系统启动脚本
   - `scripts/stop_system.sh` - 系统停止脚本

### ⚠️ 需要补充实现的部分

1. **消息队列实现** (`common/message_queue.cpp`)
   - 需要实际对接Beanstalkd客户端库
   - 建议使用: `libbeanstalk-client` 或自己封装

2. **数据库实现** (`common/database.cpp`)
   - 需要实际对接MySQL/PostgreSQL
   - 建议使用: `libmysqlclient` 或 `libpq`

3. **gRPC服务器** (`gui_process/grpc_server.h/cpp`)
   - 需要实现gRPC服务端逻辑
   - 使用protoc生成的代码作为基础

4. **仿真器封装** (`simulation_worker/simulator.cpp`)
   - 需要实际调用SPICE仿真器
   - 解析仿真输出文件

5. **客户端工具** (`client/submit_job.cpp`, `client/check_status.cpp`)
   - gRPC客户端实现

6. **辅助组件**
   - `common/logger.h/cpp` - 日志系统
   - `common/config.h/cpp` - 配置管理
   - `common/task_types.cpp` - 序列化/反序列化实现

## 文件结构说明

```
high-performance-simulation-system/
├── README.md                          ✅ 项目总览
├── CMakeLists.txt                     ✅ 构建配置
├── interview_questions.md             ✅ 面试题文档
│
├── docs/                              ✅ 文档目录
│   ├── architecture.md                ✅ 架构设计详解
│   └── workflow.md                    ✅ 工作流程说明
│
├── proto/                             ✅ gRPC协议定义
│   └── simulation_control.proto       ✅ 控制接口
│
├── common/                            ✅ 公共组件
│   ├── task_types.h                   ✅ 任务类型定义
│   ├── message_queue.h                ✅ 消息队列接口
│   ├── database.h                     ✅ 数据库接口
│   ├── task_types.cpp                 ⚠️ 需实现序列化
│   ├── message_queue.cpp              ⚠️ 需对接Beanstalkd
│   ├── database.cpp                   ⚠️ 需对接MySQL
│   ├── logger.h/cpp                   ⚠️ 需实现日志
│   └── config.h/cpp                   ⚠️ 需实现配置
│
├── gui_process/                       ✅ GUI进程（调度中心）
│   ├── main.cpp                       ✅ 主程序入口
│   ├── dag_manager.h                  ✅ DAG管理器接口
│   ├── dag_manager.cpp                ✅ DAG实现（完整）
│   ├── task_scheduler.h               ✅ 调度器接口
│   ├── task_scheduler.cpp             ✅ 调度器实现（完整）
│   ├── grpc_server.h                  ⚠️ 需实现gRPC服务
│   └── grpc_server.cpp                ⚠️ 需实现gRPC服务
│
├── netlist_worker/                    ✅ Netlist工作进程
│   ├── main.cpp                       ✅ 主程序入口
│   ├── worker.h                       ✅ Worker接口
│   ├── worker.cpp                     ✅ Worker实现（完整）
│   ├── netlist_generator.h            ✅ Netlist生成器接口
│   └── netlist_generator.cpp          ✅ 示例实现
│
├── simulation_worker/                 ✅ Simulation工作进程
│   ├── main.cpp                       ⚠️ 需补充
│   ├── worker.h                       ✅ Worker接口
│   ├── worker.cpp                     ⚠️ 需实现
│   ├── simulator.h                    ✅ 仿真器接口
│   └── simulator.cpp                  ⚠️ 需实现SPICE调用
│
├── client/                            ⚠️ 客户端工具
│   ├── submit_job.cpp                 ⚠️ 需实现
│   └── check_status.cpp               ⚠️ 需实现
│
├── scripts/                           ✅ 脚本工具
│   ├── start_system.sh                ✅ 启动脚本
│   ├── stop_system.sh                 ✅ 停止脚本
│   └── setup_db.sql                   ✅ 数据库初始化
│
├── examples/                          ✅ 示例配置
│   └── amplifier.json                 ✅ Job配置示例
│
└── tests/                             ⚠️ 测试代码
    ├── test_dag.cpp                   ⚠️ 需实现
    ├── test_scheduler.cpp             ⚠️ 需实现
    └── test_integration.cpp           ⚠️ 需实现
```

## 代码完整度评估

| 模块 | 完整度 | 说明 |
|------|--------|------|
| 架构设计 | 100% | 完整的架构文档和设计 |
| DAG管理器 | 95% | 核心算法完整，可直接使用 |
| 任务调度器 | 90% | 主要逻辑完整，需补充细节 |
| Netlist Worker | 85% | 框架完整，需对接EDA工具 |
| Simulation Worker | 60% | 接口定义完整，需实现执行逻辑 |
| 消息队列 | 40% | 接口定义完整，需对接Beanstalkd |
| 数据库 | 40% | 接口和表结构完整，需实现SQL操作 |
| gRPC服务 | 30% | proto定义完整，需实现服务端 |
| 客户端工具 | 20% | 需实现gRPC客户端 |

## 关键技术实现状态

### ✅ 已完整实现

1. **DAG构建算法**
   ```cpp
   // gui_process/dag_manager.cpp
   bool DAGManager::buildDAG(const JobConfig& config)
   - 从Job配置构建完整DAG
   - 创建Netlist任务和Simulation任务
   - 建立依赖关系
   ```

2. **拓扑排序**
   ```cpp
   vector<string> DAGManager::topologicalSort()
   - Kahn算法实现
   - 用于确定任务执行顺序
   ```

3. **环路检测**
   ```cpp
   bool DAGManager::hasCycle()
   - DFS算法检测环路
   - 确保DAG无环
   ```

4. **就绪任务检测**
   ```cpp
   vector<TaskNode> DAGManager::getReadyTasks()
   - 扫描入度为0的任务
   - 检查依赖是否完成
   ```

5. **任务调度循环**
   ```cpp
   void TaskScheduler::scheduleLoop()
   - 定期扫描就绪任务
   - 派发到消息队列
   - 反压控制
   ```

6. **状态同步机制**
   ```cpp
   void TaskScheduler::statusSyncLoop()
   - 轮询数据库检测完成任务
   - 触发后续任务调度
   ```

### ⚠️ 需要补充的实现

1. **消息队列客户端**
   ```cpp
   // common/message_queue.cpp - 需要实现
   
   // 使用libbeanstalk示例:
   #include <beanstalk.h>
   
   bool MessageQueue::connect() {
       handle_ = beanstalk_connect(host_.c_str(), port_);
       return (handle_ != nullptr);
   }
   
   int64_t MessageQueue::put(const string& data, int priority) {
       return beanstalk_put(handle_, 
           data.c_str(), data.size(), 
           priority, 0, ttr_);
   }
   ```

2. **数据库操作**
   ```cpp
   // common/database.cpp - 需要实现
   
   // 使用MySQL C API示例:
   #include <mysql/mysql.h>
   
   bool DatabaseClient::connect() {
       mysql_ = mysql_init(nullptr);
       return mysql_real_connect(mysql_, 
           host_.c_str(), user_.c_str(), 
           password_.c_str(), dbName_.c_str(), 
           port_, nullptr, 0) != nullptr;
   }
   
   bool DatabaseClient::updateTaskStatus(
       const string& taskId, TaskStatus status) {
       
       string sql = "UPDATE dag_tasks SET status='" 
           + toString(status) + "' WHERE task_id='" 
           + taskId + "'";
       return mysql_query(mysql_, sql.c_str()) == 0;
   }
   ```

3. **gRPC服务端**
   ```cpp
   // gui_process/grpc_server.cpp - 需要实现
   
   class SimulationControlImpl : public SimulationControl::Service {
       Status Start(ServerContext* context,
                    const StartRequest* request,
                    StartResponse* response) override {
           JobConfig config = parseRequest(request);
           bool success = scheduler_->submitJob(config);
           response->set_success(success);
           return Status::OK;
       }
   };
   ```

4. **SPICE仿真调用**
   ```cpp
   // simulation_worker/simulator.cpp - 需要实现
   
   bool Simulator::run(const SimulationTask& task) {
       // 生成控制文件
       string ctrlFile = generateControlFile(task);
       
       // 调用HSPICE
       string cmd = "hspice -i " + ctrlFile 
           + " -o " + task.outputFile;
       int ret = system(cmd.c_str());
       
       return (ret == 0);
   }
   ```

## 如何使用这个骨架

### 第一阶段：理解架构

1. 阅读 `README.md` 了解项目概览
2. 阅读 `docs/architecture.md` 理解详细架构
3. 阅读 `docs/workflow.md` 了解工作流程
4. 查看 `interview_questions.md` 深入理解技术细节

### 第二阶段：补充实现

1. **优先实现基础组件**
   ```bash
   # 按照以下顺序实现:
   1. common/message_queue.cpp  (消息队列客户端)
   2. common/database.cpp       (数据库操作)
   3. common/task_types.cpp     (序列化/反序列化)
   ```

2. **实现Worker进程**
   ```bash
   4. simulation_worker/simulator.cpp  (SPICE调用)
   5. simulation_worker/worker.cpp     (Worker逻辑)
   6. simulation_worker/main.cpp       (主程序)
   ```

3. **实现gRPC服务**
   ```bash
   7. gui_process/grpc_server.cpp  (gRPC服务端)
   8. client/submit_job.cpp        (客户端工具)
   9. client/check_status.cpp      (状态查询工具)
   ```

### 第三阶段：测试和优化

1. 单元测试
2. 集成测试
3. 性能优化
4. 容错测试

## 编译和运行

### 前置依赖

```bash
# 安装依赖库
sudo apt-get install -y \
    cmake \
    g++ \
    libprotobuf-dev \
    protobuf-compiler \
    libgrpc++-dev \
    libmysqlclient-dev \
    beanstalkd

# 或者使用yum (RHEL/CentOS)
sudo yum install -y \
    cmake3 \
    gcc-c++ \
    protobuf-devel \
    grpc-devel \
    mysql-devel \
    beanstalkd
```

### 编译项目

```bash
# 创建build目录
mkdir build && cd build

# 配置
cmake ..

# 编译
make -j8

# 安装（可选）
sudo make install
```

### 启动系统

```bash
# 1. 初始化数据库
mysql -u root -p < scripts/setup_db.sql

# 2. 启动系统
./scripts/start_system.sh

# 3. 提交测试任务
./build/client/submit_job --config examples/amplifier.json

# 4. 查询状态
./build/client/check_status --job-id job_amplifier_001

# 5. 停止系统
./scripts/stop_system.sh
```

## 扩展建议

### 短期改进

1. 实现基础的日志系统
2. 添加配置文件支持（YAML/TOML）
3. 实现命令行参数解析
4. 添加基本的错误处理

### 中期改进

1. 添加监控和指标收集（Prometheus）
2. 实现Web UI（React + gRPC-Web）
3. 支持更多仿真器（Spectre, NgSpice）
4. 实现Monte Carlo仿真

### 长期优化

1. 容器化部署（Docker + Kubernetes）
2. 机器学习优化调度策略
3. 分布式文件系统集成
4. 云原生架构改造

## 总结

这个项目骨架提供了：

✅ **完整的架构设计** - 多进程、消息队列、DAG调度
✅ **核心算法实现** - 拓扑排序、环路检测、任务调度
✅ **清晰的接口定义** - 所有核心组件的头文件
✅ **详细的文档** - 架构说明、工作流程、面试题
✅ **可运行的骨架** - 补充实现后即可运行

通过这个骨架，可以：
1. 快速理解EDA仿真系统的架构
2. 学习DAG任务调度的实现
3. 掌握多进程分布式系统的设计
4. 为面试准备完整的项目经验

这是一个**生产级系统的骨架**，补充实现后可以实际使用！
