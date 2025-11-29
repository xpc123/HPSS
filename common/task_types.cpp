#include "task_types.h"
#include <nlohmann/json.hpp>
#include <sstream>

using json = nlohmann::json;

namespace simulation {

// ===================== NetlistTask 序列化 =====================

std::string NetlistTask::serialize() const {
    json j;
    j["taskId"] = taskId;
    j["jobId"] = jobId;
    j["schematic"] = schematic;
    j["outputNetlist"] = outputNetlist;
    j["parameters"] = parameters;
    
    return j.dump();
}

NetlistTask NetlistTask::deserialize(const std::string& data) {
    NetlistTask task;
    
    try {
        json j = json::parse(data);
        
        task.taskId = j.value("taskId", "");
        task.jobId = j.value("jobId", "");
        task.schematic = j.value("schematic", "");
        task.outputNetlist = j.value("outputNetlist", "");
        task.parameters = j.value("parameters", std::map<std::string, std::string>{});
        
    } catch (const std::exception& e) {
        // Log error
    }
    
    return task;
}

// ===================== SimulationTask 序列化 =====================

std::string SimulationTask::serialize() const {
    json j;
    j["taskId"] = taskId;
    j["jobId"] = jobId;
    j["netlistFile"] = netlistFile;
    j["corner"] = static_cast<int>(condition.corner);
    j["temperature"] = condition.temperature;
    j["voltage"] = condition.voltage;
    j["analysisType"] = static_cast<int>(analysisType);
    j["outputFile"] = outputFile;
    j["parameters"] = parameters;
    
    return j.dump();
}

SimulationTask SimulationTask::deserialize(const std::string& data) {
    SimulationTask task;
    
    try {
        json j = json::parse(data);
        
        task.taskId = j.value("taskId", "");
        task.jobId = j.value("jobId", "");
        task.netlistFile = j.value("netlistFile", "");
        task.condition.corner = static_cast<ProcessCorner>(j.value("corner", 0));
        task.condition.temperature = j.value("temperature", 27.0);
        task.condition.voltage = j.value("voltage", 1.8);
        task.analysisType = static_cast<AnalysisType>(j.value("analysisType", 0));
        task.outputFile = j.value("outputFile", "");
        task.parameters = j.value("parameters", std::map<std::string, std::string>{});
        
    } catch (const std::exception& e) {
        // Log error
    }
    
    return task;
}

// ===================== 辅助函数 =====================

std::string toString(TaskType type) {
    switch (type) {
        case TaskType::NETLIST:      return "NETLIST";
        case TaskType::SIMULATION:   return "SIMULATION";
        case TaskType::POST_PROCESS: return "POST_PROCESS";
        default:                     return "UNKNOWN";
    }
}

std::string toString(TaskStatus status) {
    switch (status) {
        case TaskStatus::PENDING:   return "PENDING";
        case TaskStatus::QUEUED:    return "QUEUED";
        case TaskStatus::RUNNING:   return "RUNNING";
        case TaskStatus::COMPLETED: return "COMPLETED";
        case TaskStatus::FAILED:    return "FAILED";
        case TaskStatus::CANCELLED: return "CANCELLED";
        default:                    return "UNKNOWN";
    }
}

std::string toString(ProcessCorner corner) {
    switch (corner) {
        case ProcessCorner::TT: return "TT";
        case ProcessCorner::SS: return "SS";
        case ProcessCorner::FF: return "FF";
        case ProcessCorner::SF: return "SF";
        case ProcessCorner::FS: return "FS";
        default:                return "UNKNOWN";
    }
}

std::string toString(AnalysisType type) {
    switch (type) {
        case AnalysisType::DC_SWEEP:     return "DC_SWEEP";
        case AnalysisType::AC_ANALYSIS:  return "AC_ANALYSIS";
        case AnalysisType::TRAN:         return "TRAN";
        case AnalysisType::NOISE:        return "NOISE";
        case AnalysisType::MONTE_CARLO:  return "MONTE_CARLO";
        default:                         return "UNKNOWN";
    }
}

TaskType parseTaskType(const std::string& str) {
    if (str == "NETLIST") return TaskType::NETLIST;
    if (str == "SIMULATION") return TaskType::SIMULATION;
    if (str == "POST_PROCESS") return TaskType::POST_PROCESS;
    return TaskType::NETLIST;
}

TaskStatus parseTaskStatus(const std::string& str) {
    if (str == "PENDING") return TaskStatus::PENDING;
    if (str == "QUEUED") return TaskStatus::QUEUED;
    if (str == "RUNNING") return TaskStatus::RUNNING;
    if (str == "COMPLETED") return TaskStatus::COMPLETED;
    if (str == "FAILED") return TaskStatus::FAILED;
    if (str == "CANCELLED") return TaskStatus::CANCELLED;
    return TaskStatus::PENDING;
}

ProcessCorner parseProcessCorner(const std::string& str) {
    if (str == "TT") return ProcessCorner::TT;
    if (str == "SS") return ProcessCorner::SS;
    if (str == "FF") return ProcessCorner::FF;
    if (str == "SF") return ProcessCorner::SF;
    if (str == "FS") return ProcessCorner::FS;
    return ProcessCorner::TT;
}

AnalysisType parseAnalysisType(const std::string& str) {
    if (str == "DC_SWEEP") return AnalysisType::DC_SWEEP;
    if (str == "AC_ANALYSIS") return AnalysisType::AC_ANALYSIS;
    if (str == "TRAN") return AnalysisType::TRAN;
    if (str == "NOISE") return AnalysisType::NOISE;
    if (str == "MONTE_CARLO") return AnalysisType::MONTE_CARLO;
    return AnalysisType::DC_SWEEP;
}

} // namespace simulation
