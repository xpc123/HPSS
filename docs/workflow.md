# 系统工作流程说明

## 快速开始示例

本文档通过一个完整的示例，演示从任务提交到结果输出的完整工作流程。

## 场景：运放电路多Corner仿真

### 步骤1: 准备Job配置

创建配置文件 `amplifier.json`:
```json
{
  "job_id": "job_amp_001",
  "job_name": "OpAmp Full Characterization",
  "schematic": "designs/opamp.sch",
  "corners": ["TT", "SS", "FF"],
  "temperatures": [27, 85, 125],
  "voltages": [1.62, 1.8, 1.98],
  "analyses": [
    {"type": "DC_SWEEP"},
    {"type": "AC_ANALYSIS"}
  ]
}
```

### 步骤2: 提交Job

```bash
./client/submit_job --config amplifier.json
```

**系统内部流程**:

1. **gRPC Server接收请求**
   ```
   GUI Process收到Start()请求
   ```

2. **DAG Manager构建任务图**
   ```
   创建任务:
   ├─ job_amp_001_netlist (Netlist任务)
   └─ job_amp_001_sim_0 (TT, 27°C, 1.62V, DC)
   └─ job_amp_001_sim_1 (TT, 27°C, 1.62V, AC)
   └─ job_amp_001_sim_2 (TT, 27°C, 1.8V, DC)
   └─ ... (共 3×3×3×2 = 54个Simulation任务)
   
   建立依赖:
   job_amp_001_netlist → [所有54个Simulation任务]
   ```

3. **存储到数据库**
   ```sql
   INSERT INTO simulation_jobs VALUES ('job_amp_001', ...);
   INSERT INTO dag_tasks VALUES ('job_amp_001_netlist', ...);
   INSERT INTO dag_tasks VALUES ('job_amp_001_sim_0', ...);
   ...
   ```

4. **Task Scheduler检测就绪任务**
   ```cpp
   扫描DAG找到入度为0的任务:
   → job_amp_001_netlist (无依赖，立即就绪)
   ```

5. **派发到Netlist Queue**
   ```cpp
   netlistQueue.put({
     taskId: "job_amp_001_netlist",
     schematic: "designs/opamp.sch",
     output: "/tmp/netlist_job_amp_001.scs"
   }, priority=150);
   ```

### 步骤3: Netlist Worker处理

**Worker 1 消费任务**:

```
[Netlist Worker 1] Reserved task: job_amp_001_netlist
[Netlist Worker 1] Generating netlist from: designs/opamp.sch
[Netlist Worker 1] Output: /tmp/netlist_job_amp_001.scs
```

**内部操作**:
```cpp
1. reserve() - 获取任务
2. 更新数据库: status = RUNNING
3. 调用EDA工具:
   virtuoso -replay generate_netlist.ocn
4. 验证netlist文件
5. 读取Job配置，创建Simulation任务
6. 批量推送到Simulation Queue:
   for each (corner, temp, voltage, analysis):
       simQueue.put(simTask)
7. delete() - 删除任务
8. 更新数据库: status = COMPLETED
```

**生成的netlist** (`/tmp/netlist_job_amp_001.scs`):
```spice
* Netlist for OpAmp
VDD vdd 0 DC 1.8
VSS vss 0 DC -1.8
M1 out in vdd vdd pmos w=10u l=0.18u
M2 out in vss vss nmos w=5u l=0.18u
...
.end
```

### 步骤4: GUI Process检测Netlist完成

**状态同步循环** (每500ms):
```cpp
[Task Scheduler] Polling database for completed tasks...
[Task Scheduler] Found completed: job_amp_001_netlist
[DAG Manager] Updating task status to COMPLETED
[DAG Manager] Checking successors...
[DAG Manager] Found 54 new ready tasks (all Simulation tasks)
[Task Scheduler] Dispatching 54 simulation tasks...
```

**派发Simulation任务**:
```cpp
for each simTask in readyTasks:
    priority = calculatePriority(simTask)
    # SS和FF corner优先级更高
    if (corner == SS || corner == FF):
        priority += 30
    simQueue.put(simTask, priority)
```

### 步骤5: Simulation Worker并行处理

**8个Simulation Worker同时工作**:

```
[Sim Worker 1] Processing: job_amp_001_sim_0 (TT, 27°C, 1.62V, DC)
[Sim Worker 2] Processing: job_amp_001_sim_1 (TT, 27°C, 1.62V, AC)
[Sim Worker 3] Processing: job_amp_001_sim_6 (SS, 27°C, 1.62V, DC)
[Sim Worker 4] Processing: job_amp_001_sim_7 (SS, 27°C, 1.62V, AC)
[Sim Worker 5] Processing: job_amp_001_sim_12 (FF, 27°C, 1.62V, DC)
[Sim Worker 6] Processing: job_amp_001_sim_13 (FF, 27°C, 1.62V, AC)
[Sim Worker 7] Processing: job_amp_001_sim_18 (TT, 85°C, 1.62V, DC)
[Sim Worker 8] Processing: job_amp_001_sim_19 (TT, 85°C, 1.62V, AC)
```

**单个Worker的处理流程**:
```cpp
1. reserve() - 获取任务
2. 更新状态: RUNNING
3. 生成仿真控制文件:
   .include /tmp/netlist_job_amp_001.scs
   .temp 27
   .option corner=TT
   VDD vdd 0 DC 1.62
   .dc VIN 0 1.8 0.01
   .print dc v(out) i(VDD)
   .end

4. 调用SPICE仿真器:
   hspice -i control.sp -o output.lis

5. 等待仿真完成 (可能需要几分钟)

6. 解析输出文件:
   提取指标:
   - dc_gain = 65.2 dB
   - output_swing = 1.5 V
   - power = 3.2 mW

7. 存储结果到数据库:
   INSERT INTO simulation_results VALUES (
     task_id = 'job_amp_001_sim_0',
     metric_name = 'dc_gain',
     metric_value = 65.2,
     corner = 'TT',
     temperature = 27,
     voltage = 1.62
   );

8. 更新状态: COMPLETED
9. delete() - 删除队列中的任务
```

