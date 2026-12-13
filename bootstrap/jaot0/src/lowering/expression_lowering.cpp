#include "lowering_context.h"

namespace JAOT {
    std::unique_ptr<IR::Expr> LoweringContext::lowerExpression(const Expr &expression) {
        auto lowered = std::make_unique<IR::Expr>();
        lowered->location = expression.location;

        switch (expression.kind) {
            case ExprKind::Character:
                lowered->kind = IR::ExprKind::Character;
                lowered->type = primitiveType(Type::Char);
                lowered->integer = expression.integer;
                return lowered;

            case ExprKind::String:
                lowered->kind = IR::ExprKind::String;
                lowered->type = primitiveType(Type::String);
                lowered->stringValue = expression.stringValue;
                return lowered;

            case ExprKind::ByteInteger:
                lowered->kind = IR::ExprKind::ByteInteger;
                lowered->type = primitiveType(Type::Byte);
                lowered->integer = expression.integer;
                return lowered;

            case ExprKind::Integer:
                lowered->kind = IR::ExprKind::Integer;
                lowered->type = primitiveType(Type::Int);
                lowered->integer = expression.integer;
                return lowered;

            case ExprKind::ShortInteger:
                lowered->kind = IR::ExprKind::ShortInteger;
                lowered->type = primitiveType(Type::Short);
                lowered->integer = expression.integer;
                return lowered;

            case ExprKind::LongInteger:
                lowered->kind = IR::ExprKind::LongInteger;
                lowered->type = primitiveType(Type::Long);
                lowered->integer = expression.integer;
                return lowered;

            case ExprKind::Boolean:
                lowered->kind = IR::ExprKind::Boolean;
                lowered->type = primitiveType(Type::Boolean);
                lowered->boolean = expression.boolean;
                return lowered;

            case ExprKind::Null:
                lowered->kind = IR::ExprKind::Null;
                lowered->type = classType({});
                return lowered;

            case ExprKind::NewObject:
                if (!classNames_.contains(expression.className)) {
                    loweringError(
                        "unknown class: " + expression.className);
                }
                lowered->kind = IR::ExprKind::NewObject;
                lowered->type = classType(expression.className);
                lowered->className = expression.className;
                return lowered;

            case ExprKind::NewArray:
                if (!expression.right) {
                    loweringError("array allocation has no length");
                }

                if (expression.arrayElementType.kind == Type::Void ||
                    expression.arrayElementType.kind == Type::Array) {
                    loweringError("invalid array element type");
                }

                lowered->kind = IR::ExprKind::NewArray;
                lowered->right = lowerExpression(*expression.right);

                if (!sameType(
                    lowered->right->type,
                    primitiveType(Type::Int))) {
                    loweringError("array length must have type int");
                }

                lowered->elementType = expression.arrayElementType;
                lowered->elementSize =
                        typeSize(expression.arrayElementType);
                lowered->type = TypeRef{
                    .kind = Type::Array,
                    .className = {},
                    .elementType = std::make_shared<TypeRef>(
                        expression.arrayElementType
                    )
                };
                return lowered;

            case ExprKind::Variable:
                lowered->kind = IR::ExprKind::Local;
                lowered->local = findLocal(expression.name);
                lowered->type = localType(lowered->local);
                if (lowered->type.kind == Type::Reference) {
                    lowered->className = lowered->type.className;
                }
                return lowered;

            case ExprKind::FieldAccess: {
                if (!expression.left) {
                    loweringError("incomplete field access");
                }

                lowered->left = lowerExpression(*expression.left);

                if (isStringType(lowered->left->type) &&
                    expression.name == "length") {
                    lowered->kind = IR::ExprKind::StringLength;
                    lowered->type = primitiveType(Type::Int);
                    return lowered;
                }

                lowered->kind = IR::ExprKind::FieldAccess;

                if (!isClassReferenceType(lowered->left->type)) {
                    loweringError("field receiver is not a reference");
                }

                const auto classFields =
                        classFields_.find(lowered->left->type.className);

                if (classFields == classFields_.end()) {
                    loweringError(
                        "unknown class: " +
                        lowered->left->type.className);
                }

                const auto field = std::ranges::find_if(
                    classFields->second,
                    [&expression](const IR::Field &candidate) {
                        return candidate.name == expression.name;
                    }
                );

                if (field == classFields->second.end()) {
                    loweringError(
                        "unknown field '" + expression.name +
                        "' in class " +
                        lowered->left->type.className);
                }

                lowered->fieldOffset = field->offset;
                lowered->type = field->type;
                if (lowered->type.kind == Type::Reference) {
                    lowered->className = lowered->type.className;
                }

                return lowered;
            }

            case ExprKind::ArrayAccess:
                if (!expression.left || !expression.right) {
                    loweringError("incomplete array access");
                }

                lowered->kind = IR::ExprKind::ArrayAccess;
                lowered->left =
                        lowerExpression(*expression.left);
                lowered->right =
                        lowerExpression(*expression.right);

                if (lowered->left->type.kind != Type::Array ||
                    !lowered->left->type.elementType) {
                    loweringError(
                        "array access requires an array expression"
                    );
                }

                if (!sameType(
                    lowered->right->type,
                    primitiveType(Type::Int))) {
                    loweringError(
                        "array index must have type int"
                    );
                }

                lowered->type =
                        *lowered->left->type.elementType;
                lowered->elementType = lowered->type;
                lowered->elementSize = typeSize(lowered->type);
                return lowered;

            case ExprKind::Binary:
                lowered->kind = IR::ExprKind::Binary;
                lowered->binaryOperator = expression.op;
                lowered->left = lowerExpression(*expression.left);
                lowered->right = lowerExpression(*expression.right);

                if (expression.op == "+" &&
                    isStringType(lowered->left->type) &&
                    isStringType(lowered->right->type)) {
                    lowered->type = primitiveType(Type::String);
                    return lowered;
                }

                if (expression.op == "+" || expression.op == "-" ||
                    expression.op == "*" || expression.op == "/") {
                    if (!sameType(
                            lowered->left->type,
                            lowered->right->type) ||
                        !isNumericType(lowered->left->type)) {
                        loweringError(
                            "arithmetic operators require matching numeric operands");
                    }
                }

                lowered->type =
                        expression.op == "+" || expression.op == "-" ||
                        expression.op == "*" || expression.op == "/"
                            ? primitiveType(lowered->left->type.kind)
                            : primitiveType(Type::Boolean);
                return lowered;

            case ExprKind::Unary:
                lowered->kind = IR::ExprKind::Unary;
                lowered->unaryOperator = expression.op;
                lowered->operand = lowerExpression(*expression.operand);
                if (expression.op == "!" &&
                    !isBooleanType(lowered->operand->type)) {
                    loweringError(
                        "logical negation requires a boolean operand");
                }
                lowered->type = primitiveType(Type::Boolean);
                return lowered;

            case ExprKind::Call: {
                lowered->kind = IR::ExprKind::Call;

                if (expression.callee == "printInt" ||
                    expression.callee == "printByte" ||
                    expression.callee == "printShort" ||
                    expression.callee == "printLong" ||
                    expression.callee == "printChar" ||
                    expression.callee == "printBool" ||
                    expression.callee == "printString") {
                    lowered->callee = MethodSignature{
                        .name = expression.callee,
                        .ownerClass = "<runtime>",
                        .returnType = primitiveType(Type::Void),
                        .parameterTypes = {
                            runtimePrintParameterType(expression.callee)
                        }
                    };
                } else {
                    std::string owner = currentClass_;

                    if (!expression.calleeClass.empty()) {
                        const auto receiver =
                                findLocalIfPresent(expression.calleeClass);

                        if (receiver) {
                            const TypeRef receiverType =
                                    localType(*receiver);
                            if (receiverType.kind != Type::Reference) {
                                loweringError(
                                    "call receiver is not a reference");
                            }

                            owner = receiverType.className;
                            lowered->receiver =
                                    std::make_unique<IR::Expr>();
                            lowered->receiver->kind =
                                    IR::ExprKind::Local;
                            lowered->receiver->local = *receiver;
                            lowered->receiver->type = receiverType;
                            lowered->receiver->className =
                                    receiverType.className;
                        } else if (!classNames_.contains(
                            expression.calleeClass)) {
                            loweringError(
                                "unknown call receiver: " +
                                expression.calleeClass);
                        } else {
                            owner = expression.calleeClass;
                        }
                    }

                    const auto found =
                            returnTypes_.find(owner + "." + expression.callee);
                    if (found == returnTypes_.end()) {
                        loweringError(
                            "unresolved function: " +
                            owner + "." + expression.callee);
                    }

                    lowered->callee = found->second;
                }

                for (const auto &argument: expression.arguments) {
                    lowered->arguments.push_back(
                        lowerExpression(*argument));
                }

                lowered->type = lowered->callee.returnType;

                if (lowered->callee.ownerClass != "<runtime>" &&
                    lowered->arguments.size() !=
                    lowered->callee.parameterTypes.size()) {
                    loweringError(
                        "wrong argument count for " +
                        lowered->callee.ownerClass + "." +
                        lowered->callee.name);
                }

                if (lowered->callee.ownerClass != "<runtime>") {
                    for (std::size_t i = 0;
                         i < lowered->arguments.size();
                         ++i) {
                        requireAssignable(
                            lowered->arguments[i]->type,
                            lowered->callee.parameterTypes[i],
                            lowered->callee.ownerClass + "." +
                            lowered->callee.name);
                    }
                } else {
                    requireAssignable(
                        lowered->arguments.front()->type,
                        lowered->callee.parameterTypes.front(),
                        lowered->callee.name);
                }

                if (lowered->callee.ownerClass == "<runtime>" &&
                    lowered->arguments.size() != 1) {
                    loweringError(
                        expression.callee + " expects one argument");
                }

                return lowered;
            }
        }

        loweringError("unknown expression kind");
    }
}
