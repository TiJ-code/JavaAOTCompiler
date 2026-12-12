#pragma once
#include "machine.h"
#include "types.h"

namespace JAOT {
    inline ValueKind valueKindForType(const TypeRef &type) {
        if (isReferenceType(type)) {
            return ValueKind::Reference64;
        }

        switch (type.kind) {
            case Type::Char:
                return ValueKind::Char8;

            case Type::Byte:
                return ValueKind::Int8;

            case Type::Short:
                return ValueKind::Int16;

            case Type::Long:
                return ValueKind::Int64;

            case Type::Boolean:
            case Type::Int:
                return ValueKind::Int32;

            case Type::Reference:
            case Type::Array:
            case Type::String:
                return ValueKind::Reference64;

            case Type::Void:
                throw std::logic_error("void has no ABI value kind");
        }

        throw std::logic_error("unknown type has no ABI value kind");
    }

    inline std::size_t abiArgumentCount() {
        return 6;
    }
}
