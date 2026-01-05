#include "grpc_server.h"
#include "../common/logger.h"
#include "../common/task_types.h"
#include <grpcpp/server_builder.h>

namespace simulation {

GrpcServer::GrpcServer(const std::string& serverAddress,
                       std::shared_ptr<TaskScheduler> scheduler,
                       std::shared_ptr<DAGManager> dagManager)
    : serverAddress_(serverAddress),
      scheduler_(scheduler),
      dagManager_(dagManager) {
}

GrpcServer::~GrpcServer() {
    shutdown();
}

void GrpcServer::run() {
    grpc::ServerBuilder builder;
    builder.AddListeningPort(serverAddress_, grpc::InsecureServerCredentials());
    builder.RegisterService(this);
    
    server_ = builder.BuildAndStart();
    LOG_INFO("gRPC Server listening on " << serverAddress_);
    
    if (server_) {
        server_->Wait();
    }
}

void GrpcServer::shutdown() {
    if (server_) {
        LOG_INFO("Shutting down gRPC server...");
        server_->Shutdown();
        server_.reset();
    }
}

grpc::Status GrpcServer::SubmitJob(grpc::ServerContext* context,
                                   const SubmitJobRequest* request,
                                   SubmitJobResponse* response) {
    LOG_INFO("Received SubmitJob request: " << request->job_name());
    
    try {
        // 构建JobConfig
        JobConfig config;
        config.jobId = "job_" + std::to_string(std::time(nullptr));
        config.jobName = request->job_name();
        config.userId = request->user_id();
        config.schematic = request->schematic();
        
        // 解析corners
        for (const auto& corner : request->corners()) {
            config.corners.push_back(parseProcessCorner(corner));
        }
        
        // 温度和电压
        for (double temp : request->temperatures()) {
            config.temperatures.push_back(temp);
        }
        for (double volt : request->voltages()) {
            config.voltages.push_back(volt);
        }
        
        // 解析分析类型
        for (const auto& analysis : request->analyses()) {
            config.analyses.push_back(parseAnalysisType(analysis));
        }
        
        // 提交任务
        bool success = scheduler_->submitJob(config);
        
        response->set_success(success);
        response->set_job_id(config.jobId);
        response->set_message(success ? "Job submitted successfully" : "Failed to submit job");
        
        return grpc::Status::OK;
        
    } catch (const std::exception& e) {
        LOG_ERROR("Error submitting job: " << e.what());
        response->set_success(false);
        response->set_message(std::string("Error: ") + e.what());
        return grpc::Status::OK;
    }
}

grpc::Status GrpcServer::CancelJob(grpc::ServerContext* context,
                                   const CancelJobRequest* request,
                                   CancelJobResponse* response) {
    LOG_INFO("Received CancelJob request: " << request->job_id());
    
    try {
        scheduler_->cancelJob(request->job_id());
        response->set_success(true);
        response->set_message("Job cancelled successfully");
        return grpc::Status::OK;
        
    } catch (const std::exception& e) {
        LOG_ERROR("Error cancelling job: " << e.what());
        response->set_success(false);
        response->set_message(std::string("Error: ") + e.what());
        return grpc::Status::OK;
    }
}

grpc::Status GrpcServer::GetJobStatus(grpc::ServerContext* context,
                                      const GetJobStatusRequest* request,
                                      GetJobStatusResponse* response) {
    try {
        auto db = scheduler_->getDatabase();
        auto jobInfo = db->getJob(request->job_id());
        auto tasks = db->getJobTasks(request->job_id());
        
        response->set_success(true);
        response->set_job_id(jobInfo.jobId);
        response->set_job_name(jobInfo.jobName);
        response->set_status(jobInfo.status);
        response->set_submit_time(jobInfo.submitTime);
        response->set_start_time(jobInfo.startTime);
        response->set_end_time(jobInfo.endTime);
        
        int completed = 0, failed = 0;
        for (const auto& task : tasks) {
            if (task.status == TaskStatus::COMPLETED) completed++;
            if (task.status == TaskStatus::FAILED) failed++;
        }
        
        response->set_total_tasks(tasks.size());
        response->set_completed_tasks(completed);
        response->set_failed_tasks(failed);
        response->set_progress(tasks.empty() ? 0.0 : (double)completed / tasks.size());
        
        return grpc::Status::OK;
        
    } catch (const std::exception& e) {
        LOG_ERROR("Error getting job status: " << e.what());
        response->set_success(false);
        return grpc::Status::OK;
    }
}

grpc::Status GrpcServer::GetJobResults(grpc::ServerContext* context,
                                       const GetJobResultsRequest* request,
                                       GetJobResultsResponse* response) {
    try {
        auto db = scheduler_->getDatabase();
        auto results = db->getJobResults(request->job_id());
        
        response->set_success(true);
        response->set_job_id(request->job_id());
        
        for (const auto& result : results) {
            auto* resultProto = response->add_results();
            resultProto->set_task_id(result.taskId);
            resultProto->set_success(result.success);
            resultProto->set_error_message(result.errorMessage);
            resultProto->set_execution_time(result.executionTime);
            
            for (const auto& [key, value] : result.metrics) {
                (*resultProto->mutable_metrics())[key] = value;
            }
        }
        
        return grpc::Status::OK;
        
    } catch (const std::exception& e) {
        LOG_ERROR("Error getting job results: " << e.what());
        response->set_success(false);
        return grpc::Status::OK;
    }
}

grpc::Status GrpcServer::ListJobs(grpc::ServerContext* context,
                                  const ListJobsRequest* request,
                                  ListJobsResponse* response) {
    try {
        auto db = scheduler_->getDatabase();
        auto jobs = db->listJobs(request->user_id(), request->status(), 
                                request->limit(), request->offset());
        
        response->set_success(true);
        response->set_total_count(jobs.size());
        
        for (const auto& job : jobs) {
            auto* jobProto = response->add_jobs();
            jobProto->set_job_id(job.jobId);
            jobProto->set_job_name(job.jobName);
            jobProto->set_user_id(job.userId);
            jobProto->set_status(job.status);
            jobProto->set_submit_time(job.submitTime);
            jobProto->set_start_time(job.startTime);
            jobProto->set_end_time(job.endTime);
        }
        
        return grpc::Status::OK;
        
    } catch (const std::exception& e) {
        LOG_ERROR("Error listing jobs: " << e.what());
        response->set_success(false);
        return grpc::Status::OK;
    }
}

grpc::Status GrpcServer::GetSystemStatus(grpc::ServerContext* context,
                                         const GetSystemStatusRequest* request,
                                         GetSystemStatusResponse* response) {
    try {
        auto db = scheduler_->getDatabase();
        
        response->set_success(true);
        response->set_netlist_queue_size(0);  // ZMQ doesn't provide size
        response->set_simulation_queue_size(0);
        response->set_running_tasks(db->getRunningTasks().size());
        response->set_system_load(0.0);
        
        return grpc::Status::OK;
        
    } catch (const std::exception& e) {
        LOG_ERROR("Error getting system status: " << e.what());
        response->set_success(false);
        return grpc::Status::OK;
    }
}

} // namespace simulation
