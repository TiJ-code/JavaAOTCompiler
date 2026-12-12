#pragma once

#include "jaot/parser.h"
#include "jaot/diagnostics.h"

namespace JAOT {
    class SematicAnalyzer {
    public:
        void analyze(const Program &program, const SourceFile &sourceFile);

    private:
        struct AnalysisContext;

        static void collectClassNames(
            const Program &program,
            AnalysisContext &context
        );

        static void validateMethodTypes(
            const Program &program,
            const AnalysisContext &context
        );

        static void validateRequiredMainClass(
            const Program &program
        );

        static void collectFields(
            const Program &program,
            AnalysisContext &context
        );

        static void collectMethods(
            const Program &program,
            AnalysisContext &context
        );

        static void validateEntryPoint(
            const AnalysisContext &context
        );

        static void analyzeMethodBodies(
            const Program &program,
            const AnalysisContext &context
        );
    };
}
