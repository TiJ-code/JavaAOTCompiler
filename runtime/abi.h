#pragma once
#include <cstddef>

#ifdef __cplusplus
extern "C" {
#endif

struct JaotString {
    std::size_t length;
    const char *data;
};

struct JaotArray {
    std::size_t length;
    std::size_t elementSize;
    unsigned char data[];
};

#ifdef __cplusplus
}
#endif