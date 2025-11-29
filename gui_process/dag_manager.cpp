#include "dag_manager.h"
#include <algorithm>
#include <queue>
#include <set>
#include <chrono>

namespace simulation {

DAGManager::DAGManager() {
    // 初始化
}

DAGManager::~DAGManager() {
    // 清理资源
}

bool DAGManager::buildDAG(const JobConfig& config) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    // 1. 创建Netlist任务
    std::string netlistTaskId = createNetlistTask(config);
    
    // 2. 为每个corner创建Simulation任务
    std::vector<std::string> simTaskIds = createSimulationTasks(netlistTaskId, config);
    
    // 3. 建立依赖关系: Netlist -> Simulations
    for (const auto& simTaskId : simTaskIds) {
        addDependency(netlistTaskId, simTaskId);
    }
    
    // 4. 可选：添加后处理任务（汇总所有corner结果）
    // TODO: createPostProcessTask(simTaskIds, config);
    
    return true;
}

bool DAGManager::addTask(const TaskNode& task) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    // 临时添加节点
    graph_[task.taskId] = task;
    
    // 检测环路
    if (hasCycle()) {
        graph_.erase(task.taskId);
        return false;
    }
    
    // 记录Job到任务的映射
    jobTasks_[task.jobId].push_back(task.taskId);
    
    return true;
}

bool DAGManager::addDependency(const std::string& fromTaskId, const std::string& toTaskId) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    if (graph_.find(fromTaskId) == graph_.end() || 
        graph_.find(toTaskId) == graph_.end()) {
        return false;
    }
    
    // 添加边
    graph_[fromTaskId].successors.push_back(toTaskId);
    graph_[toTaskId].dependencies.push_back(fromTaskId);
    graph_[toTaskId].inDegree++;
    
    return true;
}

void DAGManager::updateTaskStatus(const std::string& taskId, TaskStatus status) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    auto it = graph_.find(taskId);
    if (it != graph_.end()) {
        it->second.status = status;
        
        if (status == TaskStatus::COMPLETED) {
            it->second.endTime = std::chrono::system_clock::now().time_since_epoch().count();
        } else if (status == TaskStatus::RUNNING) {
            it->second.startTime = std::chrono::system_clock::now().time_since_epoch().count();
        }
    }
}

std::vector<TaskNode> DAGManager::getReadyTasks() {
    std::lock_guard<std::mutex> lock(mutex_);
    
    std::vector<TaskNode> readyTasks;
    
    for (auto& [taskId, task] : graph_) {
        // 入度为0 且状态为PENDING
        if (task.inDegree == 0 && task.status == TaskStatus::PENDING) {
            readyTasks.push_back(task);
        }
    }
    
    return readyTasks;
}

std::vector<TaskNode> DAGManager::getNewReadyTasks(const std::string& completedTaskId) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    std::vector<TaskNode> newReadyTasks;
    
    auto it = graph_.find(completedTaskId);
    if (it == graph_.end()) {
        return newReadyTasks;
    }
    
    // 检查所有后继任务
    for (const auto& successorId : it->second.successors) {
        auto& successor = graph_[successorId];
        
        // 减少入度
        successor.inDegree--;
        
        // 检查是否所有依赖都已完成
        bool allDepsCompleted = true;
        for (const auto& depId : successor.dependencies) {
            if (graph_[depId].status != TaskStatus::COMPLETED) {
                allDepsCompleted = false;
                break;
            }
        }
        
        // 如果所有依赖完成且入度为0，任务就绪
        if (successor.inDegree == 0 && allDepsCompleted && 
            successor.status == TaskStatus::PENDING) {
            newReadyTasks.push_back(successor);
        }
    }
    
    return newReadyTasks;
}

const TaskNode* DAGManager::getTask(const std::string& taskId) const {
    std::lock_guard<std::mutex> lock(mutex_);
    
    auto it = graph_.find(taskId);
    if (it != graph_.end()) {
        return &(it->second);
    }
    return nullptr;
}

bool DAGManager::hasCycle() const {
    std::map<std::string, bool> visited;
    std::map<std::string, bool> recStack;
    
    for (const auto& [taskId, task] : graph_) {
        if (!visited[taskId]) {
            if (hasCycleDFS(taskId, visited, recStack)) {
                return true;
            }
        }
    }
    
    return false;
}

bool DAGManager::hasCycleDFS(const std::string& taskId,
                              std::map<std::string, bool>& visited,
                              std::map<std::string, bool>& recStack) const {
    visited[taskId] = true;
    recStack[taskId] = true;
    
    auto it = graph_.find(taskId);
    if (it != graph_.end()) {
        for (const auto& successorId : it->second.successors) {
            if (!visited[successorId]) {
                if (hasCycleDFS(successorId, visited, recStack)) {
                    return true;
                }
            } else if (recStack[successorId]) {
                return true;  // 发现环路
            }
        }
    }
    
    recStack[taskId] = false;
    return false;
}

