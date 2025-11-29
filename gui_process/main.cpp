#include <iostream>
#include <memory>
#include <signal.h>
#include <thread>
#include <chrono>
#include "dag_manager.h"
#include "task_scheduler.h"
#include "../common/message_queue.h"
#include "../common/database.h"
#include "../common/logger.h"

using namespace simulation;

// 全局变量用于信号处理
std::shared_ptr<TaskScheduler> g_scheduler;

void signalHandler(int signum) {
    LOG_INFO("Received signal " << signum << ", shutting down...");
    if (g_scheduler) {
        g_scheduler->stop();
    }
}

int main(int argc, char** argv) {
    // 设置日志级别
    Logger::instance().setLevel(LogLevel::INFO);
    
    LOG_INFO("========================================");
    LOG_INFO("  High-Performance Simulation System");
    LOG_INFO("  GUI Process (Scheduler)");
    LOG_INFO("========================================");
    
    // 配置参数
    std::string netlistQueueEndpoint = "tcp://*:5555";  // bind
    std::string simQueueEndpoint = "tcp://*:5556";      // bind
    std::string dbPath = "/tmp/simulation.db";
    
    if (argc > 1) netlistQueueEndpoint = argv[1];
    if (argc > 2) simQueueEndpoint = argv[2];
    if (argc > 3) dbPath = argv[3];
    
    LOG_INFO("Netlist Queue: " << netlistQueueEndpoint);
    LOG_INFO("Simulation Queue: " << simQueueEndpoint);
    LOG_INFO("Database: " << dbPath);
    
    signal(SIGINT, signalHandler);
    signal(SIGTERM, signalHandler);

// 全局对象，用于信号处理
std::shared_ptr<TaskScheduler> g_scheduler;
std::shared_ptr<GrpcServer> g_grpcServer;

void signalHandler(int signum) {
    std::cout << "\nReceived signal " << signum << ", shutting down..." << std::endl;
    
    if (g_grpcServer) {
        g_grpcServer->shutdown();
    }
    
    if (g_scheduler) {
        g_scheduler->stop();
    }
    
    exit(signum);
}

int main(int argc, char** argv) {
    std::cout << "========================================" << std::endl;
    std::cout << "  GUI Process - DAG Scheduler" << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << std::endl;
    
    // 注册信号处理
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
            LOG_ERROR("Failed to connect to message queues");
            return 1;
        }
        
        // 2. 连接数据库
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
        
        LOG_INFO("System initialized successfully!");
        LOG_INFO("");
        LOG_INFO("Ready to accept jobs...");
        LOG_INFO("You can submit jobs by:");
        LOG_INFO("  1. Insert into database directly");
        LOG_INFO("  2. Use command line client (if implemented)");
        LOG_INFO("");
        
        // 5. 启动调度器
        g_scheduler->start();
        
        // 6. 测试：创建一个示例 Job（可选）
        if (argc > 4 && std::string(argv[4]) == "--test") {
            LOG_INFO("Creating test job...");
            
            JobConfig testJob;
            testJob.jobId = "test_job_001";
            testJob.jobName = "Test Amplifier Simulation";
            testJob.userId = "test_user";
            testJob.schematic = "/tmp/test_amp.sch";
            testJob.corners = {ProcessCorner::TT, ProcessCorner::SS};
            testJob.temperatures = {27.0, 85.0};
            testJob.voltages = {1.8};
            testJob.analyses = {AnalysisType::DC_SWEEP, AnalysisType::AC_ANALYSIS};
            
            if (g_scheduler->submitJob(testJob)) {
                LOG_INFO("Test job submitted successfully!");
            } else {
                LOG_ERROR("Failed to submit test job");
            }
        }
        
        // 7. 主循环 - 保持运行
        LOG_INFO("Entering main loop (Press Ctrl+C to exit)...");
        while (true) {
            std::this_thread::sleep_for(std::chrono::seconds(1));
            // 可以在这里添加状态监控、心跳等
        }
        
    } catch (const std::exception& e) {
        LOG_ERROR("Fatal error: " << e.what());
        return 1;
    }
    
    LOG_INFO("GUI Process exiting...");
    return 0;
}
    try {
        // 1. 创建消息队列客户端
        std::cout << "Connecting to message queues..." << std::endl;
        auto netlistQueue = std::make_shared<MessageQueue>(
            mqHost, mqPort, "netlist_queue");
        auto simQueue = std::make_shared<MessageQueue>(
            mqHost, mqPort, "simulation_queue");
        
        if (!netlistQueue->connect() || !simQueue->connect()) {
            std::cerr << "Failed to connect to message queue" << std::endl;
            return 1;
        }
        std::cout << "  Connected to Beanstalkd at " << mqHost << ":" << mqPort << std::endl;
        
        // 2. 创建数据库客户端
        std::cout << "Connecting to database..." << std::endl;
        auto db = std::make_shared<DatabaseClient>(
            dbHost, dbPort, dbName, dbUser, dbPass);
        
        if (!db->connect()) {
            std::cerr << "Failed to connect to database" << std::endl;
            return 1;
        }
        std::cout << "  Connected to database '" << dbName << "'" << std::endl;
        
        // 3. 创建DAG管理器
        std::cout << "Initializing DAG Manager..." << std::endl;
        auto dagManager = std::make_shared<DAGManager>();
        std::cout << "  DAG Manager initialized" << std::endl;
        
        // 4. 创建任务调度器
        std::cout << "Starting Task Scheduler..." << std::endl;
        g_scheduler = std::make_shared<TaskScheduler>(
            dagManager, netlistQueue, simQueue, db);
        g_scheduler->start();
        std::cout << "  Task Scheduler started" << std::endl;
        
        // 5. 启动gRPC服务器
        std::cout << "Starting gRPC Server..." << std::endl;
        g_grpcServer = std::make_shared<GrpcServer>(
            "0.0.0.0:50051", g_scheduler, dagManager);
        
        std::cout << std::endl;
        std::cout << "========================================" << std::endl;
        std::cout << "  GUI Process Running" << std::endl;
        std::cout << "========================================" << std::endl;
        std::cout << "gRPC Server listening on: 0.0.0.0:50051" << std::endl;
        std::cout << "Message Queue: " << mqHost << ":" << mqPort << std::endl;
        std::cout << "Database: " << dbHost << "/" << dbName << std::endl;
        std::cout << std::endl;
        std::cout << "Press Ctrl+C to stop..." << std::endl;
        std::cout << std::endl;
        
        // 6. 运行gRPC服务器（阻塞）
        g_grpcServer->run();
        
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }
    
    return 0;
}
