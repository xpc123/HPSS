#include <iostream>
#include <grpcpp/grpcpp.h>
#include "../proto/simulation_control.grpc.pb.h"
#include <fstream>
#include <sstream>

using grpc::Channel;
using grpc::ClientContext;
using grpc::Status;
using namespace simulation;

class SimulationClient {
public:
    SimulationClient(std::shared_ptr<Channel> channel)
        : stub_(SimulationControl::NewStub(channel)) {}
    
    // 提交任务
    std::string submitJob(const std::string& jobName,
                         const std::string& userId,
                         const std::string& schematic,
                         const std::vector<std::string>& corners,
                         const std::vector<double>& temperatures,
                         const std::vector<double>& voltages,
                         const std::vector<std::string>& analyses) {
        SubmitJobRequest request;
        request.set_job_name(jobName);
        request.set_user_id(userId);
        request.set_schematic(schematic);
        
        for (const auto& corner : corners) {
            request.add_corners(corner);
        }
        for (double temp : temperatures) {
            request.add_temperatures(temp);
        }
        for (double volt : voltages) {
            request.add_voltages(volt);
        }
        for (const auto& analysis : analyses) {
            request.add_analyses(analysis);
        }
        
        SubmitJobResponse response;
        ClientContext context;
        
        Status status = stub_->SubmitJob(&context, request, &response);
        
        if (status.ok()) {
            if (response.success()) {
                return response.job_id();
            } else {
                std::cerr << "Failed to submit job: " << response.message() << std::endl;
                return "";
            }
        } else {
            std::cerr << "RPC failed: " << status.error_message() << std::endl;
            return "";
        }
    }
    
    // 查询状态
    bool getJobStatus(const std::string& jobId) {
        GetJobStatusRequest request;
        request.set_job_id(jobId);
        
        GetJobStatusResponse response;
        ClientContext context;
        
        Status status = stub_->GetJobStatus(&context, request, &response);
        
        if (status.ok() && response.success()) {
            std::cout << "Job ID: " << response.job_id() << std::endl;
            std::cout << "Job Name: " << response.job_name() << std::endl;
            std::cout << "Status: " << response.status() << std::endl;
            std::cout << "Progress: " << (response.progress() * 100) << "%" << std::endl;
            std::cout << "Total Tasks: " << response.total_tasks() << std::endl;
            std::cout << "Completed: " << response.completed_tasks() << std::endl;
            std::cout << "Failed: " << response.failed_tasks() << std::endl;
            
            if (response.submit_time() > 0) {
                std::cout << "Submit Time: " << response.submit_time() << std::endl;
            }
            if (response.start_time() > 0) {
                std::cout << "Start Time: " << response.start_time() << std::endl;
            }
            if (response.end_time() > 0) {
                std::cout << "End Time: " << response.end_time() << std::endl;
            }
            
            return true;
        } else {
            std::cerr << "Failed to get job status" << std::endl;
            return false;
        }
    }
    
    // 取消任务
    bool cancelJob(const std::string& jobId) {
        CancelJobRequest request;
        request.set_job_id(jobId);
        
        CancelJobResponse response;
        ClientContext context;
        
        Status status = stub_->CancelJob(&context, request, &response);
        
        if (status.ok() && response.success()) {
            std::cout << "Job cancelled successfully" << std::endl;
            return true;
        } else {
            std::cerr << "Failed to cancel job" << std::endl;
            return false;
        }
    }
    
    // 获取结果
    bool getJobResults(const std::string& jobId) {
        GetJobResultsRequest request;
        request.set_job_id(jobId);
        
        GetJobResultsResponse response;
        ClientContext context;
        
        Status status = stub_->GetJobResults(&context, request, &response);
        
        if (status.ok() && response.success()) {
            std::cout << "Job Results for: " << response.job_id() << std::endl;
            std::cout << "Total results: " << response.results_size() << std::endl;
            std::cout << std::endl;
            
            for (const auto& result : response.results()) {
                std::cout << "Task: " << result.task_id() << std::endl;
                std::cout << "  Success: " << (result.success() ? "Yes" : "No") << std::endl;
                std::cout << "  Execution Time: " << result.execution_time() << "s" << std::endl;
                
                if (!result.error_message().empty()) {
                    std::cout << "  Error: " << result.error_message() << std::endl;
                }
                
                if (!result.metrics().empty()) {
                    std::cout << "  Metrics:" << std::endl;
                    for (const auto& [key, value] : result.metrics()) {
                        std::cout << "    " << key << ": " << value << std::endl;
                    }
                }
                std::cout << std::endl;
            }
            
            return true;
        } else {
            std::cerr << "Failed to get job results" << std::endl;
            return false;
        }
    }
    
    // 列出任务
    bool listJobs(const std::string& userId, const std::string& statusFilter = "") {
        ListJobsRequest request;
        request.set_user_id(userId);
        if (!statusFilter.empty()) {
            request.set_status(statusFilter);
        }
        request.set_limit(50);
        request.set_offset(0);
        
        ListJobsResponse response;
        ClientContext context;
        
        Status status = stub_->ListJobs(&context, request, &response);
        
        if (status.ok() && response.success()) {
            std::cout << "Total jobs: " << response.total_count() << std::endl;
            std::cout << std::endl;
            
            for (const auto& job : response.jobs()) {
                std::cout << "Job ID: " << job.job_id() << std::endl;
                std::cout << "  Name: " << job.job_name() << std::endl;
                std::cout << "  User: " << job.user_id() << std::endl;
                std::cout << "  Status: " << job.status() << std::endl;
                std::cout << "  Submit Time: " << job.submit_time() << std::endl;
                std::cout << std::endl;
            }
            
            return true;
        } else {
            std::cerr << "Failed to list jobs" << std::endl;
            return false;
        }
    }

private:
    std::unique_ptr<SimulationControl::Stub> stub_;
};

