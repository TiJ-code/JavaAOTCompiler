#include "type_checker_internal.h"

#include <stdexcept>

namespace JAOT::Semantic {
    TypeRef checkOperatorExpression(
        const Expr &expression,
        const Scopes &scopes,
        const InitializedSymbols &initialized,
        const AnalysisContext &context,
        const std::string &currentClass
    ) {
        if (expression.kind == ExprKind::Unary) {
            if (!expression.operand) {
                semanticError(
                    expression.location,
                    "incomplete unary expression"
                );
            }

            const TypeRef operandType = TypeChecker::checkExpression(
                *expression.operand,
                scopes,
                initialized,
                context,
                currentClass
            );

            if (!isBooleanType(operandType)) {
                semanticError(
                    expression.location,
                    "logical negation requires a boolean operand "
                    "(actual: " + typeName(operandType) + ")"
                );
            }

            return primitiveType(Type::Boolean);
        }

        const TypeRef left = TypeChecker::checkExpression(
            *expression.left,
            scopes,
            initialized,
            context,
            currentClass
        );
        const TypeRef right = TypeChecker::checkExpression(
            *expression.right,
            scopes,
            initialized,
            context,
            currentClass
        );

        if (expression.op == "+" &&
            isStringType(left) &&
            isStringType(right)) {
            return primitiveType(Type::String);
        }

        if (expression.op == "+" ||
            expression.op == "-" ||
            expression.op == "*" ||
            expression.op == "/") {
            if (!sameType(left, right) || !isNumericType(left)) {
                semanticError(
                    expression.location,
                    "arithmetic operands must have type int "
                    "(left: " + typeName(left) +
                    ", right: " + typeName(right) + ")"
                );
            }
            return primitiveType(left.kind);
        }

        if (expression.op == "<" ||
            expression.op == "<=" ||
            expression.op == ">" ||
            expression.op == ">=") {
            if (!sameType(left, right) || !isNumericType(left)) {
                semanticError(
                    expression.location,
                    "relational operands must have type int "
                    "(left: " + typeName(left) +
                    ", right: " + typeName(right) + ")"
                );
            }
            return primitiveType(Type::Boolean);
        }

        if (expression.op == "==" || expression.op == "!=") {
            const bool leftReference = isReferenceType(left);
            const bool rightReference = isReferenceType(right);

            if (leftReference || rightReference) {
                if (!leftReference ||
                    !rightReference ||
                    (!isAssignable(left, right) &&
                     !isAssignable(right, left))) {
                    semanticError(
                        expression.location,
                        "equality operands must have compatible "
                        "reference types (left: " +
                        typeName(left) +
                        ", right: " +
                        typeName(right) + ")"
                    );
                }
            } else if (!sameType(left, right)) {
                semanticError(
                    expression.location,
                    "equality operands must have the same value type "
                    "(left: " + typeName(left) +
                    ", right: " + typeName(right) + ")"
                );
            }

            return primitiveType(Type::Boolean);
        }

        if (expression.op == "&&" || expression.op == "||") {
            if (!isBooleanType(left) || !isBooleanType(right)) {
                semanticError(
                    expression.location,
                    "logical operators require boolean operands "
                    "(left: " + typeName(left) +
                    ", right: " + typeName(right) + ")"
                );
            }
            return primitiveType(Type::Boolean);
        }

        semanticError(
            expression.location,
            "unknown binary operator"
        );
    }
} // namespace JAOT::Semantic
