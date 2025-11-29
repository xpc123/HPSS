#include "database.h"
#include "logger.h"
#include <sqlite3.h>
#include <sstream>
#include <chrono>

namespace simulation {

class DatabaseClient::Impl {
public:
    sqlite3* db_;
    std::string dbPath_;
    
    Impl(const std::string& dbPath) 
        : db_(nullptr), dbPath_(dbPath) {
    }
    
    ~Impl() {
        disconnect();
    }
    
    bool connect() {
        int rc = sqlite3_open(dbPath_.c_str(), &db_);
        if (rc != SQLITE_OK) {
            LOG_ERROR("Cannot open database: " << sqlite3_errmsg(db_));
            return false;
        }
        
        LOG_INFO("Database opened: " << dbPath_);
        
        // Initialize tables
        return createTables();
    }
    
    void disconnect() {
        if (db_) {
            sqlite3_close(db_);
            db_ = nullptr;
        }
    }
    
    bool createTables() {
        const char* sql = R"(
            CREATE TABLE IF NOT EXISTS jobs (
                job_id TEXT PRIMARY KEY,
                job_name TEXT,
                user_id TEXT,
                status TEXT,
                submit_time INTEGER,
                start_time INTEGER,
                end_time INTEGER,
                config TEXT
            );
            
            CREATE TABLE IF NOT EXISTS tasks (
                task_id TEXT PRIMARY KEY,
                job_id TEXT,
                task_type TEXT,
                status TEXT,
                in_degree INTEGER,
                priority INTEGER,
                create_time INTEGER,
                start_time INTEGER,
                end_time INTEGER,
                parameters TEXT,
                FOREIGN KEY(job_id) REFERENCES jobs(job_id)
            );
            
            CREATE TABLE IF NOT EXISTS task_dependencies (
                task_id TEXT,
                dependency_id TEXT,
                PRIMARY KEY(task_id, dependency_id),
                FOREIGN KEY(task_id) REFERENCES tasks(task_id),
                FOREIGN KEY(dependency_id) REFERENCES tasks(task_id)
            );
            
            CREATE TABLE IF NOT EXISTS results (
                result_id INTEGER PRIMARY KEY AUTOINCREMENT,
                task_id TEXT,
                job_id TEXT,
                success INTEGER,
                execution_time REAL,
                error_message TEXT,
                metrics TEXT,
                create_time INTEGER,
                FOREIGN KEY(task_id) REFERENCES tasks(task_id),
                FOREIGN KEY(job_id) REFERENCES jobs(job_id)
            );
            
            CREATE INDEX IF NOT EXISTS idx_jobs_user ON jobs(user_id);
            CREATE INDEX IF NOT EXISTS idx_jobs_status ON jobs(status);
            CREATE INDEX IF NOT EXISTS idx_tasks_job ON tasks(job_id);
            CREATE INDEX IF NOT EXISTS idx_tasks_status ON tasks(status);
        )";
        
        char* errMsg = nullptr;
        int rc = sqlite3_exec(db_, sql, nullptr, nullptr, &errMsg);
        
        if (rc != SQLITE_OK) {
            LOG_ERROR("SQL error: " << errMsg);
            sqlite3_free(errMsg);
            return false;
        }
        
        LOG_INFO("Database tables initialized");
        return true;
    }
    
    bool execute(const std::string& sql) {
        char* errMsg = nullptr;
        int rc = sqlite3_exec(db_, sql.c_str(), nullptr, nullptr, &errMsg);
        
        if (rc != SQLITE_OK) {
            LOG_ERROR("SQL error: " << errMsg << " | SQL: " << sql);
            sqlite3_free(errMsg);
            return false;
        }
        
        return true;
    }
    
    int64_t getCurrentTimestamp() {
        return std::chrono::system_clock::now().time_since_epoch().count();
    }
};

// SQLite 版本的构造函数简化为只接受数据库文件路径
DatabaseClient::DatabaseClient(const std::string& dbPath,
                               int port,
                               const std::string& dbName,
                               const std::string& user,
                               const std::string& password)
    : impl_(std::make_unique<Impl>(dbPath)),
      host_(dbPath),
      port_(port),
      dbName_(dbName),
      user_(user),
      password_(password) {
}

DatabaseClient::~DatabaseClient() {
    disconnect();
}

bool DatabaseClient::connect() {
    return impl_->connect();
}

void DatabaseClient::disconnect() {
    impl_->disconnect();
}

// ==================== Job操作 ====================

