#!/bin/csh -f

# HPSS System Stop Script

echo "======================================"
echo "  Stopping HPSS System"
echo "======================================"

# Stop GUI Process
if ( -f /tmp/hpss_gui.pid ) then
    set GUI_PID = `cat /tmp/hpss_gui.pid`
    echo "Stopping GUI Process (PID: $GUI_PID)..."
    kill $GUI_PID >& /dev/null
    rm -f /tmp/hpss_gui.pid
endif

# Stop Netlist Workers
if ( -f /tmp/hpss_netlist.pids ) then
    echo "Stopping Netlist Workers..."
    set NETLIST_PIDS = `cat /tmp/hpss_netlist.pids`
    foreach pid ($NETLIST_PIDS)
        kill $pid >& /dev/null
    end
    rm -f /tmp/hpss_netlist.pids
endif

# Stop Simulation Workers
if ( -f /tmp/hpss_sim.pids ) then
    echo "Stopping Simulation Workers..."
    set SIM_PIDS = `cat /tmp/hpss_sim.pids`
    foreach pid ($SIM_PIDS)
        kill $pid >& /dev/null
    end
    rm -f /tmp/hpss_sim.pids
endif

# Cleanup any remaining processes
killall gui_process netlist_worker simulation_worker >& /dev/null

sleep 1

echo ""
echo "HPSS System stopped."
echo "======================================"
