#ifndef SIMULATOR_H
#define SIMULATOR_H

#include <string>
#include <map>
#include "../common/task_types.h"

namespace simulation {

/**
 * @brief SPICE仿真器封装（Mock版本）
 * 
 * MVP实现：sleep模拟仿真过程，生成模拟结果
 * 真实版本可支持：HSPICE, Spectre, NgSpice, FastSPICE
 */
class Simulator {
public:
    Simulator();
    ~Simulator();
    
    /**
     * @brief 运行仿真
     * @param task 仿真任务
     * @param result 仿真结果（输出参数）
     * @return 成功返回true
     */
    bool runSimulation(const SimulationTask& task, SimulationResult& result);

private:
    /**
     * @brief 生成输出文件（Mock）
     */
    bool generateOutputFile(const SimulationTask& task,
                           SimulationResult& result);
    
    /**
     * @brief 提取性能指标（Mock）
     */
    void extractMetrics(const SimulationTask& task,
                       SimulationResult& result);
};

} // namespace simulation

#endif // SIMULATOR_H
