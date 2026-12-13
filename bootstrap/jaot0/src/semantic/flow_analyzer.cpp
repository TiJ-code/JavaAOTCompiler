#include "jaot/semantic/flow_analyzer.h"

#include <utility>

namespace JAOT::Semantic {
    void FlowAnalyzer::analyzeMethod(
        const Method &method,
        const AnalysisContext &context,
        const std::string &currentClass
    ) const {
        Scopes scopes(1);
        FlowState flow;
        std::size_t nextSymbolId = 0;

        for (const Parameter &parameter: method.parameters) {
            if (scopes.back().contains(parameter.name)) {
                semanticError(
                    parameter.location,
                    "duplicate parameter: " + parameter.name
                );
            }

            const std::size_t id = nextSymbolId++;
            scopes.back().emplace(
                parameter.name,
                Symbol{parameter.type, id}
            );
            flow.initialized.insert(id);
        }

        flow = analyzeStatements(
            method.body,
            std::move(flow),
            scopes,
            method,
            context,
            nextSymbolId,
            currentClass,
            0
        );

        if (method.returnType.kind != Type::Void &&
            flow.fallsThrough) {
            semanticError(
                method.location,
                method.returnType.kind == Type::Int
                    ? "int method must return a value"
                    : method.returnType.kind == Type::Long
                          ? "long method must return a value"
                          : "method returning " +
                            typeName(method.returnType) +
                            " must return a value"
            );
        }
    }

    FlowState FlowAnalyzer::analyzeStatements(
        const std::vector<Stmt> &statements,
        FlowState flow,
        Scopes &scopes,
        const Method &method,
        const AnalysisContext &context,
        std::size_t &nextSymbolId,
        const std::string &currentClass,
        std::size_t loopDepth
    ) const {
        for (const Stmt &statement: statements) {
            flow = analyzeStatement(
                statement,
                std::move(flow),
                scopes,
                method,
                context,
                nextSymbolId,
                currentClass,
                loopDepth
            );
        }

        return flow;
    }

    FlowState FlowAnalyzer::analyzeBlock(
        const std::vector<Stmt> &statements,
        FlowState flow,
        Scopes &scopes,
        const Method &method,
        const AnalysisContext &context,
        std::size_t &nextSymbolId,
        const std::string &currentClass,
        std::size_t loopDepth
    ) const {
        scopes.emplace_back();

        flow = analyzeStatements(
            statements,
            std::move(flow),
            scopes,
            method,
            context,
            nextSymbolId,
            currentClass,
            loopDepth
        );

        for (const auto &[name, symbol]: scopes.back()) {
            (void) name;
            flow.initialized.erase(symbol.id);
        }

        scopes.pop_back();
        return flow;
    }

    FlowState FlowAnalyzer::analyzeStatement(
        const Stmt &statement,
        FlowState flow,
        Scopes &scopes,
        const Method &method,
        const AnalysisContext &context,
        std::size_t &nextSymbolId,
        const std::string &currentClass,
        std::size_t loopDepth
    ) const {
        if (!flow.fallsThrough) {
            return flow;
        }

        switch (statement.kind) {
            case StmtKind::VarDecl:
                checkVariableDeclaration(
                    statement,
                    flow,
                    scopes,
                    context,
                    nextSymbolId,
                    currentClass
                );
                return flow;

            case StmtKind::Assignment:
                checkAssignment(
                    statement,
                    flow,
                    scopes,
                    method,
                    context,
                    currentClass
                );
                return flow;

            case StmtKind::Expression:
                typeChecker_.checkExpression(
                    *statement.expression,
                    scopes,
                    flow.initialized,
                    context,
                    currentClass
                );
                return flow;

            case StmtKind::Return:
                checkReturn(
                    statement,
                    flow,
                    scopes,
                    method,
                    context,
                    currentClass
                );
                return flow;

            case StmtKind::Block:
                return analyzeBlock(
                    statement.body,
                    std::move(flow),
                    scopes,
                    method,
                    context,
                    nextSymbolId,
                    currentClass,
                    loopDepth
                );

            case StmtKind::Break:
            case StmtKind::Continue:
                if (loopDepth == 0) {
                    semanticError(
                        statement.location,
                        statement.kind == StmtKind::Break
                            ? "'break' is only valid inside a while loop"
                            : "'continue' is only valid inside a while loop"
                    );
                }

                flow.fallsThrough = false;
                return flow;

            case StmtKind::If: {
                const TypeRef conditionType =
                        typeChecker_.checkExpression(
                            *statement.condition,
                            scopes,
                            flow.initialized,
                            context,
                            currentClass
                        );

                if (!isBooleanType(conditionType)) {
                    semanticError(
                        statement.condition->location,
                        "if condition must have type boolean (actual: " +
                        typeName(conditionType) +
                        ")"
                    );
                }

                FlowState thenFlow = analyzeBlock(
                    statement.body,
                    flow,
                    scopes,
                    method,
                    context,
                    nextSymbolId,
                    currentClass,
                    loopDepth
                );

                FlowState elseFlow = flow;

                if (statement.hasElse) {
                    elseFlow = analyzeBlock(
                        statement.elseBody,
                        std::move(elseFlow),
                        scopes,
                        method,
                        context,
                        nextSymbolId,
                        currentClass,
                        loopDepth
                    );
                }

                if (thenFlow.fallsThrough && elseFlow.fallsThrough) {
                    InitializedSymbols merged;

                    for (const std::size_t id: thenFlow.initialized) {
                        if (elseFlow.initialized.contains(id)) {
                            merged.insert(id);
                        }
                    }

                    flow.initialized = std::move(merged);
                    flow.fallsThrough = true;
                } else if (thenFlow.fallsThrough) {
                    flow = std::move(thenFlow);
                } else if (elseFlow.fallsThrough) {
                    flow = std::move(elseFlow);
                } else {
                    flow.fallsThrough = false;
                }

                return flow;
            }

            case StmtKind::While: {
                const TypeRef conditionType =
                        typeChecker_.checkExpression(
                            *statement.condition,
                            scopes,
                            flow.initialized,
                            context,
                            currentClass
                        );

                if (!isBooleanType(conditionType)) {
                    semanticError(
                        statement.condition->location,
                        "while condition must have type boolean (actual: " +
                        typeName(conditionType) +
                        ")"
                    );
                }

                (void) analyzeBlock(
                    statement.body,
                    flow,
                    scopes,
                    method,
                    context,
                    nextSymbolId,
                    currentClass,
                    loopDepth + 1
                );

                return flow;
            }
        }

        throw std::runtime_error("unknown statement kind");
    }

