#include "jaot/runtime_codegen.h"

#include <array>
#include <stdexcept>

namespace JAOT {
    namespace {
        using namespace std::string_view_literals;

        const std::array<RuntimeIntrinsicInfo, 10> Intrinsics = {
            {
                {
                    .intrinsic = RuntimeIntrinsic::PrintChar,
                    .sourceName = "printChar"sv,
                    .symbol = "jaot_print_char"sv,
                    .returnType = primitiveType(Type::Void),
                    .parameterTypes = {primitiveType(Type::Char)}
                },
                {
                    .intrinsic = RuntimeIntrinsic::PrintByte,
                    .sourceName = "printByte"sv,
                    .symbol = "jaot_print_byte"sv,
                    .returnType = primitiveType(Type::Void),
                    .parameterTypes = {primitiveType(Type::Byte)}
                },
                {
                    .intrinsic = RuntimeIntrinsic::PrintShort,
                    .sourceName = "printShort"sv,
                    .symbol = "jaot_print_short"sv,
                    .returnType = primitiveType(Type::Void),
                    .parameterTypes = {primitiveType(Type::Short)}
                },
                {
                    .intrinsic = RuntimeIntrinsic::PrintInt,
                    .sourceName = "printInt"sv,
                    .symbol = "jaot_print_int"sv,
                    .returnType = primitiveType(Type::Void),
                    .parameterTypes = {primitiveType(Type::Int)}
                },
                {
                    .intrinsic = RuntimeIntrinsic::PrintLong,
                    .sourceName = "printLong"sv,
                    .symbol = "jaot_print_long"sv,
                    .returnType = primitiveType(Type::Void),
                    .parameterTypes = {primitiveType(Type::Long)}
                },
                {
                    .intrinsic = RuntimeIntrinsic::PrintBool,
                    .sourceName = "printBool"sv,
                    .symbol = "jaot_print_bool"sv,
                    .returnType = primitiveType(Type::Void),
                    .parameterTypes = {primitiveType(Type::Boolean)}
                },
                {
                    .intrinsic = RuntimeIntrinsic::PrintString,
                    .sourceName = "printString"sv,
                    .symbol = "jaot_print_string"sv,
                    .returnType = primitiveType(Type::Void),
                    .parameterTypes = {primitiveType(Type::String)}
                },
                {
                    .intrinsic = RuntimeIntrinsic::StringEquals,
                    .sourceName = "<string-equals>"sv,
                    .symbol = "jaot_string_equals"sv,
                    .returnType = primitiveType(Type::Boolean),
                    .parameterTypes = {
                        primitiveType(Type::String),
                        primitiveType(Type::String)
                    }
                },
                {
                    .intrinsic = RuntimeIntrinsic::StringLength,
                    .sourceName = "<string-length>"sv,
                    .symbol = "jaot_string_length"sv,
                    .returnType = primitiveType(Type::Int),
                    .parameterTypes = {primitiveType(Type::String)}
                },
                {
                    .intrinsic = RuntimeIntrinsic::StringConcat,
                    .sourceName = "<string-concat>"sv,
                    .symbol = "jaot_string_concat"sv,
                    .returnType = primitiveType(Type::String),
                    .parameterTypes = {
                        primitiveType(Type::String),
                        primitiveType(Type::String)
                    }
                }
            }
        };
    }

    const RuntimeIntrinsicInfo *findRuntimeIntrinsic(const std::string_view sourceName) {
        for (const RuntimeIntrinsicInfo &info: Intrinsics) {
            if (info.sourceName == sourceName) {
                return &info;
            }
        }

        return nullptr;
    }

    const RuntimeIntrinsicInfo &runtimeIntrinsic(const RuntimeIntrinsic intrinsic) {
        for (const RuntimeIntrinsicInfo &info: Intrinsics) {
            if (info.intrinsic == intrinsic) {
                return info;
            }
        }

        throw std::runtime_error("unknown runtime intrinsic");
    }

    RuntimeEmitter::RuntimeEmitter(Machine &machine) : machine_(machine) {
    }

    ValueLocation RuntimeEmitter::allocate(const std::size_t size) const {
        machine_.emitIntConstant(static_cast<std::int64_t>(size));
        machine_.prepareArgument(ValueLocation::intInEax(), 0);
        machine_.call("jaot_allocate");
        return ValueLocation::referenceInRax();
    }

    void RuntimeEmitter::print(const ValueLocation value, const std::string_view name) const {
        const RuntimeIntrinsicInfo *info = findRuntimeIntrinsic(name);

        if (info == nullptr) {
            throw std::runtime_error("unknown runtime intrinsic: " + std::string(name));
        }

        machine_.prepareArgument(value, 0);
        machine_.call(info->symbol);
    }

    void RuntimeEmitter::failNullDereference() const {
        machine_.call("jaot_null_dereference");
    }

    ValueLocation RuntimeEmitter::allocateArray(
        const ValueLocation length,
        const TypeRef &elementType
    ) const {
        machine_.prepareArgument(length, 0);

        machine_.emitIntConstant(
            static_cast<std::int64_t>(runtimeArrayElementSize(elementType))
        );
        machine_.prepareArgument(ValueLocation::intInEax(), 1);

        machine_.call("jaot_array_allocate");
        return ValueLocation::referenceInRax();
    }

    ValueLocation RuntimeEmitter::arrayElement(
        const ValueLocation array,
        const ValueLocation index
    ) const {
        machine_.prepareArgument(array, 0);
        machine_.prepareArgument(index, 1);
        machine_.call("jaot_array_element");

        return ValueLocation::referenceInRax();
    }

    ValueLocation RuntimeEmitter::concatenateStrings(
        const ValueLocation left,
        const ValueLocation right
    ) const {
        machine_.prepareArgument(left, 0);
        machine_.prepareArgument(right, 1);
        machine_.call("jaot_string_concat");

        return ValueLocation::referenceInRax();
    }

    ValueLocation RuntimeEmitter::stringLength(
        const ValueLocation value
    ) const {
        machine_.prepareArgument(value, 0);
        machine_.call("jaot_string_length");
        return ValueLocation::intInEax();
    }

    ValueLocation RuntimeEmitter::stringEquals(
        const ValueLocation left,
        const ValueLocation right
    ) const {
        machine_.prepareArgument(left, 0);
        machine_.prepareArgument(right, 1);
        machine_.call("jaot_string_equals");
        return ValueLocation::intInEax();
    }
}
