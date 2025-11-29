#ifndef DATABASE_H
#define DATABASE_H

#include <string>
#include <vector>
#include <map>
#include "task_types.h"

namespace simulation {

/**
 * @brief 数据库客户端 - 封装数据库操作
 * 
 * 提供仿真系统所需的所有数据库操作：
 * - Job管理（创建、查询、更新状态）
 * - Task管理（创建、查询、更新状态）
 * - 结果存储和查询
 * - 性能指标记录
 */
class DatabaseClient {
public:
    /**
     * @brief 构造函数
     * @param host 数据库服务器地址
     * @param port 端口
     * @param dbName 数据库名
     * @param user 用户名
     * @param password 密码
     */
    DatabaseClient(const std::string& host,
                   int port,
                   const std::string& dbName,
                   const std::string& user,
                   const std::string& password);
    
    ~DatabaseClient();
    
    /**
     * @brief 连接数据库
     */
    bool connect();
    
    /**
     * @brief 断开连接
     */
    void disconnect();
    
    // ==================== Job操作 ====================
    
    /**
     * @brief 创建Job记录
     */
    bool createJob(const JobConfig& config);
    
    /**
     * @brief 更新Job状态
     */
    bool updateJobStatus(const std::string& jobId, const std::string& status);
    
    /**
     * @brief 获取Job信息
     */
    struct JobInfo {
        std::string jobId;
        std::string jobName;
        std::string userId;
        std::string status;
        int64_t submitTime;
        int64_t startTime;
        int64_t endTime;
    };
    
    JobInfo getJob(const std::string& jobId);
    
    /**
     * @brief 获取用户的Job列表
     */
    std::vector<JobInfo> listJobs(const std::string& userId, 
                                   const std::string& status = "",
                                   int limit = 100,
                                   int offset = 0);
    
    // ==================== Task操作 ====================
    
    /**
     * @brief 创建Task记录
     */
    bool createTask(const TaskNode& task);
    
    /**
     * @brief 更新Task状态
     */
    bool updateTaskStatus(const std::string& taskId, TaskStatus status);
    
    /**
     * @brief 批量更新Task状态
     */
    bool updateTaskStatusBatch(const std::vector<std::string>& taskIds, TaskStatus status);
    
    /**
     * @brief 获取Task信息
     */
    TaskNode getTask(const std::string& taskId);
    
    /**
     * @brief 获取Job的所有Task
     */
    std::vector<TaskNode> getJobTasks(const std::string& jobId);
    
    /**
     * @brief 查询最近完成的Task
     * @param since 时间戳（秒）
     * @return Task ID列表
     */
    std::vector<std::string> getRecentlyCompletedTasks(int64_t since = 0);
    
    /**
     * @brief 查询运行中的Task
     */
    std::vector<std::string> getRunningTasks();
    
    // ==================== 结果操作 ====================
    
    /**
     * @brief 保存仿真结果
     */
    bool saveSimulationResult(const SimulationResult& result);
    
    /**
     * @brief 批量保存结果指标
     */
    bool saveMetrics(const std::string& taskId,
                     const std::map<std::string, double>& metrics);
    
    /**
     * @brief 获取仿真结果
     */
    SimulationResult getSimulationResult(const std::string& taskId);
    
    /**
     * @brief 获取Job的所有结果
     */
    std::vector<SimulationResult> getJobResults(const std::string& jobId);
    
    // ==================== 性能指标 ====================
    
    /**
     * @brief 记录性能指标
     */
    struct PerformanceMetrics {
        std::string jobId;
        int totalTasks;
        int completedTasks;
        int failedTasks;
        double avgTaskTime;
        double maxTaskTime;
        double criticalPathTime;
        double resourceUtilization;
    };
    
    bool savePerformanceMetrics(const PerformanceMetrics& metrics);
    
    /**
     * @brief 获取性能指标
     */
    PerformanceMetrics getPerformanceMetrics(const std::string& jobId);

private:
    class Impl;
    std::unique_ptr<Impl> impl_;
    
    std::string host_;
    int port_;
    std::string dbName_;
    std::string user_;
    std::string password_;
};

} // namespace simulation

#endif // DATABASE_H
