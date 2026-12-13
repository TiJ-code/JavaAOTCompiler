#pragma once
#include <cstddef>
#include <cstdint>

#ifdef __cplusplus
extern "C" {
#endif

struct JaotString {
    std::size_t length;
    const char *data;
};

void *jaot_array_allocate(std::int64_t length, std::size_t elementSize);
void *jaot_array_element(void *array, std::int64_t index, std::size_t elementSize);

[[noreturn]] void jaot_null_dereference();
[[noreturn]] void jaot_allocation_failure();
[[noreturn]] void jaot_negative_array_length();
[[noreturn]] void jaot_array_bounds_failure();

void *jaot_allocate(std::size_t size);

void jaot_print_string(const JaotString *value);
void jaot_print_char(unsigned char value);
void jaot_print_byte(signed char value);
void jaot_print_short(short value);
void jaot_print_int(int value);
void jaot_print_long(long long value);
void jaot_print_bool(int value);

int jaot_string_equals(
    const JaotString *left,
    const JaotString *right
);

JaotString *jaot_string_concat(
    const JaotString *left,
    const JaotString *right
);

#ifdef __cplusplus
}
#endif