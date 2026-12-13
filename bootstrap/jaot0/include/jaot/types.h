#pragma once

#include <cstddef>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "diagnostics.h"

namespace JAOT {
    enum class Type {
        Char,
        Byte,
        Short,
        Int,
        Long,
        Boolean,
        String,
        Reference,
        Array,
        Void,
    };

    struct TypeRef {
        Type kind;
        std::string className;
        std::shared_ptr<TypeRef> elementType;
    };

    struct MethodSignature {
        std::string name;
        std::string ownerClass;
        TypeRef returnType;
        std::vector<TypeRef> parameterTypes;
    };

    enum class DefaultValueKind {
        Zero,
        NullReference
    };

    inline bool isNullType(const TypeRef &type) {
        return type.kind == Type::Reference && type.className.empty();
    }

    inline std::string methodSymbol(const MethodSignature &signature) {
        if (signature.ownerClass == "Main" && signature.name == "main") {
            return "main";
        }
        return signature.ownerClass + "_" + signature.name;
    }

    inline bool isReferenceType(const TypeRef &type) {
        return type.kind == Type::Reference ||
               type.kind == Type::Array ||
               type.kind == Type::String;
    }

    inline bool isPrimitiveType(const TypeRef &type) {
        return !isReferenceType(type) && type.kind != Type::Void;
    }

    inline bool isNumericType(const TypeRef &type) {
        return type.kind == Type::Char ||
               type.kind == Type::Byte ||
               type.kind == Type::Short ||
               type.kind == Type::Int ||
               type.kind == Type::Long;
    }

    inline bool isBooleanType(const TypeRef &type) {
        return type.kind == Type::Boolean;
    }

    inline bool isStringType(const TypeRef &type) {
        return type.kind == Type::String;
    }

    inline bool isClassReferenceType(const TypeRef &type) {
        return type.kind == Type::Reference && !type.className.empty();
    }

    inline bool sameType(const TypeRef &left, const TypeRef &right) {
        if (left.kind != right.kind) {
            return false;
        }

        if (left.kind == Type::Reference) {
            return left.className == right.className;
        }

        if (left.kind == Type::Array) {
            return left.elementType &&
                   right.elementType &&
                   sameType(*left.elementType, *right.elementType);
        }

        return true;
    }

    inline bool isAssignable(const TypeRef &source, const TypeRef &target) {
        if (isNullType(source)) {
            return isReferenceType(target);
        }

        if (source.kind == Type::Reference &&
            target.kind == Type::Reference) {
            return source.className == target.className;
        }

        if (source.kind == Type::String &&
            target.kind == Type::String) {
            return true;
        }

        if (source.kind == Type::Array &&
            target.kind == Type::Array) {
            if (!source.elementType || !target.elementType) {
                return false;
            }

            return sameType(*source.elementType, *target.elementType);
        }

        return sameType(source, target);
    }

    inline std::size_t typeSize(const TypeRef &type) {
        switch (type.kind) {
            case Type::Char:
            case Type::Byte:
                return 1;

            case Type::Short:
                return 2;

            case Type::Boolean:
            case Type::Int:
                return 4;

            case Type::Long:
            case Type::Reference:
            case Type::String:
            case Type::Array:
                return 8;

            case Type::Void:
                throw std::logic_error("void has no storage size");
        }

        throw std::logic_error("unknown type has no storage size");
    }

    inline std::string typeName(const TypeRef &type) {
        switch (type.kind) {
            case Type::Char:
                return "char";

            case Type::Byte:
                return "byte";

            case Type::Int:
                return "int";

            case Type::Short:
                return "short";

            case Type::Long:
                return "long";

            case Type::String:
                return "String";

            case Type::Boolean:
                return "boolean";

            case Type::Void:
                return "void";

            case Type::Reference:
                return type.className.empty() ? "null" : type.className;

            case Type::Array:
                return type.elementType
                           ? typeName(*type.elementType) + "[]"
                           : "<invalid array type>";
        }

        return "<unknown type>";
    }

    inline DefaultValueKind defaultValueKind(const TypeRef &type) {
        if (isReferenceType(type)) {
            return DefaultValueKind::NullReference;
        }

        switch (type.kind) {
            case Type::Boolean:
            case Type::Char:
            case Type::Byte:
            case Type::Short:
            case Type::Int:
            case Type::Long:
                return DefaultValueKind::Zero;

            case Type::Void:
                throw std::logic_error("void has no default value");

            case Type::Reference:
            case Type::String:
            case Type::Array:
                return DefaultValueKind::NullReference;
        }

        throw std::logic_error("unknown type has no default value");
    }

    inline TypeRef primitiveType(const Type kind) {
        return TypeRef{kind, {}, nullptr};
    }

    inline TypeRef classType(std::string className) {
        return TypeRef{Type::Reference, std::move(className), nullptr};
    }

    inline TypeRef arrayType(TypeRef elementType) {
        return TypeRef{
            Type::Array,
            {},
            std::make_shared<TypeRef>(std::move(elementType))
        };
    }

    struct SourceLocation {
        std::size_t line = 1;
        std::size_t column = 1;
        std::size_t endLine = 1;
        std::size_t endColumn = 1;

        [[nodiscard]] SourceSpan span() const {
            return {
                .start = {
                    .line = line,
                    .column = column
                },
                .end = {
                    .line = endLine,
                    .column = endColumn
                }
            };
        }
    };
}
