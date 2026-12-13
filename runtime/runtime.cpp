#include "runtime.h"

#include <cstdio>

#include <cstdlib>
#include <cstring>
#include <limits>

namespace {
    [[noreturn]] void fail(const char *message) {
        std::fprintf(stderr, "JAOT runtime error: %s\n", message);
        std::abort();
    }
}

extern "C" {

[[noreturn]] void jaot_allocation_failure() {
    fail("allocation failed");
}

[[noreturn]] void jaot_negative_array_length() {
    fail("array length must not be negative");
}

[[noreturn]] void jaot_array_bounds_failure() {
    fail("array index out of bounds");
}

[[noreturn]] void jaot_null_dereference() {
    fail("null reference dereference");
}

std::int64_t jaot_string_length(const JaotString *value) {
    if (value == nullptr) {
        jaot_null_dereference();
    }

    return static_cast<std::int64_t>(value->length);
}

void *jaot_array_allocate(const std::int64_t length, const std::size_t elementSize) {
    if (length < 0) {
        jaot_negative_array_length();
    }

    if (elementSize != 1 && elementSize != 2 && elementSize != 4 && elementSize != 8) {
        fail("invalid array element size");
    }

    const auto unsignedLength = static_cast<std::uint64_t>(length);

    if (unsignedLength > (std::numeric_limits<std::size_t>::max() - sizeof(JaotArray)) / elementSize) {
        jaot_allocation_failure();
    }

    const auto arrayLength = static_cast<std::size_t>(unsignedLength);
    const std::size_t bytes = sizeof(JaotArray) + arrayLength * elementSize;

    auto *array = static_cast<JaotArray *>(std::calloc(1, bytes));

    if (array == nullptr) {
        jaot_allocation_failure();
    }

    array->length = arrayLength;
    array->elementSize = elementSize;

    return array + 1;
}

void *jaot_array_element(void *array, const std::int64_t index) {
    if (array == nullptr) {
        jaot_null_dereference();
    }

    auto *header = static_cast<JaotArray *>(array) - 1;

    if (index < 0 || static_cast<std::uint64_t>(index) >= header->length) {
        jaot_array_bounds_failure();
    }

    return header->data + static_cast<std::size_t>(index) * header->elementSize;
}


void jaot_print_string(const JaotString *value) {
    if (value == nullptr) {
        std::abort();
    }

    std::fwrite(value->data, 1, value->length, stdout);
    std::fputc('\n', stdout);
}

void jaot_print_char(const unsigned char value) {
    std::printf("%c\n", value);
}

void jaot_print_byte(const signed char value) {
    std::printf("%hhd\n", value);
}

void jaot_print_short(const short value) {
    std::printf("%hd\n", value);
}

void jaot_print_int(const int value) {
    std::printf("%d\n", value);
}

void jaot_print_long(const long long value) {
    std::printf("%lld\n", value);
}

void jaot_print_bool(const int value) {
    std::printf(value ? "true\n" : "false\n");
}

void *jaot_allocate(const std::size_t size) {
    void *memory = std::calloc(1, size == 0 ? 1 : size);
    if (memory == nullptr) {
        jaot_allocation_failure();
    }
    return memory;
}

int jaot_string_equals(
    const JaotString *left,
    const JaotString *right
) {
    if (left == nullptr || right == nullptr) {
        return left == right;
    }

    return left->length == right->length &&
        std::memcmp(left->data, right->data, left->length) == 0;
}

JaotString *jaot_string_concat(
    const JaotString *left,
    const JaotString *right
) {
    if (left == nullptr || right == nullptr) {
        jaot_null_dereference();
    }

    if (left->length > std::numeric_limits<std::size_t>::max() - right->length) {
        jaot_allocation_failure();
    }

    const std::size_t length = left->length + right->length;

    auto *result = static_cast<JaotString *>(
        jaot_allocate(sizeof(JaotString))
    );

    char *data = static_cast<char *>(
        jaot_allocate(length == 0 ? 1 : length)
    );

    if (left->length != 0) {
        std::memcpy(data, left->data, left->length);
    }

    if (right->length != 0) {
        std::memcpy(data + left->length, right->data, right->length);
    }

    result->length = length;
    result->data = data;

    return result;
}
}