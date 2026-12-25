// Minimal freestanding memory primitives used by Clang for struct copies.
#include <stddef.h>
void *memcpy(void *dst, const void *src, size_t n) {
    unsigned char *out = dst;
    const unsigned char *in = src;
    while (n--) *out++ = *in++;
    return dst;
}
void *memset(void *dst, int value, size_t n) {
    unsigned char *out = dst;
    while (n--) *out++ = (unsigned char)value;
    return dst;
}
