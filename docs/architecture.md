# 系统架构文档

## 1. 架构概述

高性能仿真计算系统采用**多进程 + 消息队列**的分布式架构，通过DAG（有向无环图）管理任务依赖关系，实现大规模并行仿真任务的高效调度和执行。

### 1.1 核心设计理念

- **关注点分离**: GUI进程专注DAG管理和调度，Worker进程专注任务执行
- **进程解耦**: 通过消息队列实现异步通信，各进程独立部署和扩展
- **状态持久化**: 使用数据库保证任务状态的一致性和可追溯性
- **水平扩展**: Worker进程可根据负载动态增减
- **容错设计**: 进程故障隔离，任务自动重试

### 1.2 系统架构图

```
┌─────────────────────────────────────────────────────────────────┐
│                          用户层                                  │
│  ┌────────────┐  ┌────────────┐  ┌────────────┐                │
│  │  Web UI    │  │  CLI Tool  │  │ gRPC Client│                │
│  └──────┬─────┘  └──────┬─────┘  └──────┬─────┘                │
└─────────┼────────────────┼────────────────┼─────────────────────┘
          │                │                │
          └────────────────┴────────────────┘
                           │
                    gRPC / HTTP/2
                           │
┌──────────────────────────▼──────────────────────────────────────┐
│                    GUI Process (单进程)                          │
│  ┌──────────────────────────────────────────────────────────┐   │
│  │  DAG Manager - 任务图构建与维护                           │   │
│  │  · 根据Job配置构建完整DAG                                 │   │
│  │  · 维护任务依赖关系（前驱、后继、入度）                   │   │
│  │  · 检测循环依赖，确保DAG无环                              │   │
│  │  · 关键路径分析和优化                                     │   │
│  └──────────────────────────────────────────────────────────┘   │
│  ┌──────────────────────────────────────────────────────────┐   │
│  │  Task Scheduler - 任务调度引擎                            │   │
│  │  · 扫描就绪任务（依赖已满足）                             │   │
│  │  · 优先级计算和排序                                       │   │
│  │  · 任务派发到消息队列                                     │   │
│  │  · 状态同步和后续任务触发                                 │   │
│  │  · 反压控制和负载均衡                                     │   │
│  └──────────────────────────────────────────────────────────┘   │
│  ┌──────────────────────────────────────────────────────────┐   │
│  │  gRPC Server - 控制接口                                   │   │
│  │  · Start() - 启动仿真任务                                 │   │
│  │  · Stop() - 停止任务                                      │   │
│  │  · Status() - 查询任务状态                                │   │
│  │  · StreamStatus() - 流式推送状态更新                      │   │
│  └──────────────────────────────────────────────────────────┘   │
└────────────┬────────────────────────┬───────────────────────────┘
             │                        │
       派发Netlist任务          状态查询/更新
             │                        │
             ▼                        ▼
┌────────────────────────┐   ┌──────────────────┐
│   Netlist Queue        │   │   SQL Database   │
│   (Beanstalkd)         │   │   - jobs         │
│   · 优先级队列          │   │   - tasks        │
│   · TTR超时控制         │   │   - results      │
│   · 任务持久化          │   │   - metrics      │
└───────┬────────────────┘   └──────────────────┘
        │                             ▲
    消费任务                          │
        │                        存储状态/结果
        ▼                             │
┌─────────────────────────────────────┴───────────────┐
│            Netlist Worker Pool (多进程)              │
│  ┌────────────┐  ┌────────────┐  ┌────────────┐    │
│  │  Worker 1  │  │  Worker 2  │  │  Worker N  │    │
│  │  ┌──────┐  │  │  ┌──────┐  │  │  ┌──────┐  │    │
│  │  │Netlist│ │  │  │Netlist│ │  │  │Netlist│ │    │
│  │  │ Gen   │ │  │  │ Gen   │ │  │  │ Gen   │ │    │
│  │  └──────┘  │  │  └──────┘  │  │  └──────┘  │    │
│  └────────────┘  └────────────┘  └────────────┘    │
└─────────────────────────┬───────────────────────────┘
                          │
                  生成netlist并派发
                  Simulation任务
                          │
                          ▼
              ┌────────────────────────┐
              │  Simulation Queue      │
              │  (Beanstalkd)          │
              │  · Corner分组           │
              │  · 资源需求标记         │
              └───────┬────────────────┘
                      │
                  消费任务
                      │
                      ▼
┌─────────────────────────────────────────────────────┐
│         Simulation Worker Pool (多进程)              │
│  ┌────────────┐  ┌────────────┐  ┌────────────┐    │
│  │  Worker 1  │  │  Worker 2  │  │  Worker N  │    │
│  │  ┌──────┐  │  │  ┌──────┐  │  │  ┌──────┐  │    │
│  │  │SPICE │  │  │  │SPICE │  │  │  │SPICE │  │    │
│  │  │Engine│  │  │  │Engine│  │  │  │Engine│  │    │
│  │  └──────┘  │  │  └──────┘  │  │  └──────┘  │    │
│  └────────────┘  └────────────┘  └────────────┘    │
└─────────────────────────┬───────────────────────────┘
                          │
                   存储仿真结果
                          │
                          ▼
                ┌──────────────────┐
                │   SQL Database   │
                │  · results表      │
                │  · metrics表      │
                └──────────────────┘
```

