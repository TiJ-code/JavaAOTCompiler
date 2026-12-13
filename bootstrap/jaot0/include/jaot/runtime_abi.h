#pragma once
#include <cstddef>

#include "types.h"

namespace JAOT {
    inline std::size_t runtimeArrayElementSize(const TypeRef &type) {
        return typeSize(type);
    }

    enum class RuntimeIntrinsic {
        PrintChar,
        PrintByte,
        PrintShort,
        PrintInt,
        PrintLong,
        PrintBool,
        PrintString,
        Allocate,
        AllocateArray,
        ArrayElement,
        StringLength,
        StringEquals,
        StringConcat,
        NullDereference,
    };

    constexpr std::size_t runtimeStringLengthOffset() {
        return 0;
    }

    constexpr std::size_t runtimeStringDataOffset() {
        return sizeof(std::size_t);
    }
}
