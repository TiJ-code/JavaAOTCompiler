#pragma once

#include "runtime_abi.h"
#include "types.h"
#include "jaot/machine.h"

namespace JAOT {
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
        [[nodiscard]] ValueLocation allocateArray(
            ValueLocation length,
            const TypeRef &elementType
        ) const;

        [[nodiscard]] ValueLocation arrayElement(
            ValueLocation array,
            ValueLocation index
        ) const;

        [[nodiscard]] ValueLocation stringLength(
            ValueLocation value
        ) const;

        [[nodiscard]] ValueLocation concatenateStrings(
            ValueLocation left,
            ValueLocation right
        ) const;

        [[nodiscard]] ValueLocation stringEquals(
            ValueLocation left,
            ValueLocation right
        ) const;

        void print(ValueLocation value, std::string_view name) const;
        void failNullDereference() const;

    private:
        Machine &machine_;
    };
}
