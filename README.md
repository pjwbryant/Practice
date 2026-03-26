# C 练习项目

一些用于学习 C 语言网络编程和系统编程的小 demo。

## 项目列表

### parseDNS
手动构造 DNS 查询报文，向 Google 公共 DNS（8.8.8.8）发送 UDP 请求，解析并打印 A 记录和 CNAME 记录。演示了 DNS 协议报文结构、UDP socket 编程以及网络字节序处理。

```bash
gcc -o parseDNS parseDNS.c
./parseDNS www.google.com
```

### testFlush
演示 `fflush(stdout)` 对终端输出的影响。通过一个进度条动画对比有无 `fflush` 时的行为差异——有 `fflush` 时进度实时刷新，没有时内容憋在缓冲区直到程序结束才一次性输出。

```bash
gcc -o testFlush testFlush.c
./testFlush
```
