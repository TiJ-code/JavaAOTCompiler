#include "lowering_context.h"
#include <algorithm>
#include <limits>
#include <ranges>

namespace JAOT {
    const SourceFile *diagnosticSource = nullptr;

    TypeRef runtimePrintParameterType(const std::string &name) {
        if (name == "printInt")
            return primitiveType(Type::Int);
        if (name == "printByte")
            return primitiveType(Type::Byte);
        if (name == "printShort")
            return primitiveType(Type::Short);
        if (name == "printLong")
            return primitiveType(Type::Long);
        if (name == "printChar")
            return primitiveType(Type::Char);
        if (name == "printBool")
            return primitiveType(Type::Boolean);

        return primitiveType(Type::String);
    }

    [[noreturn]] void loweringError(const std::string &message) {
        raiseDiagnostic({
            .severity = DiagnosticsSeverity::Error,
            .phase = DiagnosticPhase::IRLowering,
            .span = SourceSpan::point(1, 1), .message = message,
            .fileName = diagnosticSource ? diagnosticSource->name : "<input>",
            .source = diagnosticSource ? diagnosticSource->contents : "",
            .notes = {},
            .help = {}
        });
    }

    LoweringContext::LoweringContext(
        const MethodReturnTypes &returnTypes,
        const std::unordered_set<std::string> &classNames,
        const ClassFields &classFields,
        const std::string &currentClass
    )
        : returnTypes_(returnTypes),
          classNames_(classNames),
          classFields_(classFields),
          currentClass_(currentClass),
          result_() {
    }

    IR::Method LoweringContext::lower(const Method &method) {
        result_.signature.name = method.name;
        result_.signature.ownerClass = currentClass_;
        result_.signature.returnType = method.returnType;

        for (const Parameter &parameter: method.parameters) {
            result_.signature.parameterTypes.push_back(parameter.type);
        }

        scopes_.emplace_back();

        for (const Parameter &parameter: method.parameters) {
            result_.parameters.push_back(addLocal(parameter.name, parameter.type, true));
        }

        IR::BasicBlock entry;
        entry.id = 0;
        result_.blocks.push_back(std::move(entry));
        currentBlock_ = 0;

        lowerStatements(method.body);

        if (currentBlock_) {
            IR::Terminator &terminator = block(*currentBlock_).terminator;

            if (method.returnType.kind != Type::Void) {
                loweringError("non-void method is missing return: " + method.name);
            }

            terminator.kind = IR::TerminatorKind::Return;
            currentBlock_.reset();
        }

        return std::move(result_);
    }

    IR::BlockId LoweringContext::newBlock() {
        if (result_.blocks.size() >
            std::numeric_limits<IR::BlockId>::max()) {
            loweringError(
                "too many basic blocks in method " +
                result_.signature.name
            );
        }

        const auto id = static_cast<IR::BlockId>(result_.blocks.size());

        IR::BasicBlock basicBlock;
        basicBlock.id = id;
        result_.blocks.push_back(std::move(basicBlock));

        return id;
    }

    IR::BasicBlock &LoweringContext::block(IR::BlockId id) {
        if (id >= result_.blocks.size() || result_.blocks[id].id != id) {
            loweringError("invalid basic block id");
        }
        return result_.blocks[id];
    }

    IR::LocalId LoweringContext::addLocal(
        const std::string &name,
        TypeRef type,
        const bool isParameter
    ) {
        if (scopes_.back().contains(name)) {
            loweringError("duplicate local: " + name);
        }

        if (result_.locals.size() >
            std::numeric_limits<IR::LocalId>::max()) {
            loweringError(
                "too many locals in method " +
                result_.signature.name);
        }

        const auto id =
                static_cast<IR::LocalId>(result_.locals.size());

        scopes_.back().emplace(name, id);
        result_.locals.push_back({
            .id = id,
            .name = name,
            .type = std::move(type),
            .isParameter = isParameter
        });

        return id;
    }

    IR::LocalId LoweringContext::findLocal(const std::string &name) const {
        for (const auto &scope: std::views::reverse(scopes_)) {
            const auto found = scope.find(name);
            if (found != scope.end()) {
                return found->second;
            }
        }
        loweringError("unresolved local: " + name);
    }

    TypeRef LoweringContext::localType(const IR::LocalId id) const {
        if (id >= result_.locals.size()) {
            loweringError("invalid local id");
        }
        return result_.locals[id].type;
    }

    std::optional<IR::LocalId> LoweringContext::findLocalIfPresent(
        const std::string &name
    ) const {
        for (const auto &scope: std::views::reverse(scopes_)) {
            const auto found = scope.find(name);
            if (found != scope.end()) {
                return found->second;
            }
        }
        return std::nullopt;
    }

    void LoweringContext::requireAssignable(
        const TypeRef &source,
        const TypeRef &target,
        const std::string &context
    ) {
        if (!isAssignable(source, target)) {
            loweringError(
                "cannot assign " + typeName(source) + " to " +
                typeName(target) + " in " + context);
        }
    }
}
