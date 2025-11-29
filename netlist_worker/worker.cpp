#include "worker.h"
#include "../common/logger.h"
#include <iostream>
#include <chrono>

namespace simulation {

NetlistWorker::NetlistWorker(std::shared_ptr<MessageQueue> netlistQueue,
                             std::shared_ptr<MessageQueue> simQueue,
                             std::shared_ptr<DatabaseClient> db)
    : netlistQueue_(netlistQueue),
      simQueue_(simQueue),
      db_(db),
      generator_(std::make_unique<NetlistGenerator>()),
      running_(false) {
}

NetlistWorker::~NetlistWorker() {
    stop();
}

void NetlistWorker::start() {
    running_.store(true);
    LOG_INFO("NetlistWorker started");
}

void NetlistWorker::stop() {
    running_.store(false);
    LOG_INFO("NetlistWorker stopped");
}

void NetlistWorker::run() {
    LOG_INFO("Netlist Worker entering main loop");
    
    while (running_.load()) {
        try {
            // 1. 从队列获取任务（阻塞，超时5秒）
            std::string taskData = netlistQueue_->reserve(5);
            
            if (taskData.empty()) {
                continue;  // 超时，继续等待
            }
            
            int64_t jobId = netlistQueue_->getLastJobId();
            
            // 2. 反序列化任务
            NetlistTask task = NetlistTask::deserialize(taskData);
            
            LOG_INFO("Processing netlist task: " << task.taskId);
            
            // 3. 更新状态为RUNNING
            db_->updateTaskStatus(task.taskId, TaskStatus::RUNNING);
            
            // 4. 处理任务
            bool success = processTask(task);
            
            if (success) {
                // 5. 任务成功 - 删除队列中的任务
                netlistQueue_->deleteJob(jobId);
                
                // 6. 更新数据库状态
                db_->updateTaskStatus(task.taskId, TaskStatus::COMPLETED);
                
                // 7. Simulation任务会由Scheduler自动派发
                dispatchSimulationTasks(task);
                
                LOG_INFO("Netlist task completed: " << task.taskId);
                
            } else {
                // 任务失败
                handleTaskFailure(task, "Netlist generation failed");
            }
            
        } catch (const std::exception& e) {
            LOG_ERROR("Error in netlist worker: " << e.what());
        }
    }
    
    LOG_INFO("Netlist Worker exited main loop");
}

bool NetlistWorker::processTask(const NetlistTask& task) {
    auto startTime = std::chrono::steady_clock::now();
    
    try {
        // 调用Netlist生成器
        bool success = generator_->generate(
            task.schematic,
            task.outputNetlist,
            task.parameters
        );
        
        auto endTime = std::chrono::steady_clock::now();
        auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(
            endTime - startTime).count();
        
        LOG_INFO("Netlist generation took " << duration << "ms");
        
        // 保存结果到数据库
        SimulationResult result;
        result.taskId = task.taskId;
        result.jobId = task.jobId;
        result.success = success;
        result.executionTime = duration / 1000.0;
        result.errorMessage = success ? "" : "Generation failed";
        
        db_->saveSimulationResult(result);
        
        return success;
        
    } catch (const std::exception& e) {
        handleTaskFailure(task, e.what());
        return false;
    }
}

void NetlistWorker::dispatchSimulationTasks(const NetlistTask& netlistTask) {
    // 在我们的架构中，TaskScheduler会检测到netlist任务完成
    // 并自动派发依赖的simulation任务
    LOG_INFO("Netlist task " << netlistTask.taskId 
             << " completed, simulation tasks will be auto-dispatched by scheduler");
}

void NetlistWorker::handleTaskFailure(const NetlistTask& task, 
                                      const std::string& error) {
    LOG_ERROR("Netlist task failed: " << task.taskId << " - " << error);
    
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
    int64_t jobId = netlistQueue_->getLastJobId();
    netlistQueue_->deleteJob(jobId);
}

} // namespace simulation
    simTask.condition.corner = ProcessCorner::TT;
    simTask.condition.temperature = 27.0;
    simTask.condition.voltage = 1.8;
    simTask.analysisType = AnalysisType::DC_SWEEP;
    simTask.outputFile = "/tmp/sim_" + simTask.taskId + ".raw";
    
    // 推送到Simulation队列
    simQueue_->put(simTask.serialize(), 1024);
    
    std::cout << "Dispatched simulation task: " << simTask.taskId << std::endl;
}

void NetlistWorker::handleTaskFailure(const NetlistTask& task, const std::string& error) {
    // 记录错误到数据库
    db_->updateTaskStatus(task.taskId, TaskStatus::FAILED);
    
    // TODO: 记录详细错误信息
    std::cerr << "Task " << task.taskId << " failed: " << error << std::endl;
}

} // namespace simulation
