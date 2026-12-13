#pragma once

#include <unordered_map>
#include <unordered_set>
#include <string>
#include <cstddef>
#include <vector>

#include "jaot/parser.h"
#include "jaot/types.h"

namespace JAOT::Semantic {
    struct FieldInfo {
        TypeRef type;
    };

    struct Symbol {
        TypeRef type;
        std::size_t id;
    };

    using MethodTable = std::unordered_map<std::string, MethodSignature>;

    using ClassFieldTable = std::unordered_map<std::string, FieldInfo>;

    using FieldTable = std::unordered_map<std::string, ClassFieldTable>;

    using Scope = std::unordered_map<std::string, Symbol>;

    using Scopes = std::vector<Scope>;

    using InitializedSymbols = std::unordered_set<std::size_t>;

    struct FlowState {
        InitializedSymbols initialized;
        bool fallsThrough = true;
    };

    struct AnalysisContext {
        std::unordered_set<std::string> classNames;
        FieldTable fields;
        MethodTable methods;
        const Method *mainMethod = nullptr;
    };

    extern const SourceFile *diagnosticSource;

    class DiagnosticSourceGuard {
    public:
        explicit DiagnosticSourceGuard(const SourceFile &source);

        ~DiagnosticSourceGuard();

        DiagnosticSourceGuard(const DiagnosticSourceGuard &) = delete;

        DiagnosticSourceGuard &operator=(const DiagnosticSourceGuard &) = delete;
    };

    [[noreturn]] void semanticError(
        const SourceLocation &location,
        const std::string &message
    );

    MethodSignature signatureOf(
        const std::string &ownerClass,
        const Method &method
    );

    const MethodSignature *findMethod(
        const MethodTable &methods,
        const std::string &currentClass,
        const Expr &expression
    );

    std::string methodDisplayName(
        const std::string &currentClass,
        const Expr &expression
    );

    const Symbol *findSymbol(
        const Scopes &scopes,
        const std::string &name
    );

    const FieldInfo *findField(
        const FieldTable &fields,
        const std::string &className,
        const std::string &fieldName
    );

    void validateDeclaredType(
        const TypeRef &type,
        const std::unordered_set<std::string> &classNames,
        const SourceLocation &location,
        const std::string &errorPrefix
    );
}
