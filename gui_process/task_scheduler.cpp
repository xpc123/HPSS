#include "task_scheduler.h"
#include <chrono>
#include <thread>

namespace simulation {

TaskScheduler::TaskScheduler(std::shared_ptr<DAGManager> dagManager,
                             std::shared_ptr<MessageQueue> netlistQueue,
                             std::shared_ptr<MessageQueue> simQueue,
                             std::shared_ptr<DatabaseClient> db)
    : dagManager_(dagManager),
      netlistQueue_(netlistQueue),
      simQueue_(simQueue),
      db_(db),
      running_(false),
      netlistDispatchPaused_(false),
      scheduleIntervalMs_(100),
      statusSyncIntervalMs_(500) {
}

TaskScheduler::~TaskScheduler() {
    stop();
}

void TaskScheduler::start() {
    if (running_.load()) {
        return;
    }
    
    running_.store(true);
    
    // 启动调度线程
    scheduleThread_ = std::make_unique<std::thread>([this]() {
        this->scheduleLoop();
    });
    
    // 启动状态同步线程
    statusSyncThread_ = std::make_unique<std::thread>([this]() {
        this->statusSyncLoop();
    });
}

void TaskScheduler::stop() {
    if (!running_.load()) {
        return;
    }
    
    running_.store(false);
    
    if (scheduleThread_ && scheduleThread_->joinable()) {
        scheduleThread_->join();
    }
    
    if (statusSyncThread_ && statusSyncThread_->joinable()) {
        statusSyncThread_->join();
    }
}

bool TaskScheduler::submitJob(const JobConfig& config) {
    // 1. 在数据库中创建Job记录
    db_->createJob(config);
    
    // 2. 构建DAG
    bool success = dagManager_->buildDAG(config);
    
    if (success) {
        // 调度器会自动检测并派发就绪任务
        return true;
    }
    
    return false;
}

void TaskScheduler::cancelJob(const std::string& jobId) {
    // 更新数据库状态
    db_->updateJobStatus(jobId, "CANCELLED");
    
    // 从DAG中移除
    dagManager_->removeJob(jobId);
}

void TaskScheduler::pauseNetlistDispatch() {
    netlistDispatchPaused_.store(true);
}

void TaskScheduler::resumeNetlistDispatch() {
    netlistDispatchPaused_.store(false);
}

void TaskScheduler::setScheduleInterval(int intervalMs) {
    scheduleIntervalMs_ = intervalMs;
}

void TaskScheduler::scheduleLoop() {
    while (running_.load()) {
        try {
            // 1. 检查队列反压
            checkQueueBackpressure();
            
            // 2. 获取所有就绪任务
            auto readyTasks = dagManager_->getReadyTasks();
            
            // 3. 派发任务
            for (auto& task : readyTasks) {
                dispatchTask(task);
            }
            
            // 4. 睡眠一段时间
            std::this_thread::sleep_for(
                std::chrono::milliseconds(scheduleIntervalMs_));
            
        } catch (const std::exception& e) {
            // 记录错误日志
            // LOG_ERROR("Schedule loop error: " << e.what());
        }
    }
}

void TaskScheduler::statusSyncLoop() {
    while (running_.load()) {
        try {
            // 检查并处理已完成的任务
            checkCompletedTasks();
            
            std::this_thread::sleep_for(
                std::chrono::milliseconds(statusSyncIntervalMs_));
            
        } catch (const std::exception& e) {
            // LOG_ERROR("Status sync error: " << e.what());
        }
    }
}

void TaskScheduler::dispatchTask(const TaskNode& task) {
    switch (task.type) {
        case TaskType::NETLIST:
            if (!netlistDispatchPaused_.load()) {
                dispatchNetlistTask(task);
            }
            break;
            
        case TaskType::SIMULATION:
            dispatchSimulationTask(task);
            break;
            
        case TaskType::POST_PROCESS:
            // TODO: 处理后处理任务
            break;
    }
}

void TaskScheduler::dispatchNetlistTask(const TaskNode& task) {
    // 构造Netlist任务
    NetlistTask netlistTask;
    netlistTask.taskId = task.taskId;
    netlistTask.jobId = task.jobId;
    
    auto it = task.parameters.find("schematic");
    if (it != task.parameters.end()) {
        netlistTask.schematic = it->second;
    }
    
    netlistTask.outputNetlist = "/tmp/netlist_" + task.taskId + ".scs";
    
    // 计算优先级
    int priority = calculatePriority(task);
    
    // 推送到队列
    netlistQueue_->put(netlistTask.serialize(), priority);
    
    // 更新DAG状态
    dagManager_->updateTaskStatus(task.taskId, TaskStatus::QUEUED);
    
    // 更新数据库
    db_->updateTaskStatus(task.taskId, TaskStatus::QUEUED);
}

void TaskScheduler::dispatchSimulationTask(const TaskNode& task) {
    // 构造Simulation任务
    SimulationTask simTask;
    simTask.taskId = task.taskId;
    simTask.jobId = task.jobId;
    
    // 从parameters中提取仿真条件
    auto cornerIt = task.parameters.find("corner");
    if (cornerIt != task.parameters.end()) {
        simTask.condition.corner = parseProcessCorner(cornerIt->second);
    }
    
    auto tempIt = task.parameters.find("temperature");
    if (tempIt != task.parameters.end()) {
        simTask.condition.temperature = std::stod(tempIt->second);
    }
    
    auto voltageIt = task.parameters.find("voltage");
    if (voltageIt != task.parameters.end()) {
        simTask.condition.voltage = std::stod(voltageIt->second);
    }
    
    auto analysisIt = task.parameters.find("analysis");
    if (analysisIt != task.parameters.end()) {
        simTask.analysisType = parseAnalysisType(analysisIt->second);
    }
    
    auto netlistTaskIt = task.parameters.find("netlist_task");
    if (netlistTaskIt != task.parameters.end()) {
        simTask.netlistFile = "/tmp/netlist_" + netlistTaskIt->second + ".scs";
    }
    
    simTask.outputFile = "/tmp/sim_" + task.taskId + ".raw";
    
    // 计算优先级
    int priority = calculatePriority(task);
    
    // 推送到队列
    simQueue_->put(simTask.serialize(), priority);
    
    // 更新状态
    dagManager_->updateTaskStatus(task.taskId, TaskStatus::QUEUED);
    db_->updateTaskStatus(task.taskId, TaskStatus::QUEUED);
}

void TaskScheduler::checkCompletedTasks() {
    // 从数据库查询最近完成的任务
    auto completedTasks = db_->getRecentlyCompletedTasks();
    
    for (const auto& taskId : completedTasks) {
        handleTaskCompletion(taskId);
    }
}

void TaskScheduler::handleTaskCompletion(const std::string& taskId) {
    // 1. 更新DAG中的任务状态
    dagManager_->updateTaskStatus(taskId, TaskStatus::COMPLETED);
    
    // 2. 获取新就绪的任务
    auto newReadyTasks = dagManager_->getNewReadyTasks(taskId);
    
    // 3. 派发新就绪的任务
    for (auto& task : newReadyTasks) {
        dispatchTask(task);
    }
    
    // 4. 检查Job是否全部完成
    const TaskNode* task = dagManager_->getTask(taskId);
    if (task != nullptr) {
        int progress = dagManager_->getJobProgress(task->jobId);
        if (progress == 100) {
            // Job完成
            db_->updateJobStatus(task->jobId, "COMPLETED");
        }
    }
}

int TaskScheduler::calculatePriority(const TaskNode& task) {
    // 基础优先级
    int priority = task.priority;
    
    // Netlist任务优先级更高（因为会阻塞多个Simulation任务）
    if (task.type == TaskType::NETLIST) {
        priority += 50;
    }
    
    // SS和FF corner优先级更高（worst-case）
    auto cornerIt = task.parameters.find("corner");
    if (cornerIt != task.parameters.end()) {
        if (cornerIt->second == "SS" || cornerIt->second == "FF") {
            priority += 30;
        }
    }
    
    // TODO: 根据关键路径调整优先级
    
    return priority;
}

void TaskScheduler::checkQueueBackpressure() {
    // 检查Simulation队列深度
    size_t simQueueSize = simQueue_->size();
    const size_t MAX_QUEUE_SIZE = 1000;
    const size_t MIN_QUEUE_SIZE = 100;
    
    if (simQueueSize > MAX_QUEUE_SIZE) {
        // 暂停Netlist派发
        pauseNetlistDispatch();
    } else if (simQueueSize < MIN_QUEUE_SIZE) {
        // 恢复Netlist派发
        resumeNetlistDispatch();
    }
}

} // namespace simulation
