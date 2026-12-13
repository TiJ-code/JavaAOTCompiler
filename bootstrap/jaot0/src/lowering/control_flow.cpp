#include "lowering_context.h"

namespace JAOT {
    void LoweringContext::lowerStatement(const Stmt &statement) {
        switch (statement.kind) {
            case StmtKind::VarDecl: {
                if (statement.declaredType.kind == Type::Reference &&
                    !classNames_.contains(statement.declaredType.className)) {
                    loweringError("unknown class: " + statement.declaredType.className);
                }

                std::unique_ptr<IR::Expr> initializer;
                if (statement.expression) {
                    initializer = lowerExpression(*statement.expression);
                    requireAssignable(
                        initializer->type,
                        statement.declaredType,
                        "initializer for " + statement.name);
                }

                const IR::LocalId id = addLocal(
                    statement.name,
                    statement.declaredType,
                    false
                );

                if (initializer) {
                    IR::Statement assignment;
                    assignment.kind = IR::StatementKind::AssignLocal;
                    assignment.location = statement.location;
                    assignment.target = id;
                    assignment.expression = std::move(initializer);
                    appendStatement(std::move(assignment));
                }
                return;
            }

            case StmtKind::Assignment: {
                if (statement.assignmentTarget) {
                    IR::Statement assignment = {
                        .kind = statement.assignmentTarget->kind == ExprKind::ArrayAccess
                                    ? IR::StatementKind::AssignArray
                                    : IR::StatementKind::AssignField,
                        .location = statement.location,
                        .targetExpression = lowerExpression(*statement.assignmentTarget),
                        .expression = lowerExpression(*statement.expression)
                    };

                    requireAssignable(
                        assignment.expression->type,
                        assignment.targetExpression->type,
                        "field assignment"
                    );

                    appendStatement(std::move(assignment));

                    return;
                }

                IR::Statement assignment;
                assignment.kind = IR::StatementKind::AssignLocal;
                assignment.location = statement.location;
                assignment.target = findLocal(statement.name);
                assignment.expression = lowerExpression(*statement.expression);

                requireAssignable(
                    assignment.expression->type,
                    localType(assignment.target),
                    "assignment to " + statement.name
                );

                appendStatement(std::move(assignment));

                return;
            }

            case StmtKind::Expression: {
                IR::Statement evaluate;
                evaluate.kind = IR::StatementKind::Evaluate;
                evaluate.location = statement.location;
                evaluate.expression = lowerExpression(*statement.expression);
                appendStatement(std::move(evaluate));
                return;
            }

            case StmtKind::Return: {
                IR::Terminator &terminator = block(*currentBlock_).terminator;
                terminator.kind = IR::TerminatorKind::Return;
                terminator.location = statement.location;

                if (statement.expression) {
                    terminator.expression = lowerExpression(*statement.expression);

                    requireAssignable(
                        terminator.expression->type,
                        result_.signature.returnType,
                        "return from " + result_.signature.name
                    );
                }

                currentBlock_.reset();
                return;
            }

            case StmtKind::Break:
                if (breakTargets_.empty()) {
                    loweringError("'break' is only valid inside a while loop");
                }

                block(*currentBlock_).terminator.kind = IR::TerminatorKind::Jump;
                block(*currentBlock_).terminator.location = statement.location;
                block(*currentBlock_).terminator.target = breakTargets_.back();
                currentBlock_.reset();

                return;

            case StmtKind::Continue:
                if (continueTargets_.empty()) {
                    loweringError("'continue' is only valid inside a while loop");
                }

                block(*currentBlock_).terminator.kind = IR::TerminatorKind::Jump;
                block(*currentBlock_).terminator.location = statement.location;
                block(*currentBlock_).terminator.target = continueTargets_.back();
                currentBlock_.reset();
                return;

            case StmtKind::Block:
                lowerScopedStatements(statement.body);
                return;

            case StmtKind::If: {
                const IR::BlockId thenId = newBlock();
                const IR::BlockId elseId = statement.hasElse
                                               ? newBlock()
                                               : 0;
                const IR::BlockId mergeId = newBlock();
                const IR::BlockId falseId = statement.hasElse
                                                ? elseId
                                                : mergeId;

                IR::Terminator &branch = block(*currentBlock_).terminator;
                branch.kind = IR::TerminatorKind::Branch;
                branch.location = statement.location;
                branch.condition = lowerExpression(*statement.condition);
                branch.trueTarget = thenId;
                branch.falseTarget = falseId;

                currentBlock_ = thenId;
                lowerScopedStatements(statement.body);
                const bool thenFallsThrough = currentBlock_.has_value();

                if (thenFallsThrough) {
                    IR::Terminator &jump = block(*currentBlock_).terminator;
                    jump.kind = IR::TerminatorKind::Jump;
                    jump.target = mergeId;
                }

                bool elseFallsThrough = true;

                if (statement.hasElse) {
                    currentBlock_ = elseId;
                    lowerScopedStatements(statement.elseBody);
                    elseFallsThrough = currentBlock_.has_value();

                    if (elseFallsThrough) {
                        IR::Terminator &jump = block(*currentBlock_).terminator;
                        jump.kind = IR::TerminatorKind::Jump;
                        jump.target = mergeId;
                    }
                }

                if (thenFallsThrough || elseFallsThrough) {
                    currentBlock_ = mergeId;
                } else {
                    currentBlock_.reset();
                }
                return;
            }

            case StmtKind::While: {
                const IR::BlockId conditionId = newBlock();
                const IR::BlockId bodyId = newBlock();
                const IR::BlockId exitId = newBlock();

                IR::Terminator &entryJump = block(*currentBlock_).terminator;
                entryJump.kind = IR::TerminatorKind::Jump;
                entryJump.location = statement.location;
                entryJump.target = conditionId;

                currentBlock_ = conditionId;
                IR::Terminator &branch = block(*currentBlock_).terminator;
                branch.kind = IR::TerminatorKind::Branch;
                branch.location = statement.location;
                branch.condition = lowerExpression(*statement.condition);
                branch.trueTarget = bodyId;
                branch.falseTarget = exitId;

                breakTargets_.push_back(exitId);
                continueTargets_.push_back(conditionId);

                currentBlock_ = bodyId;
                lowerScopedStatements(statement.body);

                continueTargets_.pop_back();
                breakTargets_.pop_back();

                if (currentBlock_) {
                    IR::Terminator &backJump = block(*currentBlock_).terminator;
                    backJump.kind = IR::TerminatorKind::Jump;
                    backJump.location = statement.location;
                    backJump.target = conditionId;
                }

                currentBlock_ = exitId;
                return;
            }
        }

        loweringError("unknown statement kind");
    }
}