void printUsage(const char* program) {
    std::cout << "Usage: " << program << " [OPTIONS] COMMAND" << std::endl;
    std::cout << std::endl;
    std::cout << "Options:" << std::endl;
    std::cout << "  -s, --server ADDRESS   Server address (default: localhost:50051)" << std::endl;
    std::cout << std::endl;
    std::cout << "Commands:" << std::endl;
    std::cout << "  submit --name NAME --user USER --schematic FILE [OPTIONS]" << std::endl;
    std::cout << "    Submit a new simulation job" << std::endl;
    std::cout << "    Options:" << std::endl;
    std::cout << "      --corners CORNER1,CORNER2,..." << std::endl;
    std::cout << "      --temps TEMP1,TEMP2,..." << std::endl;
    std::cout << "      --voltages VOLT1,VOLT2,..." << std::endl;
    std::cout << "      --analyses ANALYSIS1,ANALYSIS2,..." << std::endl;
    std::cout << std::endl;
    std::cout << "  status JOB_ID" << std::endl;
    std::cout << "    Get job status" << std::endl;
    std::cout << std::endl;
    std::cout << "  results JOB_ID" << std::endl;
    std::cout << "    Get job results" << std::endl;
    std::cout << std::endl;
    std::cout << "  cancel JOB_ID" << std::endl;
    std::cout << "    Cancel a job" << std::endl;
    std::cout << std::endl;
    std::cout << "  list --user USER [--status STATUS]" << std::endl;
    std::cout << "    List jobs for a user" << std::endl;
}

std::vector<std::string> split(const std::string& str, char delimiter) {
    std::vector<std::string> tokens;
    std::stringstream ss(str);
    std::string token;
    while (std::getline(ss, token, delimiter)) {
        tokens.push_back(token);
    }
    return tokens;
}

int main(int argc, char** argv) {
    std::string serverAddress = "localhost:50051";
    
    if (argc < 2) {
        printUsage(argv[0]);
        return 1;
    }
    
    // 解析参数
    int argIndex = 1;
    while (argIndex < argc && argv[argIndex][0] == '-') {
        std::string arg = argv[argIndex];
        if (arg == "-s" || arg == "--server") {
            if (argIndex + 1 < argc) {
                serverAddress = argv[++argIndex];
            }
        }
        argIndex++;
    }
    
    if (argIndex >= argc) {
        printUsage(argv[0]);
        return 1;
    }
    
    std::string command = argv[argIndex++];
    
    // 创建客户端
    auto channel = grpc::CreateChannel(serverAddress, grpc::InsecureChannelCredentials());
    SimulationClient client(channel);
    
    // 执行命令
    if (command == "submit") {
        std::string jobName, userId, schematic;
        std::vector<std::string> corners = {"TT"};
        std::vector<double> temperatures = {27.0};
        std::vector<double> voltages = {1.8};
        std::vector<std::string> analyses = {"DC_SWEEP"};
        
        for (int i = argIndex; i < argc; i += 2) {
            if (i + 1 >= argc) break;
            
            std::string opt = argv[i];
            std::string val = argv[i + 1];
            
            if (opt == "--name") jobName = val;
            else if (opt == "--user") userId = val;
            else if (opt == "--schematic") schematic = val;
            else if (opt == "--corners") corners = split(val, ',');
            else if (opt == "--temps") {
                temperatures.clear();
                for (const auto& t : split(val, ',')) {
                    temperatures.push_back(std::stod(t));
                }
            }
            else if (opt == "--voltages") {
                voltages.clear();
                for (const auto& v : split(val, ',')) {
                    voltages.push_back(std::stod(v));
                }
            }
            else if (opt == "--analyses") analyses = split(val, ',');
        }
        
        if (jobName.empty() || userId.empty() || schematic.empty()) {
            std::cerr << "Error: --name, --user, and --schematic are required" << std::endl;
            return 1;
        }
        
        std::string jobId = client.submitJob(jobName, userId, schematic,
                                            corners, temperatures, voltages, analyses);
        if (!jobId.empty()) {
            std::cout << "Job submitted successfully!" << std::endl;
            std::cout << "Job ID: " << jobId << std::endl;
        }
        
    } else if (command == "status") {
        if (argIndex >= argc) {
            std::cerr << "Error: JOB_ID required" << std::endl;
            return 1;
        }
        client.getJobStatus(argv[argIndex]);
        
    } else if (command == "results") {
        if (argIndex >= argc) {
            std::cerr << "Error: JOB_ID required" << std::endl;
            return 1;
        }
        client.getJobResults(argv[argIndex]);
        
    } else if (command == "cancel") {
        if (argIndex >= argc) {
            std::cerr << "Error: JOB_ID required" << std::endl;
            return 1;
        }
        client.cancelJob(argv[argIndex]);
        
    } else if (command == "list") {
        std::string userId, statusFilter;
        for (int i = argIndex; i < argc; i += 2) {
            if (i + 1 >= argc) break;
            
            std::string opt = argv[i];
            std::string val = argv[i + 1];
            
            if (opt == "--user") userId = val;
            else if (opt == "--status") statusFilter = val;
        }
        
        if (userId.empty()) {
            std::cerr << "Error: --user required" << std::endl;
            return 1;
        }
        
        client.listJobs(userId, statusFilter);
        
    } else {
        std::cerr << "Unknown command: " << command << std::endl;
        printUsage(argv[0]);
        return 1;
    }
    
    return 0;
}
