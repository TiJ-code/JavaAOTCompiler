#pragma once

#include "semantic_context.h"

namespace JAOT::Semantic {
    class TypeChecker {
    public:
        static TypeRef checkExpression(
            const Expr &expression,
            const Scopes &scopes,
            const InitializedSymbols &initialized,
            const AnalysisContext &context,
            const std::string &currentClass
        );
    };
}
