#include "simulator.h"
#include "../common/logger.h"
#include <fstream>
#include <thread>
#include <chrono>
#include <filesystem>
#include <sstream>
#include <random>

namespace fs = std::filesystem;

namespace simulation {

Simulator::Simulator() {
    LOG_INFO("Simulator initialized");
}

Simulator::~Simulator() {
}

bool Simulator::runSimulation(const SimulationTask& task, 
                              SimulationResult& result) {
    
    LOG_INFO("Running simulation: " << task.taskId 
             << " [" << toString(task.condition.corner) 
             << ", " << task.condition.temperature << "C"
             << ", " << task.condition.voltage << "V"
             << ", " << toString(task.analysisType) << "]");
    
    auto startTime = std::chrono::steady_clock::now();
    
    result.taskId = task.taskId;
    result.jobId = task.jobId;
    result.success = false;
    
    try {
        // 验证netlist文件存在
        if (!fs::exists(task.netlistFile)) {
            result.errorMessage = "Netlist file not found: " + task.netlistFile;
            LOG_ERROR(result.errorMessage);
            return false;
        }
        
        // Mock仿真：sleep 2-5秒模拟仿真过程
        int simTime = 2000 + rand() % 3000;
        LOG_INFO("Simulating... (will take ~" << simTime << "ms)");
        std::this_thread::sleep_for(std::chrono::milliseconds(simTime));
        
        // 生成模拟的仿真结果文件
        if (!generateOutputFile(task, result)) {
            return false;
        }
        
        // 提取模拟的性能指标
        extractMetrics(task, result);
        
        result.success = true;
        result.errorMessage = "";
        
        auto endTime = std::chrono::steady_clock::now();
        result.executionTime = std::chrono::duration_cast<std::chrono::milliseconds>(
            endTime - startTime).count() / 1000.0;
        
        LOG_INFO("Simulation completed successfully: " << task.taskId 
                 << " (took " << result.executionTime << "s)");
        
        return true;
        
    } catch (const std::exception& e) {
        result.success = false;
        result.errorMessage = std::string("Simulation exception: ") + e.what();
        LOG_ERROR(result.errorMessage);
        return false;
    }
}

bool Simulator::generateOutputFile(const SimulationTask& task,
                                   SimulationResult& result) {
    try {
        // 创建输出目录
        fs::path outPath(task.outputFile);
        if (outPath.has_parent_path()) {
            fs::create_directories(outPath.parent_path());
        }
        
        // 生成简单的 SPICE 输出文件（Mock）
        std::ofstream out(task.outputFile);
        if (!out.is_open()) {
            result.errorMessage = "Failed to create output file: " + task.outputFile;
            return false;
        }
        
        out << "* Simulation Results\n";
        out << "* Task: " << task.taskId << "\n";
        out << "* Corner: " << toString(task.condition.corner) << "\n";
        out << "* Temperature: " << task.condition.temperature << "C\n";
        out << "* Voltage: " << task.condition.voltage << "V\n";
        out << "* Analysis: " << toString(task.analysisType) << "\n";
        out << "\n";
        
        // 生成模拟数据
        std::random_device rd;
        std::mt19937 gen(rd());
        std::uniform_real_distribution<> dis(0.0, 1.0);
        
        if (task.analysisType == AnalysisType::DC_SWEEP) {
            out << "* DC Sweep Results\n";
            for (int i = 0; i <= 100; i++) {
                double vin = i * 0.018;  // 0 to 1.8V
                double vout = 0.9 + dis(gen) * 0.1;
                out << vin << " " << vout << "\n";
            }
        } else if (task.analysisType == AnalysisType::AC_ANALYSIS) {
            out << "* AC Analysis Results\n";
            for (int i = 1; i <= 100; i++) {
                double freq = pow(10, i / 20.0);  // Log scale
                double gain = 40 + dis(gen) * 5;  // dB
                double phase = -90 + dis(gen) * 10;  // degrees
                out << freq << " " << gain << " " << phase << "\n";
            }
        }
        
        out << "\n.end\n";
        out.close();
        
        LOG_INFO("Output file generated: " << task.outputFile);
        return true;
        
    } catch (const std::exception& e) {
        result.errorMessage = std::string("File generation error: ") + e.what();
        LOG_ERROR(result.errorMessage);
        return false;
    }
}

void Simulator::extractMetrics(const SimulationTask& task,
                               SimulationResult& result) {
    // 生成模拟的性能指标
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_real_distribution<> dis(0.0, 1.0);
    
    // 根据不同的分析类型生成不同的指标
    if (task.analysisType == AnalysisType::DC_SWEEP) {
        result.metrics["dc_gain"] = 45.0 + dis(gen) * 5.0;  // 45-50 dB
        result.metrics["input_offset"] = dis(gen) * 5.0;     // 0-5 mV
        result.metrics["output_swing"] = 1.6 + dis(gen) * 0.2;  // 1.6-1.8 V
        
    } else if (task.analysisType == AnalysisType::AC_ANALYSIS) {
        result.metrics["unity_gain_freq"] = 100e6 + dis(gen) * 50e6;  // MHz
        result.metrics["phase_margin"] = 60.0 + dis(gen) * 20.0;  // degrees
        result.metrics["gain_margin"] = 10.0 + dis(gen) * 5.0;    // dB
        
    } else if (task.analysisType == AnalysisType::TRAN) {
        result.metrics["rise_time"] = 1e-9 + dis(gen) * 1e-9;  // ns
        result.metrics["fall_time"] = 1e-9 + dis(gen) * 1e-9;  // ns
        result.metrics["settling_time"] = 10e-9 + dis(gen) * 5e-9;  // ns
    }
    
    // Corner variation (SS比TT慢, FF比TT快)
    double cornerFactor = 1.0;
    if (task.condition.corner == ProcessCorner::SS) {
        cornerFactor = 0.7;  // 30% slower
    } else if (task.condition.corner == ProcessCorner::FF) {
        cornerFactor = 1.3;  // 30% faster
    }
    
    // 温度影响
    double tempFactor = 1.0 - (task.condition.temperature - 27) * 0.002;
    
    // 应用变化
    for (auto& [key, value] : result.metrics) {
        value *= cornerFactor * tempFactor;
    }
    
    LOG_INFO("Extracted " << result.metrics.size() << " metrics");
}

} // namespace simulation
