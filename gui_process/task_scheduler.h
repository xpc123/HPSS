#ifndef TASK_SCHEDULER_H
#define TASK_SCHEDULER_H

#include <memory>
#include <thread>
#include <atomic>
#include "dag_manager.h"
#include "../common/message_queue.h"
#include "../common/database.h"

namespace simulation {

/**
 * @brief 任务调度器 - 负责扫描就绪任务并派发到消息队列
 * 
 * 核心职责：
 * 1. 定期扫描DAG，找到所有就绪任务（依赖已满足）
 * 2. 根据任务类型派发到相应的消息队列（Netlist/Simulation）
 * 3. 轮询数据库，同步Worker的任务完成状态
 * 4. 触发后续依赖任务的调度
 * 5. 优先级管理和资源感知调度
 */
class TaskScheduler {
public:
    /**
     * @brief 构造函数
     * @param dagManager DAG管理器引用
     * @param netlistQueue Netlist消息队列
     * @param simQueue Simulation消息队列
     * @param db 数据库客户端
     */
    TaskScheduler(std::shared_ptr<DAGManager> dagManager,
                  std::shared_ptr<MessageQueue> netlistQueue,
                  std::shared_ptr<MessageQueue> simQueue,
                  std::shared_ptr<DatabaseClient> db);
    
    ~TaskScheduler();
    
    /**
     * @brief 启动调度器
     */
    void start();
    
    /**
     * @brief 停止调度器
     */
    void stop();
    
    /**
     * @brief 提交新Job
     * @param config Job配置
     * @return 成功返回true
     */
    bool submitJob(const JobConfig& config);
    
    /**
     * @brief 取消Job
     * @param jobId Job ID
     */
    void cancelJob(const std::string& jobId);
    
    /**
     * @brief 暂停Netlist任务派发（用于反压控制）
     */
    void pauseNetlistDispatch();
    
    /**
     * @brief 恢复Netlist任务派发
     */
    void resumeNetlistDispatch();
    
    /**
     * @brief 设置调度间隔
     * @param intervalMs 间隔（毫秒）
     */
    void setScheduleInterval(int intervalMs);
    
    /**
     * @brief 获取数据库客户端（供gRPC服务使用）
     */
    std::shared_ptr<DatabaseClient> getDatabase() const { return db_; }

private:
    // DAG管理器
    std::shared_ptr<DAGManager> dagManager_;
    
    // 消息队列
    std::shared_ptr<MessageQueue> netlistQueue_;
    std::shared_ptr<MessageQueue> simQueue_;
    
    // 数据库客户端
    std::shared_ptr<DatabaseClient> db_;
    
    // 调度线程
    std::unique_ptr<std::thread> scheduleThread_;
    std::unique_ptr<std::thread> statusSyncThread_;
    
    // 控制标志
    std::atomic<bool> running_;
    std::atomic<bool> netlistDispatchPaused_;
    
    // 配置
    int scheduleIntervalMs_;  // 调度间隔（毫秒）
    int statusSyncIntervalMs_; // 状态同步间隔（毫秒）
    
    /**
     * @brief 调度循环 - 扫描并派发就绪任务
     */
    void scheduleLoop();
    
    /**
     * @brief 状态同步循环 - 从数据库同步任务状态
     */
    void statusSyncLoop();
    
    /**
     * @brief 派发任务到消息队列
     * @param task 任务节点
     */
    void dispatchTask(const TaskNode& task);
    
    /**
     * @brief 派发Netlist任务
     */
    void dispatchNetlistTask(const TaskNode& task);
    
    /**
     * @brief 派发Simulation任务
     */
    void dispatchSimulationTask(const TaskNode& task);
    
    /**
     * @brief 检查并处理任务完成事件
     */
    void checkCompletedTasks();
    
    /**
     * @brief 处理任务完成
     * @param taskId 完成的任务ID
     */
    void handleTaskCompletion(const std::string& taskId);
    
    /**
     * @brief 计算任务优先级
     * @param task 任务节点
     * @return 优先级值（越大越优先）
     */
    int calculatePriority(const TaskNode& task);
    
    /**
     * @brief 检查队列深度，实现反压控制
     */
    void checkQueueBackpressure();
};

} // namespace simulation

#endif // TASK_SCHEDULER_H
