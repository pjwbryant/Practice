#include <iostream>
#include <cstring>
#include <stdexcept>

template<typename T, size_t Capacity>
class RingBuffer {
public:
    RingBuffer() : head_(0), tail_(0), size_(0) {}

    // 写入数据
    bool push(const T& item) {
        if (isFull()) {
            return false;  // 缓冲区已满
        }
        buffer_[tail_] = item;
        tail_ = (tail_ + 1) % Capacity;
        size_++;
        return true;
    }

    // 读取数据
    bool pop(T& item) {
        if (isEmpty()) {
            return false;  // 缓冲区为空
        }
        item = buffer_[head_];
        head_ = (head_ + 1) % Capacity;
        size_--;
        return true;
    }

    // 查看头部数据（不移除）
    bool peek(T& item) const {
        if (isEmpty()) {
            return false;
        }
        item = buffer_[head_];
        return true;
    }

    // 批量写入
    size_t write(const T* data, size_t len) {
        size_t written = 0;
        for (size_t i = 0; i < len; i++) {
            if (!push(data[i])) break;
            written++;
        }
        return written;
    }

    // 批量读取
    size_t read(T* data, size_t len) {
        size_t read_count = 0;
        for (size_t i = 0; i < len; i++) {
            if (!pop(data[i])) break;
            read_count++;
        }
        return read_count;
    }

    bool isEmpty() const { return size_ == 0; }
    bool isFull()  const { return size_ == Capacity; }
    size_t size()  const { return size_; }
    size_t capacity() const { return Capacity; }

    void clear() {
        head_ = tail_ = size_ = 0;
    }

    // 打印缓冲区状态（调试用）
    void print() const {
        std::cout << "RingBuffer [size=" << size_
                  << "/" << Capacity
                  << ", head=" << head_
                  << ", tail=" << tail_ << "] | ";
        size_t idx = head_;
        for (size_t i = 0; i < size_; i++) {
            std::cout << buffer_[idx] << " ";
            idx = (idx + 1) % Capacity;
        }
        std::cout << std::endl;
    }

private:
    T      buffer_[Capacity];
    size_t head_;    // 读指针
    size_t tail_;    // 写指针
    size_t size_;    // 当前数据量
};



int main() {
    RingBuffer<int, 5> rb;

    std::cout << "=== 基本写入/读取 ===" << std::endl;
    rb.push(1);
    rb.push(2);
    rb.push(3);
    rb.print();  // [1, 2, 3]

    int val;
    rb.pop(val);
    std::cout << "pop: " << val << std::endl;  // 1
    rb.print();  // [2, 3]

    std::cout << "\n=== 测试缓冲区满 ===" << std::endl;
    rb.push(4);
    rb.push(5);
    rb.push(6);
    rb.push(7);
    bool ret = rb.push(8);  // 满了，返回false
    std::cout << "push(8) result: " << (ret ? "OK" : "FULL") << std::endl;
    rb.print();

    std::cout << "\n=== 批量读取 ===" << std::endl;
    int buf[5];
    size_t n = rb.read(buf, 5);
    std::cout << "read " << n << " items: ";
    for (size_t i = 0; i < n; i++) {
        std::cout << buf[i] << " ";
    }
    std::cout << std::endl;

    std::cout << "\n=== 测试环绕特性 ===" << std::endl;
    RingBuffer<int, 4> rb2;
    rb2.push(10); rb2.push(20); rb2.push(30);
    rb2.pop(val); rb2.pop(val);  // 移除两个
    rb2.push(40); rb2.push(50); rb2.push(60); // 触发环绕
    rb2.print();

    return 0;
}