cmake_minimum_required(VERSION 3.15)
project(HighPerformanceSimulationSystem CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 编译选项
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -Wextra -O2")

# 查找依赖库
find_package(Threads REQUIRED)
find_package(Protobuf REQUIRED)
find_package(gRPC CONFIG)

# 添加 ZeroMQ 和 SQLite3
find_package(PkgConfig REQUIRED)
pkg_check_modules(ZMQ REQUIRED libzmq)
find_package(SQLite3 REQUIRED)

# 包含目录
include_directories(
    ${CMAKE_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/common
    ${PROTOBUF_INCLUDE_DIRS}
    ${ZMQ_INCLUDE_DIRS}
    ${SQLite3_INCLUDE_DIRS}
)

# ==================== Common库 ====================
add_library(common STATIC
    common/task_types.h
    common/task_types.cpp
    common/message_queue.h
    common/message_queue.cpp
    common/database.h
    common/database.cpp
    common/logger.h
)

target_link_libraries(common
    Threads::Threads
    ${ZMQ_LIBRARIES}
    SQLite::SQLite3
)

# ==================== Proto生成 ====================
set(PROTO_PATH "${CMAKE_SOURCE_DIR}/proto")
set(PROTO_FILES
    ${PROTO_PATH}/simulation_control.proto
)

# 生成gRPC代码
set(PROTO_GENERATED_DIR "${CMAKE_BINARY_DIR}/generated")
file(MAKE_DIRECTORY ${PROTO_GENERATED_DIR})

protobuf_generate_cpp(PROTO_SRCS PROTO_HDRS ${PROTO_FILES})
set_source_files_properties(${PROTO_SRCS} ${PROTO_HDRS} PROPERTIES GENERATED TRUE)

if(gRPC_FOUND)
    set(GRPC_CPP_PLUGIN_EXECUTABLE $<TARGET_FILE:gRPC::grpc_cpp_plugin>)
    
    foreach(PROTO_FILE ${PROTO_FILES})
        get_filename_component(PROTO_NAME ${PROTO_FILE} NAME_WE)
        
        set(GRPC_SRC "${CMAKE_CURRENT_BINARY_DIR}/${PROTO_NAME}.grpc.pb.cc")
        set(GRPC_HDR "${CMAKE_CURRENT_BINARY_DIR}/${PROTO_NAME}.grpc.pb.h")
        
        add_custom_command(
            OUTPUT ${GRPC_SRC} ${GRPC_HDR}
            COMMAND ${PROTOBUF_PROTOC_EXECUTABLE}
            ARGS --grpc_out=${CMAKE_CURRENT_BINARY_DIR}
                 --cpp_out=${CMAKE_CURRENT_BINARY_DIR}
                 --plugin=protoc-gen-grpc=${GRPC_CPP_PLUGIN_EXECUTABLE}
                 -I${PROTO_PATH}
                 ${PROTO_FILE}
            DEPENDS ${PROTO_FILE}
            COMMENT "Generating gRPC code for ${PROTO_NAME}"
        )
        
        list(APPEND GRPC_SRCS ${GRPC_SRC})
        list(APPEND GRPC_HDRS ${GRPC_HDR})
    endforeach()
endif()

include_directories(${CMAKE_CURRENT_BINARY_DIR})

add_library(proto_lib STATIC
    ${PROTO_SRCS}
    ${GRPC_SRCS}
)

target_link_libraries(proto_lib
    ${PROTOBUF_LIBRARIES}
    gRPC::grpc++
)

# ==================== GUI Process ====================
add_executable(gui_process
    gui_process/main.cpp
    gui_process/dag_manager.h
    gui_process/dag_manager.cpp
    gui_process/task_scheduler.h
    gui_process/task_scheduler.cpp
    gui_process/grpc_server.h
    gui_process/grpc_server.cpp
)

target_link_libraries(gui_process
    common
    proto_lib
    Threads::Threads
)

# ==================== Netlist Worker ====================
add_executable(netlist_worker
    netlist_worker/main.cpp
    netlist_worker/worker.h
    netlist_worker/worker.cpp
    netlist_worker/netlist_generator.h
    netlist_worker/netlist_generator.cpp
)

target_link_libraries(netlist_worker
    common
    Threads::Threads
)

# ==================== Simulation Worker ====================
add_executable(simulation_worker
    simulation_worker/main.cpp
    simulation_worker/worker.h
    simulation_worker/worker.cpp
    simulation_worker/simulator.h
    simulation_worker/simulator.cpp
)

target_link_libraries(simulation_worker
    common
    Threads::Threads
)

# ==================== Client工具 ====================
if(gRPC_FOUND)
    add_executable(sim_cli
        client/sim_cli.cpp
    )
    
    target_link_libraries(sim_cli
        proto_lib
        gRPC::grpc++
        ${PROTOBUF_LIBRARIES}
    )
endif()

# ==================== 测试 ====================
enable_testing()

add_executable(test_dag
    tests/test_dag.cpp
)

target_link_libraries(test_dag
    common
    Threads::Threads
)

add_test(NAME test_dag COMMAND test_dag)

# ==================== 安装 ====================
install(TARGETS gui_process netlist_worker simulation_worker
    RUNTIME DESTINATION bin
)

install(DIRECTORY scripts/
    DESTINATION bin/scripts
    FILES_MATCHING PATTERN "*.sh"
    PERMISSIONS OWNER_EXECUTE OWNER_WRITE OWNER_READ
)

# ==================== 打印配置信息 ====================
message(STATUS "========================================")
message(STATUS "  High-Performance Simulation System")
message(STATUS "========================================")
message(STATUS "Build type: ${CMAKE_BUILD_TYPE}")
message(STATUS "C++ standard: ${CMAKE_CXX_STANDARD}")
message(STATUS "Install prefix: ${CMAKE_INSTALL_PREFIX}")
message(STATUS "========================================")
