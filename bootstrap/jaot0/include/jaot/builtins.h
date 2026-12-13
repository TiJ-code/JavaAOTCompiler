#pragma once
#include <array>
#include <string_view>

#include "types.h"

namespace JAOT {
    struct BuiltinInfo {
        std::string_view name;
        TypeRef returnType;
        std::vector<TypeRef> parameterTypes;
    };

    inline const BuiltinInfo *findBuiltin(const std::string_view name) {
        static const std::array<BuiltinInfo, 7> builtins = {{
            {
                .name = "printChar",
                .returnType = primitiveType(Type::Void),
                .parameterTypes = {primitiveType(Type::Char)}
            },
            {
                .name = "printByte",
                .returnType = primitiveType(Type::Void),
                .parameterTypes = {primitiveType(Type::Byte)}
            },
            {
                .name = "printShort",
                .returnType = primitiveType(Type::Void),
                .parameterTypes = {primitiveType(Type::Short)}
            },
            {
                .name = "printInt",
                .returnType = primitiveType(Type::Void),
                .parameterTypes = {primitiveType(Type::Int)}
            },
            {
                .name = "printLong",
                .returnType = primitiveType(Type::Void),
                .parameterTypes = {primitiveType(Type::Long)}
            },
            {
                .name = "printBool",
                .returnType = primitiveType(Type::Void),
                .parameterTypes = {primitiveType(Type::Boolean)}
            },
            {
                .name = "printString",
                .returnType = primitiveType(Type::Void),
                .parameterTypes = {primitiveType(Type::String)}
            }
        }};

        for (const BuiltinInfo &builtin : builtins) {
            if (builtin.name == name) {
                return &builtin;
            }
        }

        return nullptr;
    }
}
