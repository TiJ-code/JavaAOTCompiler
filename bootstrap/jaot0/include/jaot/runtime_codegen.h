#pragma once

#include "types.h"
#include "jaot/machine.h"

namespace JAOT {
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
        StringEquals,
        NullDereference,
    };

    struct RuntimeIntrinsicInfo {
        RuntimeIntrinsic intrinsic;
        std::string_view sourceName;
        std::string_view symbol;
        TypeRef returnType;
        std::vector<TypeRef> parameterTypes;
    };

    const RuntimeIntrinsicInfo *findRuntimeIntrinsic(std::string_view sourceName);

    const RuntimeIntrinsicInfo &runtimeIntrinsic(RuntimeIntrinsic intrinsic);

    class RuntimeEmitter {
    public:
        explicit RuntimeEmitter(Machine &machine);

        [[nodiscard]] ValueLocation allocate(std::size_t size) const;
        void print(ValueLocation value, std::string_view name) const;
        void failNullDereference() const;

        [[nodiscard]] ValueLocation allocateArray(ValueLocation length, std::size_t elementSize) const;
        [[nodiscard]] ValueLocation arrayElement(ValueLocation array, ValueLocation index, std::size_t elementSize) const;

        [[nodiscard]] ValueLocation concatenateStrings(ValueLocation left, ValueLocation right) const;

    private:
        Machine &machine_;
    };
}