### 步骤6: 监控进度

**查询Job状态**:
```bash
./client/check_status --job-id job_amp_001
```

**返回结果**:
```
Job: job_amp_001 (OpAmp Full Characterization)
Status: RUNNING
Progress: 35/55 tasks completed (63.6%)
├─ Netlist: COMPLETED
├─ Simulations: 34/54 COMPLETED, 20 RUNNING

Estimated completion: 2 minutes
```

**实时流式更新** (gRPC Stream):
```cpp
client.StreamStatus("job_amp_001", [](StatusUpdate update) {
    cout << update.progress << "% - " << update.message << endl;
});

// 输出:
// 2% - Netlist generation started
// 5% - Netlist completed
// 10% - 5 simulations running
// 25% - 13 simulations completed
// 50% - 27 simulations completed
// 75% - 41 simulations completed
// 100% - All tasks completed
```

### 步骤7: 所有任务完成

**GUI Process检测Job完成**:
```cpp
[Task Scheduler] All tasks completed for job_amp_001
[Task Scheduler] Updating job status to COMPLETED
[Performance Metrics] Saving metrics:
  - Total tasks: 55
  - Execution time: 8 minutes 32 seconds
  - Average task time: 9.3 seconds
  - Resource utilization: 87%
```

### 步骤8: 结果分析

**查询仿真结果**:
```bash
./client/get_results --job-id job_amp_001 --metric dc_gain
```

**输出**:
```
DC Gain Results:
Corner  Temp   Voltage  DC Gain (dB)
--------------------------------------
TT      27°C   1.62V    65.2
TT      27°C   1.8V     67.5
TT      27°C   1.98V    68.1
SS      85°C   1.62V    58.3  ← Worst case
SS      125°C  1.62V    56.7  ← Worst case
FF      -40°C  1.98V    72.4
...

Summary:
  Min:  56.7 dB (SS, 125°C, 1.62V)
  Max:  72.4 dB (FF, -40°C, 1.98V)
  Mean: 64.8 dB
```

## 关键时间点

```
T=0s      用户提交Job
T=0.1s    DAG构建完成
T=0.2s    Netlist任务派发
T=1s      Netlist Worker开始处理
T=15s     Netlist生成完成
T=15.1s   54个Simulation任务派发
T=16s     8个Worker开始并行仿真
T=8m32s   所有仿真完成
T=8m33s   Job状态更新为COMPLETED
```

## 并行度分析

```
时间轴:
0s        [Netlist Worker 1] ████████████████ (15s)
          
15s       [Sim Worker 1] ████████ (8s) ████████ (8s) ████████ (8s) ...
          [Sim Worker 2] ████████      ████████      ████████      ...
          [Sim Worker 3] ████████      ████████      ████████      ...
          [Sim Worker 4] ████████      ████████      ████████      ...
          [Sim Worker 5] ████████      ████████      ████████      ...
          [Sim Worker 6] ████████      ████████      ████████      ...
          [Sim Worker 7] ████████      ████████      ████████      ...
          [Sim Worker 8] ████████      ████████      ████████      ...

总执行时间: 15s (Netlist) + 54/8 * 8s (Simulation) = 15 + 54s = 69s ≈ 1.2分钟

如果串行执行: 15s + 54 * 8s = 447s ≈ 7.5分钟
加速比: 7.5 / 1.2 = 6.25倍
```

## DAG可视化

```
          ┌─────────────────┐
          │ job_amp_001     │
          │  (Netlist)      │
          └────────┬────────┘
                   │
       ┌───────────┴───────────────────────────┐
       │                                       │
       ▼                                       ▼
┌─────────────┐                        ┌─────────────┐
│ TT Corner   │                        │ SS Corner   │
│ (18 tasks)  │                        │ (18 tasks)  │
│             │                        │             │
│ ├─DC_27_1.62│                        │ ├─DC_27_1.62│
│ ├─AC_27_1.62│                        │ ├─AC_27_1.62│
│ ├─DC_27_1.8 │                        │ ├─DC_27_1.8 │
│ └─...       │                        │ └─...       │
└─────────────┘                        └─────────────┘
       │                                       │
       └───────────┬───────────────────────────┘
                   │
                   ▼
          ┌─────────────────┐
          │ FF Corner       │
          │ (18 tasks)      │
          └─────────────────┘
```

## 故障恢复示例

**场景**: Simulation Worker 3 在执行任务时崩溃

```
T=30s    [Sim Worker 3] Processing job_amp_001_sim_10...
T=45s    [Sim Worker 3] CRASHED! (进程退出)
T=60s    [Beanstalk] TTR expired, releasing job
T=61s    [Sim Worker 5] Reserved job_amp_001_sim_10 (重新执行)
T=70s    [Sim Worker 5] Completed job_amp_001_sim_10
```

**系统行为**:
- Beanstalk的TTR机制保证任务不丢失
- 其他Worker自动接管失败的任务
- GUI Process无需感知Worker故障
- 整体Job继续正常执行

## 总结

这个系统通过以下机制实现高性能仿真：

1. **DAG并行化**: 自动识别可并行任务，最大化资源利用
2. **多进程架构**: Worker独立运行，互不干扰
3. **消息队列解耦**: 异步通信，弹性扩展
4. **智能调度**: 优先级、关键路径、反压控制
5. **容错设计**: 任务重试、故障隔离、状态持久化

核心优势：**简单、可靠、高效**
