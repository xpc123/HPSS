#!/bin/csh -f

# 高性能仿真计算系统 - 启动脚本

echo "========================================"
echo "  High-Performance Simulation System"
echo "========================================"
echo ""

# 设置环境变量
setenv SIM_HOME `pwd`
setenv SIM_BIN ${SIM_HOME}/build
setenv SIM_LOG ${SIM_HOME}/logs
setenv SIM_DATA ${SIM_HOME}/data

# 创建必要的目录
mkdir -p ${SIM_LOG}
mkdir -p ${SIM_DATA}
mkdir -p /tmp/simulation_system

# 配置参数
set BEANSTALKD_HOST = "127.0.0.1"
set BEANSTALKD_PORT = "11300"
set DB_HOST = "localhost"
set DB_PORT = "3306"
set DB_NAME = "simulation_system"
set NUM_NETLIST_WORKERS = 4
set NUM_SIM_WORKERS = 8

echo "Starting High-Performance Simulation System..."
echo ""

# 1. 启动 Beanstalkd
echo "[1/4] Starting Beanstalkd..."
set BEANSTALK_PID = `pgrep -f beanstalkd`
if ("$BEANSTALK_PID" != "") then
    echo "  Beanstalkd already running (PID: $BEANSTALK_PID)"
else
    beanstalkd -l ${BEANSTALKD_HOST} -p ${BEANSTALKD_PORT} -b ${SIM_DATA}/beanstalkd &
    echo "  Beanstalkd started on ${BEANSTALKD_HOST}:${BEANSTALKD_PORT}"
endif

sleep 1

# 2. 检查数据库连接
echo ""
echo "[2/4] Checking database connection..."
mysql -h ${DB_HOST} -P ${DB_PORT} -e "USE ${DB_NAME};" >& /dev/null
if ($status == 0) then
    echo "  Database '${DB_NAME}' is ready"
else
    echo "  ERROR: Cannot connect to database '${DB_NAME}'"
    echo "  Please run: mysql -u root -p < scripts/setup_db.sql"
    exit 1
endif

# 3. 启动 GUI Process (调度中心)
echo ""
echo "[3/4] Starting GUI Process (Scheduler)..."
if (-x ${SIM_BIN}/gui_process/gui_process) then
    ${SIM_BIN}/gui_process/gui_process \
        --db-host ${DB_HOST} \
        --db-port ${DB_PORT} \
        --db-name ${DB_NAME} \
        --mq-host ${BEANSTALKD_HOST} \
        --mq-port ${BEANSTALKD_PORT} \
        >& ${SIM_LOG}/gui_process.log &
    set GUI_PID = $!
    echo $GUI_PID > ${SIM_DATA}/gui_process.pid
    echo "  GUI Process started (PID: $GUI_PID)"
else
    echo "  ERROR: GUI Process executable not found"
    echo "  Please run: cd build && make"
    exit 1
endif

sleep 2

# 4. 启动 Worker 进程
echo ""
echo "[4/4] Starting Worker Processes..."

# 启动 Netlist Workers
echo "  Starting ${NUM_NETLIST_WORKERS} Netlist Workers..."
set worker_num = 1
while ($worker_num <= $NUM_NETLIST_WORKERS)
    if (-x ${SIM_BIN}/netlist_worker/netlist_worker) then
        ${SIM_BIN}/netlist_worker/netlist_worker \
            --worker-id netlist_worker_${worker_num} \
            --mq-host ${BEANSTALKD_HOST} \
            --mq-port ${BEANSTALKD_PORT} \
            --db-host ${DB_HOST} \
            --db-port ${DB_PORT} \
            --db-name ${DB_NAME} \
            >& ${SIM_LOG}/netlist_worker_${worker_num}.log &
        echo "    Netlist Worker ${worker_num} started (PID: $!)"
    endif
    @ worker_num++
end

# 启动 Simulation Workers
echo "  Starting ${NUM_SIM_WORKERS} Simulation Workers..."
set worker_num = 1
while ($worker_num <= $NUM_SIM_WORKERS)
    if (-x ${SIM_BIN}/simulation_worker/simulation_worker) then
        ${SIM_BIN}/simulation_worker/simulation_worker \
            --worker-id sim_worker_${worker_num} \
            --mq-host ${BEANSTALKD_HOST} \
            --mq-port ${BEANSTALKD_PORT} \
            --db-host ${DB_HOST} \
            --db-port ${DB_PORT} \
            --db-name ${DB_NAME} \
            >& ${SIM_LOG}/sim_worker_${worker_num}.log &
        echo "    Simulation Worker ${worker_num} started (PID: $!)"
    endif
    @ worker_num++
end

echo ""
echo "========================================"
echo "System started successfully!"
echo "========================================"
echo ""
echo "Process Status:"
echo "  - GUI Process:        Running"
echo "  - Netlist Workers:    ${NUM_NETLIST_WORKERS} processes"
echo "  - Simulation Workers: ${NUM_SIM_WORKERS} processes"
echo ""
echo "Log files: ${SIM_LOG}/"
echo "Data directory: ${SIM_DATA}/"
echo ""
echo "To submit a job:"
echo "  ./build/client/submit_job --config examples/amplifier.json"
echo ""
echo "To check status:"
echo "  ./build/client/check_status --job-id <job_id>"
echo ""
echo "To stop the system:"
echo "  ./scripts/stop_system.sh"
echo ""
