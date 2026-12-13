#include "jaot/semantic.h"

#include "jaot/semantic/declaration_collector.h"
#include "jaot/semantic/flow_analyzer.h"
#include "jaot/semantic/semantic_context.h"

namespace JAOT {
    void SematicAnalyzer::analyze(
        const Program &program,
        const SourceFile &sourceFile
    ) {
        Semantic::DiagnosticSourceGuard guard(sourceFile);
        Semantic::AnalysisContext context;

        Semantic::DeclarationCollector declarationCollector;
        declarationCollector.collect(program, context);

        Semantic::FlowAnalyzer flowAnalyzer;

        for (const ClassDeclaration &declaration: program.classes) {
            for (const Method &method: declaration.methods) {
                flowAnalyzer.analyzeMethod(
                    method,
                    context,
                    declaration.name
                );
            }
        }
    }
} // namespace JAOT
