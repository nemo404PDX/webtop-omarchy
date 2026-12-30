#ifndef CPU_FRAME_H
#define CPU_FRAME_H
#include <stddef.h>
#include <stdint.h>
#define FRAME_MAGIC 0x4652414dU
#define FRAME_VERSION 1
#define FORMAT_RGBA8 1
#define FORMAT_BGRA8 2
struct frame_info {
    uint32_t magic, version, width, height, stride, format;
    uint64_t sequence, bytes, offset;
    uint32_t expected_rgba, pattern;
};
struct frame_memory {
    int fd;
    void *pixels;
    size_t capacity;
};
int frame_alloc(struct frame_memory *m, size_t bytes, size_t alignment);
void frame_free(struct frame_memory *m);
int frame_send(int sock, const struct frame_info *info, int fd);
int frame_recv(int sock, struct frame_info *info);
int frame_validate(int fd, const struct frame_info *info);
#endif
