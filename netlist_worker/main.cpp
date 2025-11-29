#include <iostream>
#include <memory>
#include <signal.h>
#include "worker.h"
#include "../common/message_queue.h"
#include "../common/database.h"
#include "../common/logger.h"

using namespace simulation;

std::shared_ptr<NetlistWorker> g_worker;

void signalHandler(int signum) {
    LOG_INFO("Received signal " << signum << ", shutting down...");
    if (g_worker) {
        g_worker->stop();
    }
}

int main(int argc, char** argv) {
    // 设置日志级别
    Logger::instance().setLevel(LogLevel::INFO);
    
    LOG_INFO("=== Netlist Worker Process Starting ===");
    
    // 配置参数
    std::string netlistQueueEndpoint = "tcp://localhost:5555";
    std::string simQueueEndpoint = "tcp://localhost:5556";
    std::string dbPath = "/tmp/simulation.db";
    
    if (argc > 1) netlistQueueEndpoint = argv[1];
    if (argc > 2) simQueueEndpoint = argv[2];
    if (argc > 3) dbPath = argv[3];
    
    LOG_INFO("Netlist Queue: " << netlistQueueEndpoint);
    LOG_INFO("Simulation Queue: " << simQueueEndpoint);
    LOG_INFO("Database: " << dbPath);
    
    signal(SIGINT, signalHandler);
    signal(SIGTERM, signalHandler);
    
    try {
        // 连接消息队列
        auto netlistQueue = std::make_shared<MessageQueue>(
            netlistQueueEndpoint, "netlist");
        auto simQueue = std::make_shared<MessageQueue>(
            simQueueEndpoint, "simulation");
        
        if (!netlistQueue->connect()) {
            LOG_ERROR("Failed to connect to netlist queue");
            return 1;
        }
        if (!simQueue->connect()) {
            LOG_ERROR("Failed to connect to simulation queue");
            return 1;
        }
        
        // 连接数据库
        auto db = std::make_shared<DatabaseClient>(dbPath, 0, "", "", "");
        if (!db->connect()) {
            LOG_ERROR("Failed to connect to database");
            return 1;
        }
        
        // 创建Worker
        g_worker = std::make_shared<NetlistWorker>(
            netlistQueue, simQueue, db);
        
        LOG_INFO("Ready to process tasks...");
        
        g_worker->start();
        g_worker->run();  // 阻塞运行
        
        LOG_INFO("=== Netlist Worker Process Exiting ===");
        return 0;
        
    } catch (const std::exception& e) {
        LOG_ERROR("Fatal error: " << e.what());
        return 1;
    }
}