## 2. 核心组件详解

### 2.1 GUI Process - DAG调度中心

**职责**:
- 唯一的控制中心，管理所有Job的生命周期
- 构建和维护任务依赖图（DAG）
- 实时监控任务状态，触发后续任务

**关键算法**:
1. **DAG构建**: 根据Job配置，创建Netlist任务和多个Simulation任务
2. **依赖检查**: 使用DFS检测环路，Kahn算法拓扑排序
3. **就绪检测**: 扫描入度为0且依赖已完成的任务
4. **关键路径**: 计算最长路径，优化调度顺序

**状态同步**:
- **轮询方式** (当前实现): 定期查询数据库获取完成的任务
- **事件驱动** (优化方案): 使用数据库触发器或消息队列回调

### 2.2 Netlist Worker - 网表生成进程

**职责**:
- 从Netlist Queue消费任务
- 调用EDA工具生成电路网表
- 为每个corner创建Simulation任务
- 推送Simulation任务到队列

**工作流程**:
```cpp
1. reserve() 从队列获取任务
2. 更新任务状态为RUNNING
3. 调用Netlist生成器 (EDA工具接口)
4. 验证生成的netlist文件
5. 根据corner配置创建Simulation任务
6. 推送到Simulation Queue
7. delete() 删除已完成的任务
8. 更新数据库状态为COMPLETED
```

**Corner展开示例**:
```
Netlist Task (1个)
    └─> Simulation Tasks (5 corners × 3 temps × 3 voltages = 45个)
        ├─> TT_27C_1.8V
        ├─> TT_27C_1.62V
        ├─> TT_27C_1.98V
        ├─> SS_125C_1.62V
        └─> ...
```

### 2.3 Simulation Worker - 仿真执行进程

**职责**:
- 从Simulation Queue消费任务
- 执行SPICE仿真
- 解析仿真输出，提取性能指标
- 存储结果到数据库

**支持的仿真器**:
- HSPICE
- Spectre
- NgSpice
- FastSPICE

**性能指标提取**:
- DC分析: 增益、输出摆幅
- AC分析: 带宽、相位裕度、增益裕度
- 瞬态分析: 建立时间、压摆率

## 3. 数据流

### 3.1 任务提交流程

```
1. 用户提交Job配置 (JSON)
   ↓
2. gRPC Server接收请求
   ↓
3. DAG Manager构建任务图
   · 创建1个Netlist任务
   · 创建N个Simulation任务 (corner展开)
   · 建立依赖关系
   ↓
4. 存储到数据库
   ↓
5. Task Scheduler检测到就绪任务
   ↓
6. 派发Netlist任务到队列
```

### 3.2 Netlist处理流程

```
1. Netlist Worker从队列获取任务
   ↓
2. 调用EDA工具生成netlist
   ↓
3. 验证netlist文件
   ↓
4. 查询该Job的corner配置
   ↓
5. 为每个corner创建Simulation任务
   ↓
6. 批量推送到Simulation Queue
   ↓
7. 更新Netlist任务状态为COMPLETED
```

### 3.3 Simulation处理流程

```
1. Simulation Worker从队列获取任务
   ↓
2. 读取netlist文件
   ↓
3. 生成仿真控制文件 (添加.dc/.ac/.tran语句)
   ↓
4. 调用SPICE仿真器执行
   ↓
5. 等待仿真完成
   ↓
6. 解析输出文件 (.raw/.csv)
   ↓
7. 提取性能指标
   ↓
8. 存储结果到数据库
   ↓
9. 更新任务状态为COMPLETED
```

### 3.4 状态同步流程

```
1. Simulation Worker完成任务
   ↓
2. 更新数据库 task.status = COMPLETED
   ↓
3. GUI Process轮询检测 (每500ms)
   ↓
4. 发现新完成的任务
   ↓
5. DAG Manager更新任务状态
   ↓
6. 检查后继任务的入度
   ↓
7. 发现新就绪任务
   ↓
8. Task Scheduler派发新任务
```

## 4. 关键技术

### 4.1 DAG调度算法

**拓扑排序** (Kahn算法):
```cpp
queue<Task> zeroInDegree;
for (task : allTasks) {
    if (task.inDegree == 0)
        zeroInDegree.push(task);
}

while (!zeroInDegree.empty()) {
    task = zeroInDegree.pop();
    dispatch(task);
    
    for (successor : task.successors) {
        successor.inDegree--;
        if (successor.inDegree == 0)
            zeroInDegree.push(successor);
    }
}
```

**关键路径法** (CPM):
1. 正向遍历: 计算每个任务的最早开始时间 (ES)
2. 反向遍历: 计算每个任务的最晚开始时间 (LS)
3. 松弛时间: Slack = LS - ES
4. Slack = 0 的任务在关键路径上

### 4.2 优先级调度

