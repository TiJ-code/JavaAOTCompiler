#include "jaot/semantic/type_checker.h"

#include "type_checker_internal.h"

#include <stdexcept>

namespace JAOT::Semantic {
    TypeRef TypeChecker::checkExpression(
        const Expr &expression,
        const Scopes &scopes,
        const InitializedSymbols &initialized,
        const AnalysisContext &context,
        const std::string &currentClass
    ) {
        switch (expression.kind) {
            case ExprKind::Character:
            case ExprKind::String:
            case ExprKind::ByteInteger:
            case ExprKind::ShortInteger:
            case ExprKind::Integer:
            case ExprKind::LongInteger:
            case ExprKind::Boolean:
            case ExprKind::Null:
            case ExprKind::NewObject:
            case ExprKind::NewArray:
                return checkValueExpression(
                    expression, scopes, initialized, context, currentClass
                );

            case ExprKind::Variable:
            case ExprKind::FieldAccess:
            case ExprKind::ArrayAccess:
                return checkAccessExpression(
                    expression, scopes, initialized, context, currentClass
                );

            case ExprKind::Binary:
            case ExprKind::Unary:
                return checkOperatorExpression(
                    expression, scopes, initialized, context, currentClass
                );

            case ExprKind::Call:
                return checkCallExpression(
                    expression, scopes, initialized, context, currentClass
                );
        }

        throw std::runtime_error("unknown expression kind");
    }
} // namespace JAOT::Semantic
