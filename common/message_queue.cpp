#include "message_queue.h"
#include <zmq.hpp>
#include <iostream>
#include <atomic>
#include <mutex>
#include <chrono>

namespace simulation {

class MessageQueue::Impl {
public:
    zmq::context_t context_;
    std::unique_ptr<zmq::socket_t> socket_;
    std::string endpoint_;
    std::string queueName_;
    std::atomic<int64_t> jobIdCounter_;
    std::atomic<int64_t> lastJobId_;
    bool isProducer_;
    bool connected_;
    mutable std::mutex mutex_;
    
    Impl(const std::string& endpoint, const std::string& queueName)
        : context_(1),
          endpoint_(endpoint),
          queueName_(queueName),
          jobIdCounter_(1000),
          lastJobId_(-1),
          isProducer_(false),
          connected_(false) {
    }
    
    ~Impl() {
        disconnect();
    }
    
    bool connect(bool asProducer) {
        std::lock_guard<std::mutex> lock(mutex_);
        
        if (connected_) {
            return true;
        }
        
        try {
            isProducer_ = asProducer;
            
            if (asProducer) {
                // Producer uses PUSH socket
                socket_ = std::make_unique<zmq::socket_t>(context_, ZMQ_PUSH);
                socket_->bind(endpoint_);
                std::cout << "[MessageQueue] PUSH socket bound to " << endpoint_ << std::endl;
            } else {
                // Consumer uses PULL socket
                socket_ = std::make_unique<zmq::socket_t>(context_, ZMQ_PULL);
                socket_->connect(endpoint_);
                std::cout << "[MessageQueue] PULL socket connected to " << endpoint_ << std::endl;
            }
            
            connected_ = true;
            return true;
            
        } catch (const zmq::error_t& e) {
            std::cerr << "[MessageQueue] ZMQ error: " << e.what() << std::endl;
            return false;
        }
    }
    
    void disconnect() {
        std::lock_guard<std::mutex> lock(mutex_);
        
        if (socket_) {
            socket_->close();
            socket_.reset();
        }
        
        connected_ = false;
    }
    
    int64_t put(const std::string& data) {
        std::lock_guard<std::mutex> lock(mutex_);
        
        if (!connected_ || !isProducer_) {
            std::cerr << "[MessageQueue] Not connected as producer" << std::endl;
            return -1;
        }
        
        try {
            // Generate unique job ID
            int64_t jobId = jobIdCounter_.fetch_add(1);
            
            // Create message: jobId|data
            std::string message = std::to_string(jobId) + "|" + data;
            
            // Send message
            zmq::message_t zmqMsg(message.size());
            memcpy(zmqMsg.data(), message.c_str(), message.size());
            socket_->send(zmqMsg, zmq::send_flags::none);
            
            return jobId;
            
        } catch (const zmq::error_t& e) {
            std::cerr << "[MessageQueue] Send error: " << e.what() << std::endl;
            return -1;
        }
    }
    
    std::string reserve(int timeoutMs) {
        std::lock_guard<std::mutex> lock(mutex_);
        
        if (!connected_ || isProducer_) {
            std::cerr << "[MessageQueue] Not connected as consumer" << std::endl;
            return "";
        }
        
        try {
            // Set receive timeout
            if (timeoutMs > 0) {
                socket_->set(zmq::sockopt::rcvtimeo, timeoutMs);
            }
            
            zmq::message_t message;
            auto result = socket_->recv(message, zmq::recv_flags::none);
            
            if (!result) {
                return ""; // Timeout or error
            }
            
            std::string data(static_cast<char*>(message.data()), message.size());
            
            // Parse: jobId|taskData
            size_t pos = data.find('|');
            if (pos != std::string::npos) {
                std::string jobIdStr = data.substr(0, pos);
                std::string taskData = data.substr(pos + 1);
                
                lastJobId_.store(std::stoll(jobIdStr));
                return taskData;
            }
            
            return data;
            
        } catch (const zmq::error_t& e) {
            if (e.num() != EAGAIN) { // EAGAIN is timeout, not an error
                std::cerr << "[MessageQueue] Receive error: " << e.what() << std::endl;
            }
            return "";
        }
    }
};

MessageQueue::MessageQueue(const std::string& endpoint, const std::string& queueName)
    : impl_(std::make_unique<Impl>(endpoint, queueName)),
      host_(""),
      port_(0),
      tubeName_(queueName),
      lastJobId_(-1) {
}

MessageQueue::~MessageQueue() {
    disconnect();
}

bool MessageQueue::connect() {
    // Auto-detect mode based on endpoint
    // If endpoint contains "bind", use as producer, otherwise consumer
    // For simplicity, we'll determine at put/reserve time
    return true;
}

void MessageQueue::disconnect() {
    impl_->disconnect();
}

int64_t MessageQueue::put(const std::string& data, int priority, int delay, int ttr) {
    // Ensure connected as producer
    if (!impl_->connected_) {
        impl_->connect(true); // true = producer
    }
    
    // Note: ZeroMQ PUSH/PULL doesn't support priority natively
    // For MVP, we ignore priority, delay, and ttr
    return impl_->put(data);
}

std::string MessageQueue::reserve(int timeout) {
    // Ensure connected as consumer
    if (!impl_->connected_) {
        impl_->connect(false); // false = consumer
    }
    
    // Convert timeout from seconds to milliseconds
    int timeoutMs = (timeout == 0) ? -1 : timeout * 1000;
    
    std::string data = impl_->reserve(timeoutMs);
    lastJobId_ = impl_->lastJobId_.load();
    return data;
}

int64_t MessageQueue::getLastJobId() const {
    return impl_->lastJobId_.load();
}

bool MessageQueue::deleteJob(int64_t jobId) {
    // In ZeroMQ PUSH/PULL, messages are automatically removed after receive
    // This is a no-op for compatibility
    return true;
}

bool MessageQueue::release(int64_t jobId, int priority, int delay) {
    // Not implemented in simple ZeroMQ version
    // Would require additional retry queue
    std::cerr << "[MessageQueue] release() not supported in ZeroMQ simple mode" << std::endl;
    return false;
}

bool MessageQueue::bury(int64_t jobId) {
    // Not implemented in simple ZeroMQ version
    std::cerr << "[MessageQueue] bury() not supported in ZeroMQ simple mode" << std::endl;
    return false;
}

MessageQueue::Stats MessageQueue::getStats() const {
    // Not supported in simple ZeroMQ version
    return Stats{0, 0, 0, 0, 0};
}

size_t MessageQueue::size() const {
    // Not supported in simple ZeroMQ version
    return 0;
}

} // namespace simulation