bool DatabaseClient::createJob(const JobConfig& config) {
    std::ostringstream sql;
    sql << "INSERT INTO jobs (job_id, job_name, user_id, status, submit_time, start_time, end_time, config) "
        << "VALUES ('"
        << config.jobId << "', '"
        << config.jobName << "', '"
        << config.userId << "', "
        << "'PENDING', "
        << impl_->getCurrentTimestamp() << ", 0, 0, '{}');";
    
    return impl_->execute(sql.str());
}

bool DatabaseClient::updateJobStatus(const std::string& jobId, const std::string& status) {
    std::ostringstream sql;
    sql << "UPDATE jobs SET status = '" << status << "'";
    
    if (status == "RUNNING") {
        sql << ", start_time = " << impl_->getCurrentTimestamp();
    } else if (status == "COMPLETED" || status == "FAILED" || status == "CANCELLED") {
        sql << ", end_time = " << impl_->getCurrentTimestamp();
    }
    
    sql << " WHERE job_id = '" << jobId << "';";
    
    return impl_->execute(sql.str());
}

DatabaseClient::JobInfo DatabaseClient::getJob(const std::string& jobId) {
    JobInfo info;
    
    std::string sql = "SELECT job_id, job_name, user_id, status, submit_time, start_time, end_time "
                      "FROM jobs WHERE job_id = '" + jobId + "';";
    
    sqlite3_stmt* stmt;
    if (sqlite3_prepare_v2(impl_->db_, sql.c_str(), -1, &stmt, nullptr) == SQLITE_OK) {
        if (sqlite3_step(stmt) == SQLITE_ROW) {
            info.jobId = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0));
            info.jobName = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
            info.userId = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
            info.status = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 3));
            info.submitTime = sqlite3_column_int64(stmt, 4);
            info.startTime = sqlite3_column_int64(stmt, 5);
            info.endTime = sqlite3_column_int64(stmt, 6);
        }
        sqlite3_finalize(stmt);
    }
    
    return info;
}

std::vector<DatabaseClient::JobInfo> DatabaseClient::listJobs(
    const std::string& userId, const std::string& status, int limit, int offset) {
    
    std::vector<JobInfo> jobs;
    
    std::ostringstream sql;
    sql << "SELECT job_id, job_name, user_id, status, submit_time, start_time, end_time "
        << "FROM jobs WHERE 1=1";
    
    if (!userId.empty()) {
        sql << " AND user_id = '" << userId << "'";
    }
    if (!status.empty()) {
        sql << " AND status = '" << status << "'";
    }
    
    sql << " ORDER BY submit_time DESC LIMIT " << limit << " OFFSET " << offset << ";";
    
    sqlite3_stmt* stmt;
    if (sqlite3_prepare_v2(impl_->db_, sql.str().c_str(), -1, &stmt, nullptr) == SQLITE_OK) {
        while (sqlite3_step(stmt) == SQLITE_ROW) {
            JobInfo info;
            info.jobId = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0));
            info.jobName = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
            info.userId = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
            info.status = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 3));
            info.submitTime = sqlite3_column_int64(stmt, 4);
            info.startTime = sqlite3_column_int64(stmt, 5);
            info.endTime = sqlite3_column_int64(stmt, 6);
            jobs.push_back(info);
        }
        sqlite3_finalize(stmt);
    }
    
    return jobs;
}

// ==================== Task操作 ====================

bool DatabaseClient::createTask(const TaskNode& task) {
    std::ostringstream sql;
    sql << "INSERT INTO tasks (task_id, job_id, task_type, status, in_degree, priority, "
        << "create_time, start_time, end_time, parameters) "
        << "VALUES ('"
        << task.taskId << "', '"
        << task.jobId << "', '"
        << toString(task.type) << "', '"
        << toString(task.status) << "', "
        << task.inDegree << ", "
        << task.priority << ", "
        << impl_->getCurrentTimestamp() << ", 0, 0, '{}');";
    
    if (!impl_->execute(sql.str())) {
        return false;
    }
    
    // Insert dependencies
    for (const auto& depId : task.dependencies) {
        std::ostringstream depSql;
        depSql << "INSERT INTO task_dependencies (task_id, dependency_id) "
               << "VALUES ('" << task.taskId << "', '" << depId << "');";
        impl_->execute(depSql.str());
    }
    
    return true;
}

bool DatabaseClient::updateTaskStatus(const std::string& taskId, TaskStatus status) {
    std::ostringstream sql;
    sql << "UPDATE tasks SET status = '" << toString(status) << "'";
    
    if (status == TaskStatus::RUNNING) {
        sql << ", start_time = " << impl_->getCurrentTimestamp();
    } else if (status == TaskStatus::COMPLETED || status == TaskStatus::FAILED) {
        sql << ", end_time = " << impl_->getCurrentTimestamp();
    }
    
    sql << " WHERE task_id = '" << taskId << "';";
    
    return impl_->execute(sql.str());
}

