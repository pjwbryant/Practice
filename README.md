# C/C++ 练习项目

一些用于学习 C/C++ 网络编程、系统编程和并发编程的小 demo。

## 项目列表

### parseDNS
手动构造 DNS 查询报文，向 Google 公共 DNS（8.8.8.8）发送 UDP 请求，解析并打印 A 记录和 CNAME 记录。演示了 DNS 协议报文结构、UDP socket 编程以及网络字节序处理。

```bash
gcc -o parseDNS parseDNS.c
./parseDNS www.google.com
```

### testFlush
演示 `fflush(stdout)` 对终端输出的影响。通过进度条动画对比有无 `fflush` 时的行为差异——有 `fflush` 时进度实时刷新，没有时内容憋在缓冲区直到程序结束才一次性输出。

```bash
gcc -o testFlush testFlush.c
./testFlush
```

### ringBuffer
用 C++ 模板实现的环形缓冲区，支持泛型、固定容量、push/pop、批量读写和环绕特性演示。

```bash
g++ -o ringBuffer ringBuffer.cpp
./ringBuffer
```

### producer_consumer
多线程生产者-消费者模型，使用 `std::mutex` + `std::condition_variable` 实现带内存上限的阻塞队列。生产者速度快于消费者，演示背压（backpressure）机制。

```bash
g++ -std=c++17 -pthread -o producer_consumer producer_comsumer.cpp
./producer_consumer
```

### virtualFunc
用纯 C 模拟 C++ 虚函数机制。手动定义虚函数表（VTable）和虚指针（vptr），实现基类 `Animal` 与派生类 `Dog`、`Cat` 的多态调用，演示动态决议的底层原理。

```bash
gcc -o virtualFunc virtualFunc.c
./virtualFunc
```
