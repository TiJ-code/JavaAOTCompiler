#include <ranges>

#include "jaot/semantic/semantic_context.h"

namespace JAOT::Semantic {
    const SourceFile *diagnosticSource = nullptr;

    DiagnosticSourceGuard::DiagnosticSourceGuard(const SourceFile &source) {
        diagnosticSource = &source;
    }

    DiagnosticSourceGuard::~DiagnosticSourceGuard() {
        diagnosticSource = nullptr;
    }

    [[noreturn]] void semanticError(
        const SourceLocation &location,
        const std::string &message
    ) {
        raiseDiagnostic(Diagnostic{
            .severity = DiagnosticsSeverity::Error,
            .phase = DiagnosticPhase::SemanticAnalysis,
            .span = SourceSpan::point(location.line, location.column),
            .message = message,
            .fileName = diagnosticSource
                            ? diagnosticSource->name
                            : "<input>",
            .source = diagnosticSource
                          ? diagnosticSource->contents
                          : "",
            .notes = {},
            .help = {}
        });
    }

    MethodSignature signatureOf(
        const std::string &ownerClass,
        const Method &method
    ) {
        MethodSignature signature{
            .name = method.name,
            .ownerClass = ownerClass,
            .returnType = method.returnType,
            .parameterTypes = {}
        };

        for (const Parameter &parameter: method.parameters) {
            signature.parameterTypes.push_back(parameter.type);
        }

        return signature;
    }

    const MethodSignature *findMethod(
        const MethodTable &methods,
        const std::string &currentClass,
        const Expr &expression
    ) {
        const std::string &owner = expression.calleeClass.empty()
                                       ? currentClass
                                       : expression.calleeClass;

        const auto found = methods.find(owner + "." + expression.callee);

        if (found == methods.end()) {
            return nullptr;
        }

        return &found->second;
    }

    std::string methodDisplayName(
        const std::string &currentClass,
        const Expr &expression
    ) {
        const std::string &owner = expression.calleeClass.empty()
                                       ? currentClass
                                       : expression.calleeClass;

        return owner + "." + expression.callee;
    }

    const Symbol *findSymbol(
        const Scopes &scopes,
        const std::string &name
    ) {
        for (const auto & scope : std::views::reverse(scopes)) {
            const auto found = scope.find(name);

            if (found != scope.end()) {
                return &found->second;
            }
        }

        return nullptr;
    }

    const FieldInfo *findField(
        const FieldTable &fields,
        const std::string &className,
        const std::string &fieldName
    ) {
        const auto classFields = fields.find(className);

        if (classFields == fields.end()) {
            return nullptr;
        }

        const auto found = classFields->second.find(fieldName);

        if (found == classFields->second.end()) {
            return nullptr;
        }

        return &found->second;
    }

    void validateDeclaredType(
        const TypeRef &type,
        const std::unordered_set<std::string> &classNames,
        const SourceLocation &location,
        const std::string &errorPrefix
    ) {
        if (type.kind == Type::Reference) {
            if (!type.className.empty() &&
                !classNames.contains(type.className)) {
                semanticError(location, errorPrefix + ": " + type.className);
            }

            return;
        }

        if (type.kind == Type::Array) {
            if (!type.elementType) {
                semanticError(location, errorPrefix + ": invalid array type");
            }

            validateDeclaredType(*type.elementType, classNames, location, errorPrefix);
        }
    }
}
