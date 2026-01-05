#!/bin/csh -f

# HPSS System Startup Script
# Usage:
#   ./start.sh              # Start with 1 netlist + 1 simulation worker
#   ./start.sh 10 20        # Start with 10 netlist + 20 simulation workers

set BASE_DIR = `cd \`dirname $0\`/..; pwd`
set BUILD_DIR = "$BASE_DIR/build"
set DB_PATH = "/tmp/simulation.db"
set LOG_DIR = "/tmp/hpss_logs"

# Parse arguments
set NUM_NETLIST = 1
set NUM_SIM = 1

if ( $#argv >= 2 ) then
    set NUM_NETLIST = $1
    set NUM_SIM = $2
else if ( $#argv == 1 ) then
    echo "Error: Please provide both netlist and simulation worker counts"
    echo "Usage: $0 [num_netlist] [num_simulation]"
    echo "Example: $0 10 20"
    exit 1
endif

# Create log directory
mkdir -p $LOG_DIR

echo "======================================"
echo "  Starting HPSS System"
echo "======================================"
echo "Netlist Workers: $NUM_NETLIST"
echo "Simulation Workers: $NUM_SIM"
echo ""

# Initialize database
echo "Initializing database..."
sqlite3 $DB_PATH < $BASE_DIR/scripts/setup_db.sql >& /dev/null

# Start GUI Process
echo "Starting GUI Process..."
$BUILD_DIR/gui_process "tcp://*:5555" "tcp://*:5556" "$DB_PATH" "0.0.0.0:50051" >& $LOG_DIR/gui.log &
set GUI_PID = $!
echo "  PID: $GUI_PID"
sleep 2

# Start Netlist Workers
echo ""
echo "Starting $NUM_NETLIST Netlist Workers..."
set netlist_pids = ()
set i = 1
while ( $i <= $NUM_NETLIST )
    $BUILD_DIR/netlist_worker "tcp://localhost:5555" "tcp://localhost:5556" "$DB_PATH" >& $LOG_DIR/netlist_worker_$i.log &
    set netlist_pids = ($netlist_pids $!)
    @ i++
    sleep 0.1
end
echo "  PIDs: $netlist_pids"

# Start Simulation Workers
echo ""
echo "Starting $NUM_SIM Simulation Workers..."
set sim_pids = ()
set i = 1
while ( $i <= $NUM_SIM )
    $BUILD_DIR/simulation_worker "tcp://localhost:5556" "$DB_PATH" >& $LOG_DIR/simulation_worker_$i.log &
    set sim_pids = ($sim_pids $!)
    @ i++
    sleep 0.1
end
echo "  PIDs: $sim_pids"

# Save PIDs
echo $GUI_PID > /tmp/hpss_gui.pid
echo "$netlist_pids" > /tmp/hpss_netlist.pids
echo "$sim_pids" > /tmp/hpss_sim.pids

echo ""
echo "======================================"
echo "  HPSS System Started"
echo "======================================"
echo "GUI Process: PID $GUI_PID"
echo "Netlist Workers: $NUM_NETLIST (PIDs: $netlist_pids)"
echo "Simulation Workers: $NUM_SIM (PIDs: $sim_pids)"
echo ""
echo "gRPC Server: localhost:50051"
echo "Database: $DB_PATH"
echo "Logs: $LOG_DIR"
echo ""
echo "Submit jobs:"
echo "  $BUILD_DIR/sim_cli submit --name \"MyJob\" --user \"user1\" --schematic \"/path/to/file\""
echo ""
echo "Stop system:"
echo "  $BASE_DIR/scripts/stop.sh"
echo "======================================"
