#ifndef SIMULATION_WORKER_H
#define SIMULATION_WORKER_H

#include <memory>
#include <atomic>
#include "../common/message_queue.h"
#include "../common/database.h"
#include "simulator.h"

namespace simulation {

/**
 * @brief Simulation Worker进程
 * 
 * 职责：
 * 1. 从Simulation Queue消费任务
 * 2. 调用SPICE仿真器执行仿真
 * 3. 解析仿真结果，提取性能指标
 * 4. 存储结果到数据库
 * 5. 更新任务状态
 */
class SimulationWorker {
public:
    /**
     * @brief 构造函数
     * @param simQueue Simulation消息队列
     * @param db 数据库客户端
     */
    SimulationWorker(std::shared_ptr<MessageQueue> simQueue,
                     std::shared_ptr<DatabaseClient> db);
    
    ~SimulationWorker();
    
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
    std::shared_ptr<MessageQueue> simQueue_;
    std::shared_ptr<DatabaseClient> db_;
    
    std::unique_ptr<Simulator> simulator_;
    
    std::atomic<bool> running_;
    
    /**
     * @brief 处理单个Simulation任务
     * @param task Simulation任务
     * @return 成功返回true
     */
    bool processTask(const SimulationTask& task);
    
    /**
     * @brief 解析仿真输出，提取性能指标
     * @param outputFile 仿真输出文件
     * @param analysisType 分析类型
     * @return 性能指标map
     */
    std::map<std::string, double> parseResults(const std::string& outputFile,
                                                AnalysisType analysisType);
    
    /**
     * @brief 处理任务失败
     */
    void handleTaskFailure(const SimulationTask& task, const std::string& error);
};

} // namespace simulation

#endif // SIMULATION_WORKER_H
