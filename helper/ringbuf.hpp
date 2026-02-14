#pragma once

#include <cstddef>
#include <3ds/synchronization.h>

/** 默认环形缓冲区大小：512KB，平衡内存与网络/磁盘并行吞吐 */
#define RINGBUF_DEFAULT_SIZE (512 * 1024)

/**
 * 线程安全字节环形缓冲区，用于网络线程与磁盘线程之间并行 IO。
 * 协作式线程下 push/pop 在缓冲区满/空时会 svcSleepThread(0) 让出 CPU。
 */
struct IoRingBuf {
    char* buf;
    size_t capacity;
    size_t head;
    size_t tail;
    size_t count;
    int producer_done;
    LightLock lock;
};

/** 使用预分配内存初始化，storage 长度至少 size 字节 */
void ringbuf_init(IoRingBuf* r, void* storage, size_t size);

/** 标记生产者已结束，消费者 pop 到空后将得到 0 */
void ringbuf_set_producer_done(IoRingBuf* r);

/** 将 data[0..len-1] 写入缓冲区；若满则协作式让出直到有空间 */
void ringbuf_push_yield(IoRingBuf* r, const void* data, size_t len);

/** 从缓冲区读出最多 max 字节到 out，返回实际读出长度；空且 producer_done 时返回 0；空时让出 */
size_t ringbuf_pop_yield(IoRingBuf* r, void* out, size_t max);

/** 当前缓冲区内字节数（调用方需自行加锁或仅在单线程内使用） */
size_t ringbuf_count(IoRingBuf* r);