std::vector<std::string> DAGManager::topologicalSort() const {
    std::lock_guard<std::mutex> lock(mutex_);
    
    std::vector<std::string> result;
    std::map<std::string, int> inDegree;
    std::queue<std::string> zeroInDegree;
    
    // 初始化入度
    for (const auto& [taskId, task] : graph_) {
        inDegree[taskId] = task.inDegree;
        if (task.inDegree == 0) {
            zeroInDegree.push(taskId);
        }
    }
    
    // Kahn算法
    while (!zeroInDegree.empty()) {
        std::string taskId = zeroInDegree.front();
        zeroInDegree.pop();
        result.push_back(taskId);
        
        auto it = graph_.find(taskId);
        if (it != graph_.end()) {
            for (const auto& successorId : it->second.successors) {
                inDegree[successorId]--;
                if (inDegree[successorId] == 0) {
                    zeroInDegree.push(successorId);
                }
            }
        }
    }
    
    return result;
}

std::vector<std::string> DAGManager::findCriticalPath() const {
    // TODO: 实现关键路径算法（基于最长路径）
    // 1. 计算每个节点的最早开始时间（正向遍历）
    // 2. 计算每个节点的最晚开始时间（反向遍历）
    // 3. 松弛时间为0的节点在关键路径上
    
    return std::vector<std::string>();
}

std::vector<TaskNode> DAGManager::getJobTasks(const std::string& jobId) const {
    std::lock_guard<std::mutex> lock(mutex_);
    
    std::vector<TaskNode> tasks;
    auto it = jobTasks_.find(jobId);
    
    if (it != jobTasks_.end()) {
        for (const auto& taskId : it->second) {
            auto taskIt = graph_.find(taskId);
            if (taskIt != graph_.end()) {
                tasks.push_back(taskIt->second);
            }
        }
    }
    
    return tasks;
}

int DAGManager::getJobProgress(const std::string& jobId) const {
    std::lock_guard<std::mutex> lock(mutex_);
    
    auto it = jobTasks_.find(jobId);
    if (it == jobTasks_.end() || it->second.empty()) {
        return 0;
    }
    
    int totalTasks = it->second.size();
    int completedTasks = 0;
    
    for (const auto& taskId : it->second) {
        auto taskIt = graph_.find(taskId);
        if (taskIt != graph_.end() && 
            taskIt->second.status == TaskStatus::COMPLETED) {
            completedTasks++;
        }
    }
    
    return (completedTasks * 100) / totalTasks;
}

void DAGManager::removeJob(const std::string& jobId) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    auto it = jobTasks_.find(jobId);
    if (it != jobTasks_.end()) {
        for (const auto& taskId : it->second) {
            graph_.erase(taskId);
        }
        jobTasks_.erase(it);
    }
}

std::string DAGManager::createNetlistTask(const JobConfig& config) {
    std::string taskId = config.jobId + "_netlist";
    
    TaskNode task;
    task.taskId = taskId;
    task.jobId = config.jobId;
    task.type = TaskType::NETLIST;
    task.status = TaskStatus::PENDING;
    task.inDegree = 0;
    task.priority = 100;  // 高优先级
    task.createTime = std::chrono::system_clock::now().time_since_epoch().count();
    task.parameters["schematic"] = config.schematic;
    
    graph_[taskId] = task;
    jobTasks_[config.jobId].push_back(taskId);
    
    return taskId;
}

std::vector<std::string> DAGManager::createSimulationTasks(
    const std::string& netlistTaskId,
    const JobConfig& config) {
    
    std::vector<std::string> simTaskIds;
    int taskIndex = 0;
    
    // 为每个corner、temperature、voltage组合创建任务
    for (auto corner : config.corners) {
        for (auto temp : config.temperatures) {
            for (auto voltage : config.voltages) {
                for (auto analysis : config.analyses) {
                    std::string taskId = config.jobId + "_sim_" + std::to_string(taskIndex++);
                    
                    TaskNode task;
                    task.taskId = taskId;
                    task.jobId = config.jobId;
                    task.type = TaskType::SIMULATION;
                    task.status = TaskStatus::PENDING;
                    task.inDegree = 1;  // 依赖netlist任务
                    task.priority = 50;
                    task.createTime = std::chrono::system_clock::now().time_since_epoch().count();
                    
                    // 存储仿真条件
                    task.parameters["corner"] = toString(corner);
                    task.parameters["temperature"] = std::to_string(temp);
                    task.parameters["voltage"] = std::to_string(voltage);
                    task.parameters["analysis"] = toString(analysis);
                    task.parameters["netlist_task"] = netlistTaskId;
                    
                    graph_[taskId] = task;
                    jobTasks_[config.jobId].push_back(taskId);
                    simTaskIds.push_back(taskId);
                }
            }
        }
    }
    
    return simTaskIds;
}

} // namespace simulation
