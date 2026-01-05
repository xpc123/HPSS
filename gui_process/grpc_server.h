#ifndef GRPC_SERVER_H
#define GRPC_SERVER_H

#include <memory>
#include <string>
#include <grpcpp/grpcpp.h>
#include "simulation_control.grpc.pb.h"
#include "task_scheduler.h"
#include "dag_manager.h"

namespace simulation {

/**
 * @brief gRPC服务器 - 提供远程控制接口
 * 
 * 实现SimulationControl服务，允许通过gRPC：
 * - 提交任务
 * - 查询状态
 * - 获取结果
 * - 取消任务
 */
class GrpcServer final : public SimulationControl::Service {
public:
    GrpcServer(const std::string& serverAddress,
               std::shared_ptr<TaskScheduler> scheduler,
               std::shared_ptr<DAGManager> dagManager);
    
    ~GrpcServer();
    
    /**
     * @brief 启动服务器（阻塞）
     */
    void run();
    
    /**
     * @brief 关闭服务器
     */
    void shutdown();
    
    // ==================== gRPC Service Methods ====================
    
    grpc::Status SubmitJob(grpc::ServerContext* context,
                          const SubmitJobRequest* request,
                          SubmitJobResponse* response) override;
    
    grpc::Status CancelJob(grpc::ServerContext* context,
                          const CancelJobRequest* request,
                          CancelJobResponse* response) override;
    
    grpc::Status GetJobStatus(grpc::ServerContext* context,
                             const GetJobStatusRequest* request,
                             GetJobStatusResponse* response) override;
    
    grpc::Status GetJobResults(grpc::ServerContext* context,
                              const GetJobResultsRequest* request,
                              GetJobResultsResponse* response) override;
    
    grpc::Status ListJobs(grpc::ServerContext* context,
                         const ListJobsRequest* request,
                         ListJobsResponse* response) override;
    
    grpc::Status GetSystemStatus(grpc::ServerContext* context,
                                const GetSystemStatusRequest* request,
                                GetSystemStatusResponse* response) override;

private:
    std::string serverAddress_;
    std::shared_ptr<TaskScheduler> scheduler_;
    std::shared_ptr<DAGManager> dagManager_;
    std::unique_ptr<grpc::Server> server_;
};

} // namespace simulation

#endif // GRPC_SERVER_H
