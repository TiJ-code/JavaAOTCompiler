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

    std::unique_ptr<JAOT::IR::Expr> boolean(
        const bool value
    ) {
        auto expression = std::make_unique<JAOT::IR::Expr>();
        expression->kind = JAOT::IR::ExprKind::Boolean;
        expression->type = JAOT::primitiveType(JAOT::Type::Boolean);
        expression->boolean = value;
        return expression;
    }

    JAOT::IR::BasicBlock jumpBlock(
        const JAOT::IR::BlockId id,
        const JAOT::IR::BlockId target
    ) {
        JAOT::IR::BasicBlock block;
        block.id = id;
        block.terminator.kind = JAOT::IR::TerminatorKind::Jump;
        block.terminator.target = target;
        return block;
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

    JAOT::IR::Method ifMethod;
    ifMethod.signature.returnType =
        JAOT::primitiveType(JAOT::Type::Void);

    JAOT::IR::BasicBlock ifEntry;
    ifEntry.id = 0;
    ifEntry.terminator.kind = JAOT::IR::TerminatorKind::Branch;
    ifEntry.terminator.condition = boolean(true);
    ifEntry.terminator.trueTarget = 1;
    ifEntry.terminator.falseTarget = 2;

    ifMethod.blocks.push_back(std::move(ifEntry));
    JAOT::IR::BasicBlock ifThen = jumpBlock(1, 3);
    ifThen.statements.push_back({
        .kind = JAOT::IR::StatementKind::Evaluate,
        .expression = integer(1)
    });
    ifMethod.blocks.push_back(std::move(ifThen));

    JAOT::IR::BasicBlock ifElse = jumpBlock(2, 3);
    ifElse.statements.push_back({
        .kind = JAOT::IR::StatementKind::Evaluate,
        .expression = integer(2)
    });
    ifMethod.blocks.push_back(std::move(ifElse));

    JAOT::IR::BasicBlock ifMerge;
    ifMerge.id = 3;
    ifMerge.terminator.kind = JAOT::IR::TerminatorKind::Return;

    ifMethod.blocks.push_back(std::move(ifMerge));

    JAOT::IR::Program ifProgram;
    ifProgram.methods.push_back(std::move(ifMethod));
    optimizer.optimize(ifProgram);

    assert(ifProgram.methods[0].blocks.size() == 3);
    assert(ifProgram.methods[0].blocks[0].terminator.kind ==
           JAOT::IR::TerminatorKind::Jump);
    assert(ifProgram.methods[0].blocks[0].terminator.target == 1);
    assert(ifProgram.methods[0].blocks[1].terminator.kind ==
           JAOT::IR::TerminatorKind::Jump);
    assert(ifProgram.methods[0].blocks[1].terminator.target == 2);

    JAOT::IR::Method whileMethod;
    whileMethod.signature.returnType =
        JAOT::primitiveType(JAOT::Type::Void);

    whileMethod.blocks.push_back(jumpBlock(0, 1));

    JAOT::IR::BasicBlock whileCondition;
    whileCondition.id = 1;
    whileCondition.terminator.kind =
        JAOT::IR::TerminatorKind::Branch;
    whileCondition.terminator.condition = boolean(false);
    whileCondition.terminator.trueTarget = 2;
    whileCondition.terminator.falseTarget = 3;
    whileMethod.blocks.push_back(std::move(whileCondition));

    whileMethod.blocks.push_back(jumpBlock(2, 1));

    JAOT::IR::BasicBlock whileExit;
    whileExit.id = 3;
    whileExit.terminator.kind = JAOT::IR::TerminatorKind::Return;
    whileMethod.blocks.push_back(std::move(whileExit));

    JAOT::IR::Program whileProgram;
    whileProgram.methods.push_back(std::move(whileMethod));
    optimizer.optimize(whileProgram);

    assert(whileProgram.methods[0].blocks.size() == 2);
    assert(whileProgram.methods[0].blocks[0].id == 0);
    assert(whileProgram.methods[0].blocks[1].id == 1);

    return 0;
}
