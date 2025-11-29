-- 创建数据库
CREATE DATABASE IF NOT EXISTS simulation_system;
USE simulation_system;

-- Job表 - 存储仿真作业信息
CREATE TABLE IF NOT EXISTS simulation_jobs (
    job_id VARCHAR(64) PRIMARY KEY,
    job_name VARCHAR(255) NOT NULL,
    user_id VARCHAR(64) NOT NULL,
    status ENUM('PENDING', 'RUNNING', 'COMPLETED', 'FAILED', 'STOPPED', 'CANCELLED') DEFAULT 'PENDING',
    submit_time TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    start_time TIMESTAMP NULL,
    end_time TIMESTAMP NULL,
    parameters JSON,
    INDEX idx_user_id (user_id),
    INDEX idx_status (status),
    INDEX idx_submit_time (submit_time)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

-- DAG Task表 - 存储任务节点和依赖关系
CREATE TABLE IF NOT EXISTS dag_tasks (
    task_id VARCHAR(64) PRIMARY KEY,
    job_id VARCHAR(64) NOT NULL,
    task_type ENUM('NETLIST', 'SIMULATION', 'POST_PROCESS') NOT NULL,
    status ENUM('PENDING', 'QUEUED', 'RUNNING', 'COMPLETED', 'FAILED', 'CANCELLED') DEFAULT 'PENDING',
    dependencies JSON,  -- 存储依赖任务ID数组
    parameters JSON,    -- 任务参数
    priority INT DEFAULT 0,
    create_time TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    start_time TIMESTAMP NULL,
    end_time TIMESTAMP NULL,
    execution_time_ms INT,
    worker_id VARCHAR(64),
    FOREIGN KEY (job_id) REFERENCES simulation_jobs(job_id) ON DELETE CASCADE,
    INDEX idx_job_id (job_id),
    INDEX idx_status (status),
    INDEX idx_type (task_type)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

-- Simulation Result表 - 存储仿真结果数据
CREATE TABLE IF NOT EXISTS simulation_results (
    result_id BIGINT AUTO_INCREMENT PRIMARY KEY,
    task_id VARCHAR(64) NOT NULL,
    job_id VARCHAR(64) NOT NULL,
    metric_name VARCHAR(100) NOT NULL,
    metric_value DOUBLE,
    metric_unit VARCHAR(20),
    corner VARCHAR(50),
    temperature DOUBLE,
    voltage DOUBLE,
    timestamp TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    FOREIGN KEY (task_id) REFERENCES dag_tasks(task_id) ON DELETE CASCADE,
    FOREIGN KEY (job_id) REFERENCES simulation_jobs(job_id) ON DELETE CASCADE,
    INDEX idx_task_id (task_id),
    INDEX idx_job_id (job_id),
    INDEX idx_metric_name (metric_name)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

-- Performance Metrics表 - 存储系统性能指标
CREATE TABLE IF NOT EXISTS performance_metrics (
    metric_id BIGINT AUTO_INCREMENT PRIMARY KEY,
    job_id VARCHAR(64) NOT NULL,
    total_tasks INT,
    completed_tasks INT,
    failed_tasks INT,
    avg_task_time_ms DOUBLE,
    max_task_time_ms INT,
    critical_path_time_ms INT,
    resource_utilization DOUBLE,
    recorded_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    FOREIGN KEY (job_id) REFERENCES simulation_jobs(job_id) ON DELETE CASCADE,
    INDEX idx_job_id (job_id),
    INDEX idx_recorded_at (recorded_at)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

-- Worker Status表 - 记录Worker进程状态（可选）
CREATE TABLE IF NOT EXISTS worker_status (
    worker_id VARCHAR(64) PRIMARY KEY,
    worker_type ENUM('NETLIST', 'SIMULATION') NOT NULL,
    hostname VARCHAR(255),
    pid INT,
    status ENUM('IDLE', 'BUSY', 'OFFLINE') DEFAULT 'OFFLINE',
    current_task_id VARCHAR(64),
    last_heartbeat TIMESTAMP DEFAULT CURRENT_TIMESTAMP ON UPDATE CURRENT_TIMESTAMP,
    INDEX idx_type_status (worker_type, status)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

-- 创建视图：Job概览
CREATE OR REPLACE VIEW job_overview AS
SELECT 
    j.job_id,
    j.job_name,
    j.user_id,
    j.status,
    j.submit_time,
    j.start_time,
    j.end_time,
    COUNT(t.task_id) as total_tasks,
    SUM(CASE WHEN t.status = 'COMPLETED' THEN 1 ELSE 0 END) as completed_tasks,
    SUM(CASE WHEN t.status = 'FAILED' THEN 1 ELSE 0 END) as failed_tasks,
    SUM(CASE WHEN t.status = 'RUNNING' THEN 1 ELSE 0 END) as running_tasks,
    ROUND(SUM(CASE WHEN t.status = 'COMPLETED' THEN 1 ELSE 0 END) * 100.0 / COUNT(t.task_id), 2) as progress_pct
FROM simulation_jobs j
LEFT JOIN dag_tasks t ON j.job_id = t.job_id
GROUP BY j.job_id;

-- 插入示例数据（用于测试）
INSERT INTO simulation_jobs (job_id, job_name, user_id, status)
VALUES 
    ('job_001', 'Amplifier Simulation', 'user_alice', 'PENDING'),
    ('job_002', 'ADC Corner Analysis', 'user_bob', 'PENDING');

COMMIT;

-- 打印提示信息
SELECT 'Database setup completed successfully!' as Status;
SELECT DATABASE() as CurrentDatabase;
SHOW TABLES;
