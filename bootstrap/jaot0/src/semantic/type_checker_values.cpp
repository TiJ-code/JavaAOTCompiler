#include "type_checker_internal.h"

namespace JAOT::Semantic {
    TypeRef checkValueExpression(
        const Expr &expression,
        const Scopes &scopes,
        const InitializedSymbols &initialized,
        const AnalysisContext &context,
        const std::string &currentClass
    ) {
        switch (expression.kind) {
            case ExprKind::Character:
                return primitiveType(Type::Char);
            case ExprKind::String:
                return primitiveType(Type::String);
            case ExprKind::ByteInteger:
                return primitiveType(Type::Byte);
            case ExprKind::ShortInteger:
                return primitiveType(Type::Short);
            case ExprKind::Integer:
                return primitiveType(Type::Int);
            case ExprKind::LongInteger:
                return primitiveType(Type::Long);
            case ExprKind::Boolean:
                return primitiveType(Type::Boolean);
            case ExprKind::Null:
                return classType({});
            case ExprKind::NewObject:
                return classType(expression.className);
            case ExprKind::NewArray: {
                if (!expression.right) {
                    semanticError(
                        expression.location,
                        "array allocation has no length"
                    );
                }

                if (expression.arrayElementType.kind == Type::Void ||
                    expression.arrayElementType.kind == Type::Array) {
                    semanticError(
                        expression.location,
                        "invalid array element type"
                    );
                }

                const TypeRef lengthType = TypeChecker::checkExpression(
                    *expression.right,
                    scopes,
                    initialized,
                    context,
                    currentClass
                );

                if (!sameType(lengthType, primitiveType(Type::Int))) {
                    semanticError(
                        expression.right->location,
                        "array length must have type int"
                    );
                }

                return arrayType(expression.arrayElementType);
            }
            default:
                throw std::runtime_error("invalid value expression kind");
        }
    }
} // namespace JAOT::Semantic
