#ifndef NETLIST_WORKER_H
#define NETLIST_WORKER_H

#include <memory>
#include <atomic>
#include "../common/message_queue.h"
#include "../common/database.h"
#include "netlist_generator.h"

namespace simulation {

/**
 * @brief Netlist Worker进程
 * 
 * 职责：
 * 1. 从Netlist Queue消费任务
 * 2. 调用Netlist生成器处理原理图
 * 3. 生成电路网表文件
 * 4. 创建Simulation任务并推送到Simulation Queue
 * 5. 更新数据库状态
 */
class NetlistWorker {
public:
    /**
     * @brief 构造函数
     * @param netlistQueue Netlist消息队列
     * @param simQueue Simulation消息队列
     * @param db 数据库客户端
     */
    NetlistWorker(std::shared_ptr<MessageQueue> netlistQueue,
                  std::shared_ptr<MessageQueue> simQueue,
                  std::shared_ptr<DatabaseClient> db);
    
    ~NetlistWorker();
    
    /**
     * @brief 启动Worker
     */
    void start();
    
    /**
     * @brief 停止Worker
     */
    void stop();
    
    /**
     * @brief 运行主循环
     */
    void run();

private:
    std::shared_ptr<MessageQueue> netlistQueue_;
    std::shared_ptr<MessageQueue> simQueue_;
    std::shared_ptr<DatabaseClient> db_;
    
    std::unique_ptr<NetlistGenerator> generator_;
    
    std::atomic<bool> running_;
    
    /**
     * @brief 处理单个Netlist任务
     * @param task Netlist任务
     * @return 成功返回true
     */
    bool processTask(const NetlistTask& task);
    
    /**
     * @brief 创建并派发Simulation任务
     * @param netlistTask 完成的Netlist任务
     */
    void dispatchSimulationTasks(const NetlistTask& netlistTask);
    
    /**
     * @brief 处理任务失败
     */
    void handleTaskFailure(const NetlistTask& task, const std::string& error);
};

} // namespace simulation

#endif // NETLIST_WORKER_H
