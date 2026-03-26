#include <iostream>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <queue>
#include <string>
#include <atomic>
#include <chrono>
#include <random>
#include <cstring>

// ============================================================
//  消息结构
// ============================================================
struct Message {
    uint32_t    id;
    std::string data;
    size_t      size;   // 消息占用字节数

    Message(uint32_t id, std::string data)
        : id(id)
        , data(std::move(data))
        , size(0)
    {
        // 计算实际内存占用
        size = sizeof(Message) + this->data.capacity();
    }
};

// ============================================================
//  线程安全的消息队列（内存上限控制）
// ============================================================
class BoundedMemoryQueue {
public:
    explicit BoundedMemoryQueue(size_t maxBytes)
        : maxBytes_(maxBytes)
        , usedBytes_(0)
        , stopped_(false)
    {}

    // --------------------------------------------------------
    // 生产者调用: 放入消息
    // 内存满时阻塞，直到有空间或停止
    // --------------------------------------------------------
    bool push(Message msg) {
        std::unique_lock<std::mutex> lock(mutex_);

        // 内存满 → 等待消费者释放空间
        notFull_.wait(lock, [this, &msg] {
            return stopped_ || (usedBytes_ + msg.size <= maxBytes_);
        });

        if (stopped_) return false;

        usedBytes_ += msg.size;
        queue_.push(std::move(msg));

        std::cout << "[Queue] push msg#" << queue_.back().id
                  << "  used=" << usedBytes_ / 1024 / 1024 << "MB"
                  << "/" << maxBytes_ / 1024 / 1024 << "MB"
                  << "  queue_size=" << queue_.size()
                  << std::endl;

        // 通知消费者有数据可取
        notEmpty_.notify_one();
        return true;
    }

    // --------------------------------------------------------
    // 消费者调用: 取出消息
    // 队列空时阻塞，直到有数据或停止
    // --------------------------------------------------------
    bool pop(Message& msg) {
        std::unique_lock<std::mutex> lock(mutex_);

        // 队列空 → 等待生产者放入数据
        notEmpty_.wait(lock, [this] {
            return stopped_ || !queue_.empty();
        });

        // 停止且队列空 → 退出
        if (stopped_ && queue_.empty()) return false;

        msg = std::move(queue_.front());
        queue_.pop();
        usedBytes_ -= msg.size;

        // 通知生产者有空间了
        notFull_.notify_one();
        return true;
    }

    // 停止队列（唤醒所有等待线程）
    void stop() {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            stopped_ = true;
        }
        notFull_.notify_all();
        notEmpty_.notify_all();
    }

    // 状态查询
    size_t usedBytes()  const { return usedBytes_; }
    size_t usedMB()     const { return usedBytes_ / 1024 / 1024; }
    size_t maxMB()      const { return maxBytes_  / 1024 / 1024; }
    bool   isStopped()  const { return stopped_; }
    size_t queueSize() {
        std::lock_guard<std::mutex> lock(mutex_);
        return queue_.size();
    }

private:
    const size_t            maxBytes_;   // 内存上限
    size_t                  usedBytes_;  // 当前已用内存
    std::queue<Message>     queue_;      // 消息队列
    std::mutex              mutex_;      // 互斥锁
    std::condition_variable notFull_;    // 生产者等待条件（未满）
    std::condition_variable notEmpty_;   // 消费者等待条件（非空）
    std::atomic<bool>       stopped_;    // 停止标志
};


// ============================================================
//  生产者
// ============================================================
class Producer {
public:
    Producer(int id, BoundedMemoryQueue& queue, int msgCount)
        : id_(id), queue_(queue), msgCount_(msgCount) {}

    void run() {
        std::mt19937 rng(std::random_device{}());

        // 消息大小: 随机 1MB ~ 20MB
        std::uniform_int_distribution<size_t> sizeDist(
            1 * 1024 * 1024,
            20 * 1024 * 1024
        );

        for (int i = 0; i < msgCount_; i++) {
            size_t msgSize = sizeDist(rng);

            // 构造消息内容
            std::string data(msgSize, 'A' + (i % 26));
            uint32_t msgId = id_ * 1000 + i;

            Message msg(msgId, std::move(data));

            std::cout << "[Producer-" << id_ << "] 准备发送 msg#"
                      << msgId
                      << " size=" << msg.size / 1024 / 1024 << "MB"
                      << std::endl;

            // 内存满时会阻塞在这里
            if (!queue_.push(std::move(msg))) {
                std::cout << "[Producer-" << id_ << "] 队列已停止，退出"
                          << std::endl;
                break;
            }

            // 模拟生产间隔
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }

        std::cout << "[Producer-" << id_ << "] 生产完毕" << std::endl;
    }

private:
    int                  id_;
    BoundedMemoryQueue&  queue_;
    int                  msgCount_;
};


// ============================================================
//  消费者
// ============================================================
class Consumer {
public:
    Consumer(int id, BoundedMemoryQueue& queue)
        : id_(id), queue_(queue), processedCount_(0) {}

    void run() {
        while (true) {
            Message msg(0, "");  // 临时占位

            // 队列空时会阻塞在这里
            if (!queue_.pop(msg)) {
                std::cout << "[Consumer-" << id_ << "] 队列停止，退出"
                          << std::endl;
                break;
            }

            // 模拟消费耗时（比生产慢，制造背压）
            std::this_thread::sleep_for(std::chrono::milliseconds(500));

            processedCount_++;
            std::cout << "[Consumer-" << id_ << "] 消费 msg#"
                      << msg.id
                      << " size=" << msg.size / 1024 / 1024 << "MB"
                      << "  已处理=" << processedCount_
                      << std::endl;
        }
    }

    int processedCount() const { return processedCount_; }

private:
    int                 id_;
    BoundedMemoryQueue& queue_;
    int                 processedCount_;
};


// ============================================================
//  主函数
// ============================================================
int main() {
    // 内存上限 100MB
    const size_t MAX_MEMORY = 100 * 1024 * 1024;

    BoundedMemoryQueue queue(MAX_MEMORY);

    // 2个生产者，每个生产10条消息
    Producer p1(1, queue, 10);
    Producer p2(2, queue, 10);

    // 2个消费者
    Consumer c1(1, queue);
    Consumer c2(2, queue);

    // 启动线程
    std::thread pt1([&p1] { p1.run(); });
    std::thread pt2([&p2] { p2.run(); });
    std::thread ct1([&c1] { c1.run(); });
    std::thread ct2([&c2] { c2.run(); });

    // 等待生产者完成
    pt1.join();
    pt2.join();

    std::cout << "\n[Main] 所有生产者完成，停止队列..." << std::endl;

    // 停止队列（消费者处理完剩余消息后退出）
    queue.stop();

    // 等待消费者完成
    ct1.join();
    ct2.join();

    std::cout << "\n[Main] 全部完成!" << std::endl;
    std::cout << "Consumer-1 处理了 " << c1.processedCount() << " 条消息" << std::endl;
    std::cout << "Consumer-2 处理了 " << c2.processedCount() << " 条消息" << std::endl;

    return 0;
}