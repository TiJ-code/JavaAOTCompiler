#include "type_checker_internal.h"

#include <stdexcept>

namespace JAOT::Semantic {
    TypeRef checkAccessExpression(
        const Expr &expression,
        const Scopes &scopes,
        const InitializedSymbols &initialized,
        const AnalysisContext &context,
        const std::string &currentClass
    ) {
        switch (expression.kind) {
            case ExprKind::Variable: {
                const Symbol *symbol = findSymbol(scopes, expression.name);
                if (symbol == nullptr) {
                    semanticError(
                        expression.location,
                        "unknown variable: " + expression.name
                    );
                }
                if (!initialized.contains(symbol->id)) {
                    semanticError(
                        expression.location,
                        "variable used before initialization: " +
                        expression.name
                    );
                }
                return symbol->type;
            }

            case ExprKind::FieldAccess: {
                if (!expression.left) {
                    semanticError(
                        expression.location,
                        "incomplete field access"
                    );
                }

                const TypeRef receiverType = TypeChecker::checkExpression(
                    *expression.left,
                    scopes,
                    initialized,
                    context,
                    currentClass
                );

                if (isStringType(receiverType) &&
                    expression.name == "length") {
                    return primitiveType(Type::Int);
                }

                if (isNullType(receiverType)) {
                    semanticError(
                        expression.location,
                        "field access requires a non-null class reference"
                    );
                }

                if (!isClassReferenceType(receiverType)) {
                    semanticError(
                        expression.location,
                        "field access requires a reference receiver; "
                        "class reference required (actual: " +
                        typeName(receiverType) + ")"
                    );
                }

                const FieldInfo *field = findField(
                    context.fields,
                    receiverType.className,
                    expression.name
                );

                if (field == nullptr) {
                    semanticError(
                        expression.location,
                        "unknown field: " + expression.name
                    );
                }

                return field->type;
            }

            case ExprKind::ArrayAccess: {
                if (!expression.left || !expression.right) {
                    semanticError(
                        expression.location,
                        "incomplete array access"
                    );
                }

                const TypeRef arrayValue = TypeChecker::checkExpression(
                    *expression.left,
                    scopes,
                    initialized,
                    context,
                    currentClass
                );

                if (arrayValue.kind != Type::Array ||
                    !arrayValue.elementType) {
                    semanticError(
                        expression.location,
                        "indexing requires an array"
                    );
                }

                const TypeRef indexType = TypeChecker::checkExpression(
                    *expression.right,
                    scopes,
                    initialized,
                    context,
                    currentClass
                );

                if (!sameType(indexType, primitiveType(Type::Int))) {
                    semanticError(
                        expression.right->location,
                        "array index must have type int"
                    );
                }

                return *arrayValue.elementType;
            }

            default:
                throw std::runtime_error("invalid access expression kind");
        }
    }
} // namespace JAOT::Semantic
