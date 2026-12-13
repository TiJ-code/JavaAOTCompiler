#include "jaot/semantic/declaration_collector.h"

namespace JAOT::Semantic {
    void DeclarationCollector::collect(
        const Program &program,
        AnalysisContext &context
    ) const {
        collectClassNames(program, context);
        validateMethodTypes(program, context);
        validateRequiredMainClass(program);
        collectFields(program, context);
        collectMethods(program, context);
        validateEntryPoint(context);
    }

    void DeclarationCollector::collectClassNames(
        const Program &program,
        AnalysisContext &context
    ) const {
        for (const ClassDeclaration &declaration: program.classes) {
            if (!context.classNames.insert(declaration.name).second) {
                semanticError(
                    declaration.location,
                    "duplicate class: " + declaration.name
                );
            }
        }
    }

    void DeclarationCollector::validateMethodTypes(
        const Program &program,
        const AnalysisContext &context
    ) const {
        for (const ClassDeclaration &declaration: program.classes) {
            for (const Method &method: declaration.methods) {
                validateDeclaredType(
                    method.returnType,
                    context.classNames,
                    method.location,
                    "unknown return type"
                );

                for (const Parameter &parameter: method.parameters) {
                    validateDeclaredType(
                        parameter.type,
                        context.classNames,
                        parameter.location,
                        "unknown parameter type"
                    );
                }
            }
        }
    }

    void DeclarationCollector::validateRequiredMainClass(
        const Program &program
    ) const {
        for (const ClassDeclaration &declaration: program.classes) {
            if (declaration.name == "Main") {
                return;
            }
        }

        throw std::runtime_error(
            "semantic error: missing required class 'Main'"
        );
    }

    void DeclarationCollector::collectFields(
        const Program &program,
        AnalysisContext &context
    ) const {
        for (const ClassDeclaration &declaration: program.classes) {
            std::unordered_set<std::string> fieldNames;

            for (const Field &field: declaration.fields) {
                if (!fieldNames.insert(field.name).second) {
                    semanticError(
                        field.location,
                        "duplicate field: " + field.name
                    );
                }

                validateDeclaredType(
                    field.type,
                    context.classNames,
                    field.location,
                    "unknown field"
                );

                context.fields[declaration.name].emplace(
                    field.name,
                    FieldInfo{field.type}
                );
            }
        }
    }

    void DeclarationCollector::collectMethods(
        const Program &program,
        AnalysisContext &context
    ) const {
        for (const ClassDeclaration &declaration: program.classes) {
            for (const Method &method: declaration.methods) {
                if (method.name == "printInt" ||
                    method.name == "printByte" ||
                    method.name == "printShort" ||
                    method.name == "printLong" ||
                    method.name == "printBool" ||
                    method.name == "printString") {
                    semanticError(
                        method.location,
                        "method name '" + method.name + "' is reserved"
                    );
                }

                const std::string methodKey = declaration.name + "." + method.name;

                if (!context.methods.emplace(
                    methodKey,
                    signatureOf(declaration.name, method)
                ).second) {
                    semanticError(
                        method.location,
                        "duplicate method: " + methodKey
                    );
                }

                if (declaration.name == "Main" && method.name == "main") {
                    context.mainMethod = &method;
                }
            }
        }
    }

    void DeclarationCollector::validateEntryPoint(
        const AnalysisContext &context
    ) const {
        if (context.mainMethod == nullptr) {
            throw std::runtime_error(
                "semantic error: missing required entry point 'Main.main' (expected static void main())"
            );
        }

        if (context.mainMethod->returnType.kind != Type::Void ||
            !context.mainMethod->parameters.empty()) {
            semanticError(
                context.mainMethod->location,
                "entry point 'Main.main' must have signature 'static void main()'"
            );
        }
    }
}
