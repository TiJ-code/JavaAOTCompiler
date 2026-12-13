#include "lowering_context.h"

namespace JAOT {
    void LoweringContext::appendStatement(IR::Statement statement) {
        if (!currentBlock_) {
            loweringError("statement lowered after terminated block");
        }
        block(*currentBlock_).statements.push_back(std::move(statement));
    }

    void LoweringContext::lowerStatements(const std::vector<Stmt> &statements) {
        for (const Stmt &statement: statements) {
            if (!currentBlock_) {
                return;
            }
            lowerStatement(statement);
        }
    }

    void LoweringContext::lowerScopedStatements(const std::vector<Stmt> &statements) {
        scopes_.emplace_back();
        lowerStatements(statements);
        scopes_.pop_back();
    }
}