    void FlowAnalyzer::checkVariableDeclaration(
        const Stmt &statement,
        FlowState &flow,
        Scopes &scopes,
        const AnalysisContext &context,
        std::size_t &nextSymbolId,
        const std::string &currentClass
    ) const {
        if (scopes.back().contains(statement.name)) {
            semanticError(
                statement.location,
                "duplicate variable: " + statement.name
            );
        }

        if (statement.expression) {
            const TypeRef initializerType =
                    typeChecker_.checkExpression(
                        *statement.expression,
                        scopes,
                        flow.initialized,
                        context,
                        currentClass
                    );

            if (!isAssignable(
                initializerType,
                statement.declaredType
            )) {
                semanticError(
                    statement.expression->location,
                    isReferenceType(statement.declaredType)
                        ? "reference initializer must have type '" +
                          statement.declaredType.className +
                          "' or null (actual: " +
                          typeName(initializerType) +
                          ")"
                        : "variable initializer must have type " +
                          typeName(statement.declaredType) +
                          " (actual: " +
                          typeName(initializerType) +
                          ")"
                );
            }
        }

        const std::size_t id = nextSymbolId++;

        scopes.back().emplace(
            statement.name,
            Symbol{statement.declaredType, id}
        );

        if (statement.expression) {
            flow.initialized.insert(id);
        }
    }

    void FlowAnalyzer::checkAssignment(
        const Stmt &statement,
        FlowState &flow,
        Scopes &scopes,
        const Method &method,
        const AnalysisContext &context,
        const std::string &currentClass
    ) const {
        (void) method;

        const TypeRef valueType = typeChecker_.checkExpression(
            *statement.expression,
            scopes,
            flow.initialized,
            context,
            currentClass
        );

        if (statement.assignmentTarget) {
            if (statement.assignmentTarget->kind == ExprKind::FieldAccess &&
                statement.assignmentTarget->name == "length" &&
                statement.assignmentTarget->left) {
                const TypeRef receiverType =
                        typeChecker_.checkExpression(
                            *statement.assignmentTarget->left,
                            scopes,
                            flow.initialized,
                            context,
                            currentClass
                        );

                if (isStringType(receiverType)) {
                    semanticError(
                        statement.assignmentTarget->location,
                        "String.length is read-only"
                    );
                }
            }

            const TypeRef targetType =
                    typeChecker_.checkExpression(
                        *statement.assignmentTarget,
                        scopes,
                        flow.initialized,
                        context,
                        currentClass
                    );

            if (!isAssignable(valueType, targetType)) {
                semanticError(
                    statement.expression->location,
                    targetType.kind == Type::Reference
                        ? "reference assignment must match the field type "
                          "or be null (expected: " +
                          typeName(targetType) +
                          ", actual: " +
                          typeName(valueType) +
                          ")"
                        : "assignment value must have type " +
                          typeName(targetType) +
                          ", actual: " +
                          typeName(valueType) +
                          ")"
                );
            }

            return;
        }

        const Symbol *symbol = findSymbol(
            scopes,
            statement.name
        );

        if (symbol == nullptr) {
            semanticError(
                statement.location,
                "unknown variable: " + statement.name
            );
        }

        if (!isAssignable(valueType, symbol->type)) {
            semanticError(
                statement.expression->location,
                symbol->type.kind == Type::Reference
                    ? "reference assignment must have type '" +
                      symbol->type.className +
                      "' or null (actual: " +
                      typeName(valueType) +
                      ")"
                    : "assignment value must have type " +
                      typeName(symbol->type) +
                      ", actual: " +
                      typeName(valueType) +
                      ")"
            );
        }

        flow.initialized.insert(symbol->id);
    }

    void FlowAnalyzer::checkReturn(
        const Stmt &statement,
        FlowState &flow,
        Scopes &scopes,
        const Method &method,
        const AnalysisContext &context,
        const std::string &currentClass
    ) const {
        if (method.returnType.kind == Type::Void) {
            if (statement.expression) {
                semanticError(
                    statement.location,
                    "void method cannot return a value"
                );
            }
        } else {
            if (!statement.expression) {
                semanticError(
                    statement.location,
                    "non-void method must return a value"
                );
            }

            const TypeRef returnType =
                    typeChecker_.checkExpression(
                        *statement.expression,
                        scopes,
                        flow.initialized,
                        context,
                        currentClass
                    );

            if (!isAssignable(returnType, method.returnType)) {
                semanticError(
                    statement.expression->location,
                    method.returnType.kind == Type::Reference
                        ? "return expression must have type '" +
                          method.returnType.className +
                          "' or null (actual: " +
                          typeName(returnType) +
                          ")"
                        : "return expression must have type " +
                          typeName(method.returnType) +
                          ", actual: " +
                          typeName(returnType) +
                          ")"
                );
            }
        }

        flow.fallsThrough = false;
    }
} // namespace JAOT::Semantic