bool DatabaseClient::updateTaskStatusBatch(const std::vector<std::string>& taskIds, TaskStatus status) {
    // Begin transaction
    impl_->execute("BEGIN TRANSACTION;");
    
    for (const auto& taskId : taskIds) {
        if (!updateTaskStatus(taskId, status)) {
            impl_->execute("ROLLBACK;");
            return false;
        }
    }
    
    impl_->execute("COMMIT;");
    return true;
}

TaskNode DatabaseClient::getTask(const std::string& taskId) {
    TaskNode task;
    
    std::string sql = "SELECT task_id, job_id, task_type, status, in_degree, priority, "
                      "create_time, start_time, end_time FROM tasks WHERE task_id = '" + taskId + "';";
    
    sqlite3_stmt* stmt;
    if (sqlite3_prepare_v2(impl_->db_, sql.c_str(), -1, &stmt, nullptr) == SQLITE_OK) {
        if (sqlite3_step(stmt) == SQLITE_ROW) {
            task.taskId = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0));
            task.jobId = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
            task.type = parseTaskType(reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2)));
            task.status = parseTaskStatus(reinterpret_cast<const char*>(sqlite3_column_text(stmt, 3)));
            task.inDegree = sqlite3_column_int(stmt, 4);
            task.priority = sqlite3_column_int(stmt, 5);
            task.createTime = sqlite3_column_int64(stmt, 6);
            task.startTime = sqlite3_column_int64(stmt, 7);
            task.endTime = sqlite3_column_int64(stmt, 8);
        }
        sqlite3_finalize(stmt);
    }
    
    return task;
}

std::vector<TaskNode> DatabaseClient::listTasks(const std::string& jobId, const std::string& status) {
    std::vector<TaskNode> tasks;
    
    std::ostringstream sql;
    sql << "SELECT task_id, job_id, task_type, status, in_degree, priority, "
        << "create_time, start_time, end_time FROM tasks WHERE 1=1";
    
    if (!jobId.empty()) {
        sql << " AND job_id = '" << jobId << "'";
    }
    if (!status.empty()) {
        sql << " AND status = '" << status << "'";
    }
    
    sql << " ORDER BY create_time ASC;";
    
    sqlite3_stmt* stmt;
    if (sqlite3_prepare_v2(impl_->db_, sql.str().c_str(), -1, &stmt, nullptr) == SQLITE_OK) {
        while (sqlite3_step(stmt) == SQLITE_ROW) {
            TaskNode task;
            task.taskId = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0));
            task.jobId = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
            task.type = parseTaskType(reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2)));
            task.status = parseTaskStatus(reinterpret_cast<const char*>(sqlite3_column_text(stmt, 3)));
            task.inDegree = sqlite3_column_int(stmt, 4);
            task.priority = sqlite3_column_int(stmt, 5);
            task.createTime = sqlite3_column_int64(stmt, 6);
            task.startTime = sqlite3_column_int64(stmt, 7);
            task.endTime = sqlite3_column_int64(stmt, 8);
            tasks.push_back(task);
        }
        sqlite3_finalize(stmt);
    }
    
    return tasks;
}

std::vector<TaskNode> DatabaseClient::getJobTasks(const std::string& jobId) {
    return listTasks(jobId, "");
}

std::vector<std::string> DatabaseClient::getRecentlyCompletedTasks(int64_t since) {
    std::vector<std::string> taskIds;
    
    std::ostringstream sql;
    sql << "SELECT task_id FROM tasks WHERE status = 'COMPLETED' AND end_time > " << since << ";";
    
    sqlite3_stmt* stmt;
    if (sqlite3_prepare_v2(impl_->db_, sql.str().c_str(), -1, &stmt, nullptr) == SQLITE_OK) {
        while (sqlite3_step(stmt) == SQLITE_ROW) {
            taskIds.push_back(reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0)));
        }
        sqlite3_finalize(stmt);
    }
    
    return taskIds;
}

std::vector<std::string> DatabaseClient::getRunningTasks() {
    std::vector<std::string> taskIds;
    
    std::string sql = "SELECT task_id FROM tasks WHERE status = 'RUNNING';";
    
    sqlite3_stmt* stmt;
    if (sqlite3_prepare_v2(impl_->db_, sql.c_str(), -1, &stmt, nullptr) == SQLITE_OK) {
        while (sqlite3_step(stmt) == SQLITE_ROW) {
            taskIds.push_back(reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0)));
        }
        sqlite3_finalize(stmt);
    }
    
    return taskIds;
}

