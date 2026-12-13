#include "jaot/optimizer.h"

#include <limits>
#include <queue>
#include <unordered_set>

namespace JAOT {
    namespace {
        bool isIntegralConstant(const IR::Expr &expression) {
            switch (expression.kind) {
                case IR::ExprKind::Integer:
                case IR::ExprKind::ByteInteger:
                case IR::ExprKind::ShortInteger:
                case IR::ExprKind::LongInteger:
                case IR::ExprKind::Character:
                    return true;

                default:
                    return false;
            }
        }

        std::int64_t constantValue(const IR::Expr &expression) {
            return expression.integer;
        }

        std::unique_ptr<IR::Expr> makeIntegerConstant(
            const IR::Expr &source,
            const std::int64_t value
        ) {
            auto result = std::make_unique<IR::Expr>();
            result->kind = source.type.kind == Type::Byte
                ? IR::ExprKind::ByteInteger
                : source.type.kind == Type::Short
                ? IR::ExprKind::ShortInteger
                : source.type.kind == Type::Long
                ? IR::ExprKind::LongInteger
                : source.type.kind == Type::Char
                ? IR::ExprKind::Character
                : IR::ExprKind::Integer;
            result->type = source.type;
            result->location = source.location;
            result->integer = value;
            return result;
        }

        std::unique_ptr<IR::Expr> makeBooleanConstant(
            const IR::Expr &source,
            const bool value
        ) {
            auto result = std::make_unique<IR::Expr>();
            result->kind = IR::ExprKind::Boolean;
            result->type = source.type;
            result->location = source.location;
            result->boolean = value;
            return result;
        }

        bool evaluateComparison(
            const std::int64_t left,
            const std::int64_t right,
            const std::string &operation
        ) {
            if (operation == "==")
                return left == right;
            if (operation == "!=")
                return left != right;
            if (operation == ">")
                return left > right;
            if (operation == "<")
                return left < right;
            if (operation == ">=")
                return left >= right;
            if (operation == "<=")
                return left <= right;

            return false;
        }

        bool canFoldArithmetic(
            const std::int64_t left,
            const std::int64_t right,
            const std::string &operation
        ) {
            if (operation == "/" &&
                (right == 0 ||
                 (left == std::numeric_limits<std::int64_t>::min() &&
                  right == -1))) {
                return false;
            }

            if (operation == "+") {
                std::int64_t result = 0;
                return !__builtin_add_overflow(left, right, &result);
            } else if (operation == "-") {
                std::int64_t result = 0;
                return !__builtin_sub_overflow(left, right, &result);
            } else if (operation == "*") {
                std::int64_t result = 0;
                return !__builtin_mul_overflow(left, right, &result);
            } else if (operation == "/") {
                return true;
            } else {
                return false;
            }
        }

        std::unique_ptr<IR::Expr> foldExpression(
            std::unique_ptr<IR::Expr> expression
        ) {
            if (!expression) {
                return nullptr;
            }

            if (expression->left) {
                expression->left = foldExpression(std::move(expression->left));
            }

            if (expression->right) {
                expression->right = foldExpression(std::move(expression->right));
            }

            if (expression->operand) {
                expression->operand = foldExpression(std::move(expression->operand));
            }

            if (expression->receiver) {
                expression->receiver = foldExpression(std::move(expression->receiver));
            }

            for (auto &arg : expression->arguments) {
                arg = foldExpression(std::move(arg));
            }

            if (expression->kind == IR::ExprKind::Unary && expression->operand &&
                expression->unaryOperator == "!" &&
                expression->operand->kind == IR::ExprKind::Boolean) {
                return makeBooleanConstant(*expression, !expression->operand->boolean);
            }

            if (expression->kind != IR::ExprKind::Binary ||
                !expression->left ||
                !expression->right) {
                return expression;
            }

            const IR::Expr &left = *expression->left;
            const IR::Expr &right = *expression->right;
            const std::string &operation = expression->binaryOperator;

            if (operation == "&&" &&
                left.kind == IR::ExprKind::Boolean) {
                if (!left.boolean) {
                    return makeBooleanConstant(*expression, false);
                }

                if (right.kind == IR::ExprKind::Boolean) {
                    return makeBooleanConstant(
                        *expression,
                        right.boolean
                    );
                }
            }

            if (operation == "||" &&
                left.kind == IR::ExprKind::Boolean) {
                if (left.boolean) {
                    return makeBooleanConstant(*expression, true);
                }

                if (right.kind == IR::ExprKind::Boolean) {
                    return makeBooleanConstant(
                        *expression,
                        right.boolean
                    );
                }
            }

            if (left.kind == IR::ExprKind::Null &&
                right.kind == IR::ExprKind::Null &&
                (operation == "==" || operation == "!=")) {
                return makeBooleanConstant(
                    *expression,
                    operation == "=="
                );
            }

            if (!isIntegralConstant(left) || !isIntegralConstant(right)) {
                return expression;
            }

            const std::int64_t leftValue = constantValue(left);
            const std::int64_t rightValue = constantValue(right);

            if ((operation == "==" || operation == "!=" ||
                 operation == "<" || operation == "<=" ||
                 operation == ">" || operation == ">=")) {
                return makeBooleanConstant(
                    *expression,
                    evaluateComparison(
                        leftValue,
                        rightValue,
                        operation
                    )
                );
            }

            if (!canFoldArithmetic(leftValue, rightValue, operation)) {
                return expression;
            }

            if (operation == "+" || operation == "-" || operation == "*" || operation == "/") {
                std::int64_t result = 0;

                if (operation == "+") {
                    result = leftValue + rightValue;
                } else if (operation == "-") {
                    result = leftValue - rightValue;
                } else if (operation == "*") {
                    result = leftValue * rightValue;
                } else {
                    result = leftValue / rightValue;
                }

                return makeIntegerConstant(*expression, result);
            }

            return expression;
        }

