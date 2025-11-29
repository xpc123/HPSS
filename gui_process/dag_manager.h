#ifndef DAG_MANAGER_H
#define DAG_MANAGER_H

#include <map>
#include <vector>
#include <string>
#include <mutex>
#include <memory>
#include "../common/task_types.h"

namespace simulation {

/**
 * @brief DAG管理器 - 负责构建和维护任务依赖图
 * 
 * 核心职责：
 * 1. 根据Job配置构建完整的任务DAG
 * 2. 维护任务依赖关系（前驱、后继、入度）
 * 3. 检测循环依赖，确保DAG无环
 * 4. 更新任务状态，触发依赖检查
 * 5. 计算关键路径，优化调度
 */
class DAGManager {
public:
    DAGManager();
    ~DAGManager();
    
    /**
     * @brief 从Job配置构建DAG
     * @param config Job配置
     * @return 成功返回true
     */
    bool buildDAG(const JobConfig& config);
    
    /**
     * @brief 添加任务节点到DAG
     * @param task 任务节点
     * @return 成功返回true，如果会形成环则返回false
     */
    bool addTask(const TaskNode& task);
    
    /**
     * @brief 添加任务依赖关系（边）
     * @param fromTaskId 前驱任务ID
     * @param toTaskId 后继任务ID
     * @return 成功返回true
     */
    bool addDependency(const std::string& fromTaskId, const std::string& toTaskId);
    
    /**
     * @brief 更新任务状态
     * @param taskId 任务ID
     * @param status 新状态
     */
    void updateTaskStatus(const std::string& taskId, TaskStatus status);
    
    /**
     * @brief 获取所有就绪任务（依赖已满足，入度为0）
     * @return 就绪任务列表
     */
    std::vector<TaskNode> getReadyTasks();
    
    /**
     * @brief 获取某个任务完成后新就绪的任务
     * @param completedTaskId 已完成任务ID
     * @return 新就绪任务列表
     */
    std::vector<TaskNode> getNewReadyTasks(const std::string& completedTaskId);
    
    /**
     * @brief 获取任务信息
     * @param taskId 任务ID
     * @return 任务节点指针，不存在返回nullptr
     */
    const TaskNode* getTask(const std::string& taskId) const;
    
    /**
     * @brief 检查DAG是否包含环路
     * @return 有环返回true
     */
    bool hasCycle() const;
    
    /**
     * @brief 拓扑排序
     * @return 拓扑排序后的任务ID列表
     */
    std::vector<std::string> topologicalSort() const;
    
    /**
     * @brief 计算关键路径
     * @return 关键路径上的任务ID列表
     */
    std::vector<std::string> findCriticalPath() const;
    
    /**
     * @brief 获取Job的所有任务
     * @param jobId Job ID
     * @return 任务列表
     */
    std::vector<TaskNode> getJobTasks(const std::string& jobId) const;
    
    /**
     * @brief 获取Job完成进度
     * @param jobId Job ID
     * @return 进度百分比 (0-100)
     */
    int getJobProgress(const std::string& jobId) const;
    
    /**
     * @brief 清除Job的所有任务
     * @param jobId Job ID
     */
    void removeJob(const std::string& jobId);

private:
    // DAG存储：taskId -> TaskNode
    std::map<std::string, TaskNode> graph_;
    
    // Job到任务的映射：jobId -> [taskIds]
    std::map<std::string, std::vector<std::string>> jobTasks_;
    
    // 并发控制
    mutable std::mutex mutex_;
    
    /**
     * @brief DFS检测环路
     * @param taskId 当前节点
     * @param visited 已访问节点集合
     * @param recStack 递归栈
     * @return 有环返回true
     */
    bool hasCycleDFS(const std::string& taskId, 
                     std::map<std::string, bool>& visited,
                     std::map<std::string, bool>& recStack) const;
    
    /**
     * @brief 更新入度计数
     * @param taskId 任务ID
     */
    void updateInDegree(const std::string& taskId);
    
    /**
     * @brief 根据Job配置创建Netlist任务
     */
    std::string createNetlistTask(const JobConfig& config);
    
    /**
     * @brief 根据Netlist任务和Corner创建Simulation任务
     */
    std::vector<std::string> createSimulationTasks(
        const std::string& netlistTaskId,
        const JobConfig& config);
    
    /**
     * @brief 计算任务的最早开始时间（用于关键路径分析）
     */
    int64_t calculateEarliestStartTime(const std::string& taskId) const;
};

} // namespace simulation

#endif // DAG_MANAGER_H
