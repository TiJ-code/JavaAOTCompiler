#include "jaot/optimizer.h"

#include <cassert>

namespace {
    std::unique_ptr<JAOT::IR::Expr> integer(
        const std::int64_t value
    ) {
        auto expression = std::make_unique<JAOT::IR::Expr>();
        expression->kind = JAOT::IR::ExprKind::Integer;
        expression->type = JAOT::primitiveType(JAOT::Type::Int);
        expression->integer = value;
        return expression;
    }

    std::unique_ptr<JAOT::IR::Expr> binary(
        const char *operation,
        std::unique_ptr<JAOT::IR::Expr> left,
        std::unique_ptr<JAOT::IR::Expr> right
    ) {
        auto expression = std::make_unique<JAOT::IR::Expr>();
        expression->kind = JAOT::IR::ExprKind::Binary;
        expression->type = JAOT::primitiveType(JAOT::Type::Int);
        expression->binaryOperator = operation;
        expression->left = std::move(left);
        expression->right = std::move(right);
        return expression;
    }
}

int main() {
    JAOT::IR::Program program;

    JAOT::IR::Method method;
    method.signature.returnType = JAOT::primitiveType(JAOT::Type::Int);

    JAOT::IR::BasicBlock block;
    block.id = 0;
    block.terminator.kind = JAOT::IR::TerminatorKind::Return;
    block.terminator.expression = binary("+", integer(2), integer(3));

    method.blocks.push_back(std::move(block));
    program.methods.push_back(std::move(method));

    JAOT::Optimizer optimizer;
    optimizer.optimize(program);

    const JAOT::IR::Expr &result = *program.methods[0].blocks[0].terminator.expression;

    assert(result.kind == JAOT::IR::ExprKind::Integer);
    assert(result.integer == 5);

    return 0;
}
