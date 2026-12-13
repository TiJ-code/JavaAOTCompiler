#pragma once
#include "jaot/ir.h"
#include "jaot/parser.h"
#include "jaot/diagnostics.h"
#include <memory>
#include <optional>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace JAOT {
    using MethodReturnTypes = std::unordered_map<std::string, MethodSignature>;
    using ClassFields = std::unordered_map<std::string, std::vector<IR::Field> >;
    extern const SourceFile *diagnosticSource;

    TypeRef runtimePrintParameterType(const std::string &);

    [[noreturn]] void loweringError(const std::string &);

    class LoweringContext {
    public:
        LoweringContext(
            const MethodReturnTypes &,
            const std::unordered_set<std::string> &,
            const ClassFields &,
            const std::string &
        );

        IR::Method lower(const Method &method);

    private:
        IR::BlockId newBlock();

        IR::BasicBlock &block(IR::BlockId id);

        IR::LocalId addLocal(
            const std::string &,
            TypeRef,
            bool
        );

        [[nodiscard]] IR::LocalId findLocal(const std::string &) const;

        [[nodiscard]] TypeRef localType(IR::LocalId) const;

        [[nodiscard]] std::optional<IR::LocalId> findLocalIfPresent(const std::string &) const;

        static void requireAssignable(
            const TypeRef &,
            const TypeRef &,
            const std::string &
        );

        std::unique_ptr<IR::Expr> lowerExpression(const Expr &);

        void appendStatement(IR::Statement);

        void lowerStatements(const std::vector<Stmt> &);

        void lowerScopedStatements(const std::vector<Stmt> &);

        void lowerStatement(const Stmt &);

        const MethodReturnTypes &returnTypes_;
        const std::unordered_set<std::string> &classNames_;
        const ClassFields &classFields_;
        const std::string &currentClass_;
        IR::Method result_;
        std::vector<std::unordered_map<std::string, IR::LocalId> > scopes_;
        std::optional<IR::BlockId> currentBlock_;
        std::vector<IR::BlockId> breakTargets_;
        std::vector<IR::BlockId> continueTargets_;
    };
}
