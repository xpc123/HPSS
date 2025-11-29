#ifndef MESSAGE_QUEUE_H
#define MESSAGE_QUEUE_H

#include <string>
#include <memory>

namespace simulation {

/**
 * @brief 消息队列客户端 - 使用ZeroMQ实现
 * 
 * 提供统一的消息队列接口，支持：
 * - 任务推送（put）- 使用PUSH socket
 * - 任务获取（reserve）- 使用PULL socket
 * - 任务删除（delete）
 * - 任务释放（release，用于重试）
 * - 优先级管理（简化版，按接收顺序处理）
 */
class MessageQueue {
public:
    /**
     * @brief 构造函数
     * @param endpoint ZeroMQ端点地址 (如 "tcp://localhost:5555")
     * @param queueName 队列名称（用于标识）
     */
    MessageQueue(const std::string& endpoint, const std::string& queueName);
    
    ~MessageQueue();
    
    /**
     * @brief 连接到Beanstalkd服务器
     * @return 成功返回true
     */
    bool connect();
    
    /**
     * @brief 断开连接
     */
    void disconnect();
    
    /**
     * @brief 推送任务到队列
     * @param data 任务数据（通常是序列化的JSON）
     * @param priority 优先级（0-4294967295，数值越小优先级越高）
     * @param delay 延迟时间（秒）
     * @param ttr Time To Run - 任务超时时间（秒）
     * @return 任务ID，失败返回-1
     */
    int64_t put(const std::string& data, 
                int priority = 1024,
                int delay = 0,
                int ttr = 3600);
    
    /**
     * @brief 从队列获取任务（阻塞）
     * @param timeout 超时时间（秒），0表示无限等待
     * @return 任务数据，失败返回空字符串
     */
    std::string reserve(int timeout = 0);
    
    /**
     * @brief 获取最近一次reserve的任务ID
     */
    int64_t getLastJobId() const;
    
    /**
     * @brief 删除任务（成功完成后调用）
     * @param jobId 任务ID
     * @return 成功返回true
     */
    bool deleteJob(int64_t jobId);
    
    /**
     * @brief 释放任务（失败后重新入队）
     * @param jobId 任务ID
     * @param priority 新优先级
     * @param delay 延迟时间（秒）
     * @return 成功返回true
     */
    bool release(int64_t jobId, int priority = 1024, int delay = 60);
    
    /**
     * @brief 将任务放入埋葬区（多次失败后）
     * @param jobId 任务ID
     * @return 成功返回true
     */
    bool bury(int64_t jobId);
    
    /**
     * @brief 获取队列统计信息
     */
    struct Stats {
        size_t currentJobs;
        size_t readyJobs;
        size_t reservedJobs;
        size_t delayedJobs;
        size_t buriedJobs;
    };
    
    Stats getStats() const;
    
    /**
     * @brief 获取队列中任务数量
     */
    size_t size() const;

private:
    class Impl;
    std::unique_ptr<Impl> impl_;
    
    std::string host_;
    int port_;
    std::string tubeName_;
    int64_t lastJobId_;
};

} // namespace simulation

#endif // MESSAGE_QUEUE_H
