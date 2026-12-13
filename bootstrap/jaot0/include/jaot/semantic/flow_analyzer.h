#pragma once

#include "semantic_context.h"
#include "type_checker.h"

namespace JAOT::Semantic {
    class FlowAnalyzer {
    public:
        void analyzeMethod(
            const Method &method,
            const AnalysisContext &context,
            const std::string &currentClass
        ) const;

    private:
        FlowState analyzeStatements(
            const std::vector<Stmt> &statements,
            FlowState flow,
            Scopes &scopes,
            const Method &method,
            const AnalysisContext &context,
            std::size_t &nextSymbolId,
            const std::string &currentClass,
            std::size_t loopDepth
        ) const;

        FlowState analyzeBlock(
            const std::vector<Stmt> &statements,
            FlowState flow,
            Scopes &scopes,
            const Method &method,
            const AnalysisContext &context,
            std::size_t &nextSymbolId,
            const std::string &currentClass,
            std::size_t loopDepth
        ) const;

        FlowState analyzeStatement(
            const Stmt &statement,
            FlowState flow,
            Scopes &scopes,
            const Method &method,
            const AnalysisContext &context,
            std::size_t &nextSymbolId,
            const std::string &currentClass,
            std::size_t loopDepth
        ) const;

        void checkVariableDeclaration(
            const Stmt &statement,
            FlowState &flow,
            Scopes &scopes,
            const AnalysisContext &context,
            std::size_t &nextSymbolId,
            const std::string &currentClass
        ) const;

        void checkAssignment(
            const Stmt &statement,
            FlowState &flow,
            Scopes &scopes,
            const Method &method,
            const AnalysisContext &context,
            const std::string &currentClass
        ) const;

        void checkReturn(
            const Stmt &statement,
            FlowState &flow,
            Scopes &scopes,
            const Method &method,
            const AnalysisContext &context,
            const std::string &currentClass
        ) const;

        TypeChecker typeChecker_;
    };
}
