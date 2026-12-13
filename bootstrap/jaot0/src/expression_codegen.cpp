#include "jaot/expression_codegen.h"

#include <stdexcept>
#include <utility>

#include "jaot/abi.h"

namespace JAOT {
    ExpressionLowerer::ExpressionLowerer(
        Machine &machine,
        RuntimeEmitter &runtime,
        const FrameLayout &frame,
        const std::unordered_map<std::string, MethodSignature> &methods,
        const std::unordered_map<std::string, IR::Class> &classes,
        std::string methodName
    )
        : machine_(machine),
          runtime_(runtime),
          frame_(frame),
          methods_(methods),
          classes_(classes),
          methodName_(std::move(methodName)) {
    }

    std::string ExpressionLowerer::makeLabel(std::string_view prefix) {
        return ".Ljaot_" + methodName_ + "_" +
               std::string(prefix) + "_" +
               std::to_string(labelCounter_++);
    }

    ValueLocation ExpressionLowerer::lower(
        const IR::Expr &expression
    ) {
        switch (expression.kind) {
            case IR::ExprKind::Character:
                return machine_.emitCharConstant(expression.integer);
            case IR::ExprKind::String:
                return machine_.emitStringConstant(expression.stringValue);
            case IR::ExprKind::ByteInteger:
                return machine_.emitByteConstant(expression.integer);

            case IR::ExprKind::Integer:
                return machine_.emitIntConstant(expression.integer);

            case IR::ExprKind::ShortInteger:
                return machine_.emitShortConstant(expression.integer);

            case IR::ExprKind::LongInteger:
                return machine_.emitLongConstant(expression.integer);

            case IR::ExprKind::Boolean:
                return machine_.emitBooleanConstant(expression.boolean);

            case IR::ExprKind::Null:
                return machine_.emitNull();

            case IR::ExprKind::NewObject: {
                const auto found = classes_.find(expression.className);
                if (found == classes_.end()) {
                    throw std::runtime_error(
                        "unknown class: " + expression.className);
                }

                return runtime_.allocate(found->second.size);
            }

            case IR::ExprKind::NewArray: {
                if (!expression.right) {
                    throw std::runtime_error(
                        "array allocation has no length"
                    );
                }

                const ValueLocation length = lower(*expression.right);

                return runtime_.allocateArray(
                    length,
                    expression.elementSize
                );
            }

            case IR::ExprKind::Local:
                return machine_.loadFrameSlot(
                    frame_.offset(expression.local),
                    valueKindForType(expression.type)
                );

            case IR::ExprKind::StringLength: {
                if (!expression.left) {
                    throw std::runtime_error("string length has no receiver");
                }

                const ValueLocation receiver = lower(*expression.left);
                const std::string nonNullLabel = makeLabel("string_length_nonnull");

                machine_.jumpIfNotZero(receiver, nonNullLabel);
                runtime_.failNullDereference();
                machine_.label(nonNullLabel);

                return machine_.loadMemory(receiver, 0, ValueKind::Int32);
            }

            case IR::ExprKind::FieldAccess:
                return lowerFieldAccess(expression);

            case IR::ExprKind::ArrayAccess:
                return lowerArrayAccess(expression);

            case IR::ExprKind::Unary:
                return lowerUnary(expression);

            case IR::ExprKind::Binary:
                return lowerBinary(expression);

            case IR::ExprKind::Call:
                return lowerCall(expression);
        }

        throw std::runtime_error("unknown IR expression kind");
    }

    ValueLocation ExpressionLowerer::lowerFieldAccess(
        const IR::Expr &expression
    ) {
        if (!expression.left) {
            throw std::runtime_error("incomplete IR field access");
        }

        const ValueLocation receiver = lower(*expression.left);
        const std::string nonNullLabel = makeLabel("nonnull");

        machine_.jumpIfNotZero(receiver, nonNullLabel);
        runtime_.failNullDereference();
        machine_.label(nonNullLabel);

        return machine_.loadMemory(
            receiver,
            static_cast<int>(expression.fieldOffset),
            valueKindForType(expression.type)
        );
    }

    ValueLocation ExpressionLowerer::lowerArrayAccess(
        const IR::Expr &expression
    ) {
        if (!expression.left || !expression.right) {
            throw std::runtime_error(
                "incomplete IR array access"
            );
        }

        const ValueLocation index = lower(*expression.right);
        const ValueLocation savedIndex = machine_.saveForLater(index);
        const ValueLocation array = lower(*expression.left);

        const ValueLocation address = runtime_.arrayElement(
            array,
            savedIndex,
            expression.elementSize
        );

        return machine_.loadMemory(
            address,
            0,
            valueKindForType(expression.type)
        );
    }

    ValueLocation ExpressionLowerer::lowerUnary(
        const IR::Expr &expression
    ) {
        if (!expression.operand) {
            throw std::runtime_error("incomplete IR unary expression");
        }

        lower(*expression.operand);

        if (expression.unaryOperator == "!") {
            machine_.emitUnaryNot();
            return ValueLocation::intInEax();
        }

        throw std::runtime_error(
            "unknown IR unary operator");
    }