```cpp
int calculatePriority(Task task) {
    int priority = task.basePriority;
    
    // Netlist优先级更高 (阻塞多个Simulation)
    if (task.type == NETLIST)
        priority += 50;
    
    // Worst corner优先
    if (task.corner == SS || task.corner == FF)
        priority += 30;
    
    // 关键路径任务优先
    if (isOnCriticalPath(task))
        priority += 40;
    
    return priority;
}
```

### 4.3 反压控制

```cpp
void checkBackpressure() {
    size_t simQueueSize = simQueue->size();
    
    if (simQueueSize > MAX_QUEUE_SIZE) {
        // 暂停Netlist派发，避免队列爆炸
        scheduler->pauseNetlistDispatch();
    } else if (simQueueSize < MIN_QUEUE_SIZE) {
        // 恢复Netlist派发
        scheduler->resumeNetlistDispatch();
    }
}
```

### 4.4 任务重试机制

```cpp
const int MAX_RETRIES = 3;
int retryCount = 0;

while (retryCount < MAX_RETRIES) {
    try {
        processTask(task);
        queue->delete(jobId);
        break;
    } catch (Exception& e) {
        retryCount++;
        if (retryCount >= MAX_RETRIES) {
            queue->bury(jobId);  // 放入失败队列
        } else {
            // 延迟重试 (指数退避)
            int delay = 60 * pow(2, retryCount-1);
            queue->release(jobId, priority, delay);
        }
    }
}
```

## 5. 扩展性设计

### 5.1 水平扩展

**Worker进程扩展**:
```bash
# 根据负载动态增加Worker
for i in {1..10}; do
    ./netlist_worker --worker-id netlist_$i &
done

for i in {1..20}; do
    ./simulation_worker --worker-id sim_$i &
done
```

**分布式部署**:
- Worker可部署在不同物理机器
- 通过网络访问同一个Beanstalkd和数据库
- 支持多数据中心部署

### 5.2 资源感知调度

```cpp
struct WorkerCapability {
    int cpuCores;
    int memoryGB;
    bool hasGPU;
    set<string> supportedSimulators;
};

// 将GPU加速任务派发到GPU Worker
if (task.requiresGPU) {
    dispatchToGPUWorker(task);
}
```

### 5.3 队列分片

```cpp
// 按仿真类型创建不同队列
BeanstalkClient dcQueue("dc_analysis_queue");
BeanstalkClient acQueue("ac_analysis_queue");
BeanstalkClient tranQueue("tran_analysis_queue");

// 专门的Worker消费特定队列
if (workerType == DC_SPECIALIZED) {
    dcQueue.reserve();
}
```

## 6. 性能优化

### 6.1 并行度最大化

- Netlist完成后，所有corner的Simulation可并行
- 不同Job之间完全并行
- Worker数量可根据CPU核心数配置

### 6.2 缓存优化

- DAG在内存中缓存，避免频繁查询数据库
- Netlist文件可缓存，避免重复生成
- 仿真结果预聚合，减少数据库压力

### 6.3 批量操作

```cpp
// 批量更新任务状态
db->updateTaskStatusBatch(taskIds, COMPLETED);

// 批量插入仿真结果
db->saveMetricsBatch(results);
```

## 7. 容错设计

### 7.1 进程故障隔离

- GUI进程故障: 不影响正在执行的Worker
- Worker故障: 任务自动重新入队，其他Worker接管
- 数据库故障: 连接池自动重连，事务回滚

### 7.2 任务超时控制

- TTR (Time To Run): 任务执行超时自动释放
- 心跳机制: Worker定期更新心跳，超时视为故障

### 7.3 数据一致性

- 数据库事务保证原子性
- 幂等性设计: 任务可重复执行
- 乐观锁避免并发冲突

## 8. 监控与调试

### 8.1 日志系统

- 分级日志: DEBUG/INFO/WARNING/ERROR
- 结构化日志: JSON格式，便于解析
- 集中日志: 使用ELK Stack聚合

### 8.2 性能指标

- 任务吞吐量: 每分钟完成的任务数
- 队列深度: 实时监控队列积压
- Worker利用率: 忙碌/空闲时间比
- 端到端延迟: 任务提交到完成的总时间

### 8.3 分布式追踪

- 使用Jaeger或Zipkin
- 追踪完整的任务执行链路
- 识别性能瓶颈

## 9. 安全性

### 9.1 认证授权

- gRPC使用TLS加密
- API Token认证
- 用户权限控制

### 9.2 资源限制

- 任务队列长度限制
- 单用户并发Job数限制
- 仿真时间限制

## 10. 未来扩展

### 10.1 优化方向

- [ ] 机器学习优化调度策略
- [ ] 自动Corner选择和重要性采样
- [ ] 分布式文件系统 (HDFS/S3)
- [ ] 容器化部署 (Docker + Kubernetes)
- [ ] Service Mesh (Istio)

### 10.2 功能增强

- [ ] 实时仿真状态可视化
- [ ] 交互式结果分析
- [ ] 自动设计优化循环
- [ ] Monte Carlo仿真支持
- [ ] 版本控制和回滚
