#ifndef TASK_TYPES_H
#define TASK_TYPES_H

#include <string>
#include <vector>
#include <map>

namespace simulation {

// 任务类型
enum class TaskType {
    NETLIST,      // Netlist生成任务
    SIMULATION,   // 仿真任务
    POST_PROCESS  // 后处理任务
};

// 任务状态
enum class TaskStatus {
    PENDING,      // 待处理
    QUEUED,       // 已入队
    RUNNING,      // 运行中
    COMPLETED,    // 已完成
    FAILED,       // 失败
    CANCELLED     // 已取消
};

// 工艺角
enum class ProcessCorner {
    TT,  // Typical-Typical
    SS,  // Slow-Slow
    FF,  // Fast-Fast
    SF,  // Slow-Fast
    FS   // Fast-Slow
};

// 仿真分析类型
enum class AnalysisType {
    DC_SWEEP,     // DC扫描分析
    AC_ANALYSIS,  // AC分析
    TRAN,         // 瞬态分析
    NOISE,        // 噪声分析
    MONTE_CARLO   // 蒙特卡洛分析
};

// 仿真条件
struct SimulationCondition {
    ProcessCorner corner;
    double temperature;  // 温度 (摄氏度)
    double voltage;      // 电压 (V)
    
    SimulationCondition() : corner(ProcessCorner::TT), temperature(27.0), voltage(1.8) {}
};

// 任务节点（DAG中的节点）
struct TaskNode {
    std::string taskId;
    std::string jobId;
    TaskType type;
    TaskStatus status;
    
    // DAG相关
    std::vector<std::string> dependencies;  // 前驱任务ID
    std::vector<std::string> successors;    // 后继任务ID
    int inDegree;                           // 入度
    
    // 任务特定数据
    std::map<std::string, std::string> parameters;
    
    // 时间信息
    int64_t createTime;
    int64_t startTime;
    int64_t endTime;
    
    // 优先级
    int priority;
    
    TaskNode() : type(TaskType::NETLIST), status(TaskStatus::PENDING), 
                 inDegree(0), createTime(0), startTime(0), endTime(0), priority(0) {}
};

// Netlist任务
struct NetlistTask {
    std::string taskId;
    std::string jobId;
    std::string schematic;          // 原理图文件路径
    std::string outputNetlist;      // 输出netlist文件路径
    std::map<std::string, std::string> parameters;
    
    std::string serialize() const;
    static NetlistTask deserialize(const std::string& data);
};

// Simulation任务
struct SimulationTask {
    std::string taskId;
    std::string jobId;
    std::string netlistFile;        // netlist文件路径
    SimulationCondition condition;   // 仿真条件
    AnalysisType analysisType;       // 分析类型
    std::string outputFile;          // 输出文件路径
    std::map<std::string, std::string> parameters;
    
    std::string serialize() const;
    static SimulationTask deserialize(const std::string& data);
};

// 仿真结果
struct SimulationResult {
    std::string taskId;
    std::string jobId;
    bool success;
    std::map<std::string, double> metrics;  // 性能指标
    std::string errorMessage;
    double executionTime;  // 执行时间（秒）
};

// Job配置
struct JobConfig {
    std::string jobId;
    std::string jobName;
    std::string userId;
    std::string schematic;
    std::vector<ProcessCorner> corners;
    std::vector<double> temperatures;
    std::vector<double> voltages;
    std::vector<AnalysisType> analyses;
};

// 辅助函数
std::string toString(TaskType type);
std::string toString(TaskStatus status);
std::string toString(ProcessCorner corner);
std::string toString(AnalysisType type);

TaskType parseTaskType(const std::string& str);
TaskStatus parseTaskStatus(const std::string& str);
ProcessCorner parseProcessCorner(const std::string& str);
AnalysisType parseAnalysisType(const std::string& str);

} // namespace simulation

#endif // TASK_TYPES_H