    ValueLocation ExpressionLowerer::lowerBinary(
        const IR::Expr &expression
    ) {
        if (!expression.left || !expression.right) {
            throw std::runtime_error(
                "incomplete IR binary expression");
        }

        if (expression.binaryOperator == "&&") {
            const std::string falseLabel = makeLabel("logical_and_false");
            const std::string doneLabel = makeLabel("logical_and_done");

            const ValueLocation left = lower(*expression.left);
            machine_.jumpIfZero(left, falseLabel);

            lower(*expression.right);
            machine_.normalizeBoolean();
            machine_.jump(doneLabel);

            machine_.label(falseLabel);
            machine_.emitBooleanConstant(false);
            machine_.label(doneLabel);
            return ValueLocation::intInEax();
        }

        if (expression.binaryOperator == "||") {
            const std::string trueLabel = makeLabel("logical_or_true");
            const std::string doneLabel = makeLabel("logical_or_done");

            const ValueLocation left = lower(*expression.left);
            machine_.jumpIfNotZero(left, trueLabel);

            lower(*expression.right);
            machine_.normalizeBoolean();
            machine_.jump(doneLabel);

            machine_.label(trueLabel);
            machine_.emitBooleanConstant(true);
            machine_.label(doneLabel);
            return ValueLocation::intInEax();
        }

        if (expression.binaryOperator == "+" &&
            expression.left->type.kind == Type::String &&
            expression.right->type.kind == Type::String) {
            const ValueLocation left = lower(*expression.left);
            machine_.push(left);

            const ValueLocation right = lower(*expression.right);
            const ValueLocation savedRight = machine_.saveForLater(right);

            const ValueLocation restoredLeft = machine_.pop(ValueKind::Reference64);

            return runtime_.concatenateStrings(
                restoredLeft,
                savedRight
            );
        }

        const ValueLocation left = lower(*expression.left);
        machine_.push(left);

        const ValueLocation right = lower(*expression.right);
        const ValueLocation savedRight = machine_.saveForLater(right);

        const ValueLocation restoredLeft = machine_.pop(left.kind);

        if ((expression.binaryOperator == "==" ||
             expression.binaryOperator == "!=") &&
            expression.left->type.kind == Type::String &&
            expression.right->type.kind == Type::String) {
            machine_.emitStringEquality(
                restoredLeft,
                savedRight,
                expression.binaryOperator == "!="
            );
            return ValueLocation::intInEax();
        }

        if (expression.binaryOperator == "+" ||
            expression.binaryOperator == "-" ||
            expression.binaryOperator == "*") {
            machine_.emitBinaryOperation(
                expression.binaryOperator,
                valueKindForType(expression.type));
            return expression.type.kind == Type::Long
                ? ValueLocation::longInRax()
                : expression.type.kind == Type::Short
                ? ValueLocation::shortInEax()
                : expression.type.kind == Type::Byte
                ? ValueLocation::byteInEax()
                : ValueLocation::intInEax();
        }

        if (expression.binaryOperator == "/") {
            machine_.emitDivision(
                methodName_,
                labelCounter_++,
                valueKindForType(expression.type));
            return expression.type.kind == Type::Long
                ? ValueLocation::longInRax()
                : expression.type.kind == Type::Short
                ? ValueLocation::shortInEax()
                : ValueLocation::intInEax();
        }

        machine_.emitComparison(
            restoredLeft,
            savedRight,
            expression.binaryOperator
        );
        return ValueLocation::intInEax();
    }

    ValueLocation ExpressionLowerer::lowerCall(
        const IR::Expr &expression
    ) {
        if (expression.callee.ownerClass == "<runtime>") {
            if (expression.arguments.size() != 1) {
                throw std::runtime_error(
                    expression.callee.name + " expects one argument");
            }

            const ValueLocation argument =
                    lower(*expression.arguments[0]);

            runtime_.print(argument, expression.callee.name);
            return ValueLocation::intInEax();
        }

        const auto method = methods_.find(
            expression.callee.ownerClass + "." +
            expression.callee.name
        );
        if (method == methods_.end()) {
            throw std::runtime_error(
                "unknown function: " +
                expression.callee.ownerClass + "." +
                expression.callee.name
            );
        }

        if (expression.arguments.size() !=
            method->second.parameterTypes.size()) {
            throw std::runtime_error(
                "function " + expression.callee.name + " expects " +
                std::to_string(method->second.parameterTypes.size()) +
                " arguments"
            );
        }

        if (expression.receiver) {
            throw std::runtime_error(
                "instance method calls are not supported by JAOT0"
            );
        }

        if (expression.arguments.size() > 6) {
            throw std::runtime_error(
                "JAOT0 functions support at most six arguments"
            );
        }

        for (const auto &argument: expression.arguments) {
            machine_.push(lower(*argument));
        }

        machine_.collectArguments(expression.arguments.size());
        machine_.call("jaot_" + methodSymbol(method->second));

        return isReferenceType(expression.type)
                   ? ValueLocation::referenceInRax()
                   : expression.type.kind == Type::Long
                   ? ValueLocation::longInRax()
                   : expression.type.kind == Type::Byte
                   ? ValueLocation::byteInEax()
                   : expression.type.kind == Type::Short
                   ? ValueLocation::shortInEax()
                   : expression.type.kind == Type::Char
                   ? ValueLocation::charInEax()
                   : ValueLocation::intInEax();
    }
} // namespace JAOT
