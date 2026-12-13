#pragma once

#include "semantic_context.h"

namespace JAOT::Semantic {
    class DeclarationCollector {
    public:
        void collect(
            const Program &program,
            AnalysisContext &context
        ) const;

    private:
        void collectClassNames(
            const Program &program,
            AnalysisContext &context
        ) const;

        void validateMethodTypes(
            const Program &program,
            const AnalysisContext &context
        ) const;

        void collectFields(
            const Program &program,
            AnalysisContext &context
        ) const;

        void collectMethods(
            const Program &program,
            AnalysisContext &context
        ) const;

        void validateEntryPoint(
            const AnalysisContext &context
        ) const;

        void validateRequiredMainClass(
            const Program &program
        ) const;
    };
}
