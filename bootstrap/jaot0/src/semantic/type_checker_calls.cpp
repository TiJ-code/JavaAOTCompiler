#include "type_checker_internal.h"

#include "jaot/builtins.h"

#include <string>

namespace JAOT::Semantic {
    TypeRef checkCallExpression(
        const Expr &expression,
        const Scopes &scopes,
        const InitializedSymbols &initialized,
        const AnalysisContext &context,
        const std::string &currentClass
    ) {
        const BuiltinInfo *builtin = findBuiltin(expression.callee);

        if (builtin != nullptr) {
            if (expression.arguments.size() !=
                builtin->parameterTypes.size()) {
                semanticError(
                    expression.location,
                    std::string(expression.callee) +
                    " expects " +
                    std::to_string(builtin->parameterTypes.size()) +
                    " argument(s)"
                );
            }

            for (std::size_t index = 0;
                 index < expression.arguments.size();
                 ++index) {
                const TypeRef argumentType = TypeChecker::checkExpression(
                    *expression.arguments[index],
                    scopes,
                    initialized,
                    context,
                    currentClass
                );

                if (!isAssignable(
                    argumentType,
                    builtin->parameterTypes[index])) {
                    semanticError(
                        expression.arguments[index]->location,
                        "argument to " +
                        std::string(expression.callee) +
                        " must have type " +
                        typeName(builtin->parameterTypes[index]) +
                        " (actual: " +
                        typeName(argumentType) + ")"
                    );
                }
            }

            return builtin->returnType;
        }

        const MethodSignature *callee = findMethod(
            context.methods,
            currentClass,
            expression
        );
        const std::string methodName =
                methodDisplayName(currentClass, expression);

        if (callee == nullptr) {
            semanticError(
                expression.location,
                "unknown function: " + methodName +
                " (unknown method)"
            );
        }

        if (expression.arguments.size() !=
            callee->parameterTypes.size()) {
            semanticError(
                expression.location,
                "method " + methodName + " expects " +
                std::to_string(callee->parameterTypes.size()) +
                " arguments, got " +
                std::to_string(expression.arguments.size())
            );
        }

        for (std::size_t index = 0;
             index < expression.arguments.size();
             ++index) {
            const TypeRef argumentType = TypeChecker::checkExpression(
                *expression.arguments[index],
                scopes,
                initialized,
                context,
                currentClass
            );
            const TypeRef &parameter = callee->parameterTypes[index];

            if (!isAssignable(argumentType, parameter)) {
                semanticError(
                    expression.arguments[index]->location,
                    "argument " + std::to_string(index) +
                    " type does not match parameter for method " +
                    methodName + " (expected: " +
                    typeName(parameter) + ", actual: " +
                    typeName(argumentType) + ")"
                );
            }
        }

        return callee->returnType;
    }
} // namespace JAOT::Semantic
