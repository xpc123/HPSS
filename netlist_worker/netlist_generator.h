#ifndef NETLIST_GENERATOR_H
#define NETLIST_GENERATOR_H

#include <string>
#include <map>

namespace simulation {

/**
 * @brief Netlist生成器 - 将原理图转换为SPICE netlist
 * 
 * 这是一个抽象接口，实际可以对接不同的EDA工具：
 * - Cadence Virtuoso (Ocean script)
 * - Synopsys Custom Compiler
 * - Mentor Graphics
 * - 或自定义的netlist生成工具
 */
class NetlistGenerator {
public:
    NetlistGenerator();
    ~NetlistGenerator();
    
    /**
     * @brief 生成netlist
     * @param schematic 原理图文件路径
     * @param outputNetlist 输出netlist文件路径
     * @param parameters 额外参数
     * @return 成功返回true
     */
    bool generate(const std::string& schematic,
                  const std::string& outputNetlist,
                  const std::map<std::string, std::string>& parameters);

private:
    /**
     * @brief 调用EDA工具生成netlist
     */
    bool invokeEDATool(const std::string& schematic,
                       const std::string& outputNetlist);
    
    /**
     * @brief 验证netlist文件
     */
    bool validateNetlist(const std::string& netlistFile);
};

} // namespace simulation

#endif // NETLIST_GENERATOR_H
