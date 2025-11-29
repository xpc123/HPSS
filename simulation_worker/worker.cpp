#include "worker.h"
#include "../common/logger.h"
#include <chrono>

namespace simulation {

SimulationWorker::SimulationWorker(std::shared_ptr<MessageQueue> simQueue,
                                   std::shared_ptr<DatabaseClient> db)
    : simQueue_(simQueue),
      db_(db),
      simulator_(std::make_unique<Simulator>()),
      running_(false) {
}

SimulationWorker::~SimulationWorker() {
    stop();
}

void SimulationWorker::start() {
    running_.store(true);
    LOG_INFO("SimulationWorker started");
}

void SimulationWorker::stop() {
    running_.store(false);
    LOG_INFO("SimulationWorker stopped");
}

void SimulationWorker::run() {
    LOG_INFO("Simulation Worker entering main loop");
    
    while (running_.load()) {
        try {
            // 1. 从队列获取任务（阻塞，超时5秒）
            std::string taskData = simQueue_->reserve(5);
            
            if (taskData.empty()) {
                continue;  // 超时，继续等待
            }
            
            int64_t jobId = simQueue_->getLastJobId();
            
            // 2. 反序列化任务
            SimulationTask task = SimulationTask::deserialize(taskData);
            
            LOG_INFO("Processing simulation task: " << task.taskId);
            
            // 3. 更新状态为RUNNING
            db_->updateTaskStatus(task.taskId, TaskStatus::RUNNING);
            
            // 4. 处理任务
            bool success = processTask(task);
            
            if (success) {
                // 5. 任务成功 - 删除队列中的任务
                simQueue_->deleteJob(jobId);
                
                // 6. 更新数据库状态
                db_->updateTaskStatus(task.taskId, TaskStatus::COMPLETED);
                
                LOG_INFO("Simulation task completed: " << task.taskId);
                
            } else {
                // 任务失败
                handleTaskFailure(task, "Simulation failed");
            }
            
        } catch (const std::exception& e) {
            LOG_ERROR("Error in simulation worker: " << e.what());
        }
    }
    
    LOG_INFO("Simulation Worker exited main loop");
}

bool SimulationWorker::processTask(const SimulationTask& task) {
    try {
        // 创建结果对象
        SimulationResult result;
        
        // 调用仿真器
        bool success = simulator_->runSimulation(task, result);
        
        // 保存结果到数据库
        db_->saveSimulationResult(result);
        
        // 保存性能指标
        if (success && !result.metrics.empty()) {
            db_->saveMetrics(task.taskId, result.metrics);
        }
        
        return success;
        
    } catch (const std::exception& e) {
        handleTaskFailure(task, e.what());
        return false;
    }
}

std::map<std::string, double> SimulationWorker::parseResults(
    const std::string& outputFile,
    AnalysisType analysisType) {
    
    // Mock版本：结果已经在simulator中生成
    // 真实版本需要解析 .raw 文件或 .lis 文件
    
    std::map<std::string, double> metrics;
    return metrics;
}

void SimulationWorker::handleTaskFailure(const SimulationTask& task, 
                                         const std::string& error) {
    LOG_ERROR("Simulation task failed: " << task.taskId << " - " << error);
    
    // 更新任务状态为 FAILED
    db_->updateTaskStatus(task.taskId, TaskStatus::FAILED);
    
    // 保存错误信息
    SimulationResult result;
    result.taskId = task.taskId;
    result.jobId = task.jobId;
    result.success = false;
    result.executionTime = 0.0;
    result.errorMessage = error;
    
    db_->saveSimulationResult(result);
    
    // 从队列中删除任务
    int64_t jobId = simQueue_->getLastJobId();
    simQueue_->deleteJob(jobId);
}

} // namespace simulation
