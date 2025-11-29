#!/bin/csh -f

# 高性能仿真计算系统 - 停止脚本

echo "Stopping High-Performance Simulation System..."
echo ""

setenv SIM_DATA `pwd`/data

# 1. 停止 GUI Process
echo "[1/3] Stopping GUI Process..."
if (-f ${SIM_DATA}/gui_process.pid) then
    set GUI_PID = `cat ${SIM_DATA}/gui_process.pid`
    if ("$GUI_PID" != "") then
        kill $GUI_PID >& /dev/null
        if ($status == 0) then
            echo "  GUI Process stopped (PID: $GUI_PID)"
        else
            echo "  GUI Process not running"
        endif
        rm -f ${SIM_DATA}/gui_process.pid
    endif
else
    echo "  No GUI Process PID file found"
endif

# 2. 停止所有 Worker 进程
echo ""
echo "[2/3] Stopping Worker Processes..."

# 停止 Netlist Workers
set NETLIST_PIDS = `pgrep -f netlist_worker`
if ("$NETLIST_PIDS" != "") then
    foreach pid ($NETLIST_PIDS)
        kill $pid >& /dev/null
    end
    echo "  Netlist Workers stopped"
else
    echo "  No Netlist Workers running"
endif

# 停止 Simulation Workers
set SIM_PIDS = `pgrep -f simulation_worker`
if ("$SIM_PIDS" != "") then
    foreach pid ($SIM_PIDS)
        kill $pid >& /dev/null
    end
    echo "  Simulation Workers stopped"
else
    echo "  No Simulation Workers running"
endif

# 3. 可选：停止 Beanstalkd
echo ""
echo "[3/3] Checking Beanstalkd..."
set BEANSTALK_PID = `pgrep -f beanstalkd`
if ("$BEANSTALK_PID" != "") then
    echo -n "  Stop Beanstalkd? (y/n): "
    set answer = $<
    if ("$answer" == "y" || "$answer" == "Y") then
        kill $BEANSTALK_PID
        echo "  Beanstalkd stopped"
    else
        echo "  Beanstalkd left running"
    endif
else
    echo "  Beanstalkd not running"
endif

echo ""
echo "System stopped successfully!"
echo ""