// ==================== 结果操作 ====================

bool DatabaseClient::saveSimulationResult(const SimulationResult& result) {
    return saveResult(result);
}

bool DatabaseClient::saveResult(const SimulationResult& result) {
    std::ostringstream sql;
    sql << "INSERT INTO results (task_id, job_id, success, execution_time, error_message, metrics, create_time) "
        << "VALUES ('"
        << result.taskId << "', '"
        << result.jobId << "', "
        << (result.success ? 1 : 0) << ", "
        << result.executionTime << ", '"
        << result.errorMessage << "', '{}', "
        << impl_->getCurrentTimestamp() << ");";
    
    return impl_->execute(sql.str());
}

bool DatabaseClient::saveMetrics(const std::string& taskId,
                                 const std::map<std::string, double>& metrics) {
    // Simple implementation: just log for MVP
    for (const auto& [name, value] : metrics) {
        LOG_INFO("Task " << taskId << " metric: " << name << " = " << value);
    }
    return true;
}

SimulationResult DatabaseClient::getSimulationResult(const std::string& taskId) {
    SimulationResult result;
    
    std::string sql = "SELECT task_id, job_id, success, execution_time, error_message "
                      "FROM results WHERE task_id = '" + taskId + "';";
    
    sqlite3_stmt* stmt;
    if (sqlite3_prepare_v2(impl_->db_, sql.c_str(), -1, &stmt, nullptr) == SQLITE_OK) {
        if (sqlite3_step(stmt) == SQLITE_ROW) {
            result.taskId = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0));
            result.jobId = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
            result.success = sqlite3_column_int(stmt, 2) != 0;
            result.executionTime = sqlite3_column_double(stmt, 3);
            result.errorMessage = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 4));
        }
        sqlite3_finalize(stmt);
    }
    
    return result;
}

std::vector<SimulationResult> DatabaseClient::getJobResults(const std::string& jobId) {
    return getResults(jobId);
}

std::vector<SimulationResult> DatabaseClient::getResults(const std::string& jobId) {
    std::vector<SimulationResult> results;
    
    std::string sql = "SELECT task_id, job_id, success, execution_time, error_message "
                      "FROM results WHERE job_id = '" + jobId + "' ORDER BY create_time ASC;";
    
    sqlite3_stmt* stmt;
    if (sqlite3_prepare_v2(impl_->db_, sql.c_str(), -1, &stmt, nullptr) == SQLITE_OK) {
        while (sqlite3_step(stmt) == SQLITE_ROW) {
            SimulationResult result;
            result.taskId = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0));
            result.jobId = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
            result.success = sqlite3_column_int(stmt, 2) != 0;
            result.executionTime = sqlite3_column_double(stmt, 3);
            result.errorMessage = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 4));
            results.push_back(result);
        }
        sqlite3_finalize(stmt);
    }
    
    return results;
}

// ==================== 性能指标操作 ====================

bool DatabaseClient::savePerformanceMetrics(const PerformanceMetrics& metrics) {
    // Simple implementation for MVP: just log
    LOG_INFO("Performance metrics for job " << metrics.jobId 
             << ": total=" << metrics.totalTasks
             << ", completed=" << metrics.completedTasks
             << ", failed=" << metrics.failedTasks
             << ", avgTime=" << metrics.avgTaskTime);
    return true;
}

DatabaseClient::PerformanceMetrics DatabaseClient::getPerformanceMetrics(const std::string& jobId) {
    PerformanceMetrics metrics;
    metrics.jobId = jobId;
    
    // Calculate from tasks
    auto tasks = listTasks(jobId, "");
    metrics.totalTasks = tasks.size();
    metrics.completedTasks = 0;
    metrics.failedTasks = 0;
    double totalTime = 0.0;
    
    for (const auto& task : tasks) {
        if (task.status == TaskStatus::COMPLETED) {
            metrics.completedTasks++;
            if (task.startTime > 0 && task.endTime > task.startTime) {
                totalTime += (task.endTime - task.startTime) / 1000000000.0; // ns to s
            }
        } else if (task.status == TaskStatus::FAILED) {
            metrics.failedTasks++;
        }
    }
    
    if (metrics.completedTasks > 0) {
        metrics.avgTaskTime = totalTime / metrics.completedTasks;
    }
    
    return metrics;
}

} // namespace simulation