        void foldStatement(IR::Statement &statement) {
            if (statement.targetExpression) {
                statement.targetExpression = foldExpression(std::move(statement.targetExpression));
            }

            if (statement.expression) {
                statement.expression = foldExpression(std::move(statement.expression));
            }
        }

        void foldTerminator(IR::Terminator &terminator) {
            if (terminator.condition) {
                terminator.condition = foldExpression(std::move(terminator.condition));
            }

            if (terminator.expression) {
                terminator.expression = foldExpression(std::move(terminator.expression));
            }
        }

        bool isConstantTrue(const IR::Expr &expression) {
            return expression.kind == IR::ExprKind::Boolean && expression.boolean;
        }

        bool isConstantFalse(const IR::Expr &expression) {
            return expression.kind == IR::ExprKind::Boolean && !expression.boolean;
        }

        void addSuccessors(const IR::BasicBlock &block, std::vector<IR::BlockId> &successors) {
            switch (block.terminator.kind) {
                case IR::TerminatorKind::Jump:
                    successors.push_back(block.terminator.target);
                    return;

                case IR::TerminatorKind::Branch:
                    successors.push_back(block.terminator.trueTarget);
                    successors.push_back(block.terminator.falseTarget);
                    return;

                case IR::TerminatorKind::Return:
                    return;
            }
        }
    }

    void Optimizer::optimize(IR::Program &program) const {
        for (IR::Method &method : program.methods) {
            optimizeMethod(method);
        }
    }

    void Optimizer::optimizeMethod(IR::Method &method) const {
        foldExpressions(method);
        simplifyControlFlow(method);
        eliminateDeadBlocks(method);
        simplifyControlFlow(method);
    }

    void Optimizer::foldExpressions(IR::Method &method) const {
        for (IR::BasicBlock &block : method.blocks) {
            for (IR::Statement &statement : block.statements) {
                foldStatement(statement);
            }

            foldTerminator(block.terminator);
        }
    }

    void Optimizer::simplifyControlFlow(IR::Method &method) const {
        for (IR::BasicBlock &block : method.blocks) {
            IR::Terminator &terminator = block.terminator;

            if (terminator.kind != IR::TerminatorKind::Branch || !terminator.condition) {
                continue;
            }

            if (isConstantTrue(*terminator.condition)) {
                terminator.kind = IR::TerminatorKind::Jump;
                terminator.target = terminator.trueTarget;
                terminator.condition.reset();
                continue;
            }

            if (isConstantFalse(*terminator.condition)) {
                terminator.kind = IR::TerminatorKind::Jump;
                terminator.target = terminator.falseTarget;
                terminator.condition.reset();
                continue;
            }
        }

        for (IR::BasicBlock &block : method.blocks) {
            if (block.terminator.kind != IR::TerminatorKind::Jump) {
                continue;
            }

            IR::BlockId target = block.terminator.target;

            while (target < method.blocks.size() &&
                method.blocks[target].statements.empty() &&
                method.blocks[target].terminator.kind == IR::TerminatorKind::Jump &&
                method.blocks[target].terminator.target != target) {
                target = method.blocks[target].terminator.target;
            }

            block.terminator.target = target;
        }
    }

    void Optimizer::eliminateDeadBlocks(IR::Method &method) const {
        if (method.blocks.empty()) {
            return;
        }

        std::unordered_set<IR::BlockId> reachable;
        std::queue<IR::BlockId> pending;
        pending.push(0);

        while (!pending.empty()) {
            const IR::BlockId id = pending.front();
            pending.pop();

            if (id >= method.blocks.size() || !reachable.insert(id).second) {
                continue;
            }

            std::vector<IR::BlockId> successors;
            addSuccessors(method.blocks[id], successors);

            for (const IR::BlockId successor : successors) {
                pending.push(successor);
            }
        }

        std::vector<IR::BasicBlock> compacted;
        compacted.reserve(reachable.size());

        std::vector<IR::BlockId> remap(method.blocks.size());
        std::ranges::fill(remap, 0);

        for (IR::BasicBlock &block : method.blocks) {
            if (!reachable.contains(block.id)) {
                continue;
            }

            remap[block.id] =
                static_cast<IR::BlockId>(compacted.size());

            block.id = remap[block.id];
            compacted.push_back(std::move(block));
        }

        for (IR::BasicBlock &block : compacted) {
            switch (block.terminator.kind) {
                case IR::TerminatorKind::Jump:
                    block.terminator.target =
                        remap[block.terminator.target];
                    break;

                case IR::TerminatorKind::Branch:
                    block.terminator.trueTarget =
                        remap[block.terminator.trueTarget];
                    block.terminator.falseTarget =
                        remap[block.terminator.falseTarget];
                    break;

                case IR::TerminatorKind::Return:
                    break;
            }
        }

        method.blocks = std::move(compacted);
    }
}
