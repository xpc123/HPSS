#include <iostream>
#include <memory>
#include <signal.h>
#include <thread>
#include <chrono>
#include "dag_manager.h"
#include "task_scheduler.h"
#include "grpc_server.h"
#include "../common/message_queue.h"
#include "../common/database.h"
#include "../common/logger.h"

using namespace simulation;

// 全局变量用于信号处理
std::shared_ptr<TaskScheduler> g_scheduler;
std::shared_ptr<GrpcServer> g_grpcServer;

void signalHandler(int signum) {
    LOG_INFO("Received signal " << signum << ", shutting down...");
    if (g_grpcServer) {
        g_grpcServer->shutdown();
    }
    if (g_scheduler) {
        g_scheduler->stop();
    }
    exit(signum);
}

int main(int argc, char** argv) {
    // 设置日志级别
    Logger::instance().setLevel(LogLevel::INFO);
    
    LOG_INFO("========================================");
    LOG_INFO("  High-Performance Simulation System");
    LOG_INFO("  GUI Process (Scheduler)");
    LOG_INFO("========================================");
    
    // 配置参数（GUI作为生产者，绑定PUSH端口）
    std::string netlistQueueEndpoint = "tcp://*:5555";  // bind PUSH
    std::string simQueueEndpoint = "tcp://*:5556";      // bind PUSH
    std::string dbPath = "/tmp/simulation.db";
    std::string grpcAddress = "0.0.0.0:50051";
    
    if (argc > 1) netlistQueueEndpoint = argv[1];
    if (argc > 2) simQueueEndpoint = argv[2];
    if (argc > 3) dbPath = argv[3];
    if (argc > 4) grpcAddress = argv[4];
    
    LOG_INFO("Netlist Queue: " << netlistQueueEndpoint);
    LOG_INFO("Simulation Queue: " << simQueueEndpoint);
    LOG_INFO("Database: " << dbPath);
    LOG_INFO("gRPC Server: " << grpcAddress);
    
    signal(SIGINT, signalHandler);
    signal(SIGTERM, signalHandler);
    
    try {
        // 1. 创建消息队列（作为 Producer/PUSH 端）
        LOG_INFO("Initializing message queues...");
        auto netlistQueue = std::make_shared<MessageQueue>(
            netlistQueueEndpoint, "netlist");
        auto simQueue = std::make_shared<MessageQueue>(
            simQueueEndpoint, "simulation");
        
        if (!netlistQueue->connect() || !simQueue->connect()) {
            LOG_ERROR("Failed to initialize message queues");
            return 1;
        }
        
        // 2. 连接数据库（SQLite本地文件）
        LOG_INFO("Connecting to database...");
        auto db = std::make_shared<DatabaseClient>(dbPath, 0, "", "", "");
        if (!db->connect()) {
            LOG_ERROR("Failed to connect to database");
            return 1;
        }
        
        // 3. 创建 DAG Manager
        LOG_INFO("Initializing DAG Manager...");
        auto dagManager = std::make_shared<DAGManager>();
        
        // 4. 创建 Task Scheduler
        LOG_INFO("Initializing Task Scheduler...");
        g_scheduler = std::make_shared<TaskScheduler>(
            dagManager, netlistQueue, simQueue, db);
        
        LOG_INFO("System initialized successfully. Ready to accept jobs.");
        
        // 5. 启动调度器
        g_scheduler->start();
        
        // 6. 启动 gRPC 服务器（在单独线程中）
        LOG_INFO("Starting gRPC server...");
        g_grpcServer = std::make_shared<GrpcServer>(grpcAddress, g_scheduler, dagManager);
        
        std::thread grpcThread([&]() {
            g_grpcServer->run();
        });
        
        LOG_INFO("");
        LOG_INFO("========================================");
        LOG_INFO("  System Running");
        LOG_INFO("========================================");
        LOG_INFO("gRPC: " << grpcAddress);
        LOG_INFO("Use sim_cli to submit jobs");
        LOG_INFO("Press Ctrl+C to stop");
        LOG_INFO("========================================");
        LOG_INFO("");
        
        // 7. 主循环 - 保持运行
        while (true) {
            std::this_thread::sleep_for(std::chrono::seconds(1));
        }
        
    } catch (const std::exception& e) {
        LOG_ERROR("Fatal error: " << e.what());
        return 1;
    }
    
    LOG_INFO("GUI Process exiting...");
    return 0;
}
