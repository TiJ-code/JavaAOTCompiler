#include "jaot/semantic.h"
#include "jaot/builtins.h"

#include <algorithm>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace JAOT {
    namespace {
        const SourceFile *diagnosticSource = nullptr;
        using MethodTable = std::unordered_map<std::string, MethodSignature>;
        using Initialized = std::unordered_set<std::size_t>;

        struct FieldInfo {
            TypeRef type;
        };

        using FieldTable =
        std::unordered_map<std::string, std::unordered_map<std::string, FieldInfo> >;

        struct Symbol {
            TypeRef type;
            std::size_t id;
        };

        using Scope = std::unordered_map<std::string, Symbol>;
        using Scopes = std::vector<Scope>;

        struct Flow {
            Initialized initialized;
            bool fallsThrough = true;
        };

        MethodSignature signatureOf(
            const std::string &ownerClass,
            const Method &method
        ) {
            MethodSignature signature;
            signature.name = method.name;
            signature.ownerClass = ownerClass;
            signature.returnType = method.returnType;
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
            const std::string &owner =
                    expression.calleeClass.empty()
                        ? currentClass
                        : expression.calleeClass;
            const auto found = methods.find(owner + "." + expression.callee);
            return found == methods.end() ? nullptr : &found->second;
        }

        std::string methodDisplayName(
            const std::string &currentClass,
            const Expr &expression
        ) {
            const std::string &owner =
                expression.calleeClass.empty()
                    ? currentClass
                    : expression.calleeClass;
            return owner + "." + expression.callee;
        }

        [[noreturn]] void semanticError(
            const SourceLocation location,
            const std::string &message
        ) {
            raiseDiagnostic({
                .severity = DiagnosticsSeverity::Error,
                .phase = DiagnosticPhase::SemanticAnalysis,
                .span = SourceSpan::point(location.line, location.column),
                .message = message,
                .fileName = diagnosticSource ? diagnosticSource->name : "<input>",
                .source = diagnosticSource ? diagnosticSource->contents : "",
                .notes = {},
                .help = {}
            });
        }

        const Symbol *findSymbol(const Scopes &scopes, const std::string &name) {
            for (auto scope = scopes.rbegin(); scope != scopes.rend(); ++scope) {
                const auto found = scope->find(name);
                if (found != scope->end()) {
                    return &found->second;
                }
            }
            return nullptr;
        }

        const FieldInfo *findField(
            const FieldTable &fields,
            const std::string &className,
            const std::string &fieldName) {
            const auto classFields = fields.find(className);
            if (classFields == fields.end()) {
                return nullptr;
            }
            const auto found = classFields->second.find(fieldName);
            return found == classFields->second.end() ? nullptr : &found->second;
        }

        void validateDeclaredType(
            const TypeRef &type,
            const std::unordered_set<std::string> &classNames,
            const SourceLocation location,
            const std::string &errorPrefix
        ) {
            if (type.kind == Type::Reference) {
                if (!type.className.empty() &&
                    !classNames.contains(type.className)) {
                    semanticError(
                        location,
                        errorPrefix + ": " + type.className
                    );
                }
                return;
            }

            if (type.kind == Type::Array) {
                if (!type.elementType) {
                    semanticError(
                        location,
                        errorPrefix + ": invalid array type"
                    );
                }

                validateDeclaredType(
                    *type.elementType,
                    classNames,
                    location,
                    errorPrefix
                );
            }
        }

        TypeRef checkExpression(
            const Expr &expression,
            const Scopes &scopes,
            const Initialized &initialized,
            const MethodTable &methods,
            const FieldTable &fields,
            const std::string &currentClass
        ) {
            switch (expression.kind) {
                case ExprKind::Character:
                    return primitiveType(Type::Char);

                case ExprKind::String:
                    return primitiveType(Type::String);

                case ExprKind::ByteInteger:
                    return primitiveType(Type::Byte);

                case ExprKind::Integer:
                    return primitiveType(Type::Int);

                case ExprKind::ShortInteger:
                    return primitiveType(Type::Short);

                case ExprKind::LongInteger:
                    return primitiveType(Type::Long);

                case ExprKind::Boolean:
                    return primitiveType(Type::Boolean);

                case ExprKind::Null:
                    return classType({});

                case ExprKind::NewObject:
                    return classType(expression.className);

                case ExprKind::NewArray: {
                    if (!expression.right) {
                        semanticError(expression.location, "array allocation has no length");
                    }

                    if (expression.arrayElementType.kind == Type::Void ||
                        expression.arrayElementType.kind == Type::Array) {
                        semanticError(
                            expression.location,
                            "invalid array element type"
                        );
                    }

                    const TypeRef lengthType = checkExpression(
                        *expression.right,
                        scopes,
                        initialized,
                        methods,
                        fields,
                        currentClass
                    );

                    if (!sameType(lengthType, primitiveType(Type::Int))) {
                        semanticError(
                            expression.right->location,
                            "array length must have type int"
                        );
                    }

                    return TypeRef{
                        .kind = Type::Array,
                        .className = {},
                        .elementType = std::make_shared<TypeRef>(expression.arrayElementType)
                    };
                }

                case ExprKind::Variable: {
                    const Symbol *symbol = findSymbol(scopes, expression.name);
                    if (symbol == nullptr) {
                        semanticError(
                            expression.location,
                            "unknown variable: " + expression.name);
                    }
                    if (!initialized.contains(symbol->id)) {
                        semanticError(
                            expression.location,
                            "variable used before initialization: " + expression.name);
                    }
                    return symbol->type;
                }

                case ExprKind::FieldAccess: {
                    if (!expression.left) {
                        semanticError(expression.location, "incomplete field access");
                    }
                    const TypeRef receiverType = checkExpression(
                        *expression.left,
                        scopes,
                        initialized,
                        methods,
                        fields,
                        currentClass
                    );

                    if (isStringType(receiverType) && expression.name == "length") {
                        return primitiveType(Type::Int);
                    }

                    if (isNullType(receiverType)) {
                        semanticError(
                            expression.location,
                            "field access requires a non-null class reference"
                        );
                    }

                    if (!isClassReferenceType(receiverType)) {
                        semanticError(
                            expression.location,
                            std::string("field access requires a reference receiver; ") +
                            "class reference required (actual: " +
                            typeName(receiverType) + ")"
                        );
                    }

                    if (receiverType.className.empty()) {
                        semanticError(
                            expression.location,
                            "field access requires a class-typed reference"
                        );
                    }

                    const FieldInfo *field = findField(
                        fields, receiverType.className, expression.name
                    );

                    if (field == nullptr) {
                        semanticError(
                            expression.location,
                            "unknown field: " + expression.name
                        );
                    }
                    return field->type;
                }

                case ExprKind::ArrayAccess: {
                    if (!expression.left || !expression.right) {
                        semanticError(expression.location, "incomplete array access");
                    }

                    const TypeRef arrayType = checkExpression(
                        *expression.left,
                        scopes,
                        initialized,
                        methods,
                        fields,
                        currentClass
                    );

                    if (arrayType.kind != Type::Array || !arrayType.elementType) {
                        semanticError(
                            expression.location,
                            "indexing requires an array"
                        );
                    }

                    const TypeRef indexType = checkExpression(
                        *expression.right,
                        scopes,
                        initialized,
                        methods,
                        fields,
                        currentClass
                    );

                    if (!sameType(indexType, primitiveType(Type::Int))) {
                        semanticError(
                            expression.right->location,
                            "array index must have type int"
                        );
                    }

                    return *arrayType.elementType;
                }

                case ExprKind::Binary: {
                    const TypeRef left = checkExpression(
                        *expression.left, scopes, initialized, methods, fields,
                        currentClass);
                    const TypeRef right = checkExpression(
                        *expression.right, scopes, initialized, methods, fields,
                        currentClass);

                    if (expression.op == "+" && left.kind == Type::String && right.kind == Type::String) {
                        return primitiveType(Type::String);
                    }

                    if (expression.op == "+" || expression.op == "-" ||
                        expression.op == "*" || expression.op == "/") {
                        if (!sameType(left, right) || !isNumericType(left)) {
                            semanticError(
                                expression.location,
                                "arithmetic operands must have type int (left: " +
                                typeName(left) + ", right: " + typeName(right) + ")");
                        }
                        return primitiveType(left.kind);
                    }

                    if (expression.op == "<" || expression.op == "<=" ||
                        expression.op == ">" || expression.op == ">=") {
                        if (!sameType(left, right) || !isNumericType(left)) {
                            semanticError(
                                expression.location,
                                "relational operands must have type int (left: " +
                                typeName(left) + ", right: " + typeName(right) + ")");
                        }
                        return primitiveType(Type::Boolean);
                    }

                    if (expression.op == "==" || expression.op == "!=") {
                        const bool leftReference = isReferenceType(left);
                        const bool rightReference = isReferenceType(right);

                        if (leftReference || rightReference) {
                            if (!leftReference ||
                                !rightReference ||
                                (!isAssignable(left, right) &&
                                 !isAssignable(right, left))) {
                                semanticError(
                                    expression.location,
                                    "equality operands must have compatible reference types (left: " +
                                    typeName(left) + ", right: " +
                                    typeName(right) + ")"
                                );
                            }
                        } else if (!sameType(left, right)) {
                            semanticError(
                                expression.location,
                                "equality operands must have the same value type (left: " +
                                typeName(left) + ", right: " + typeName(right) + ")"
                            );
                        }
                        return primitiveType(Type::Boolean);
                    }

                    if (expression.op == "&&" || expression.op == "||") {
                        if (!isBooleanType(left) || !isBooleanType(right)) {
                            semanticError(
                                expression.location,
                                "logical operators require boolean operands (left: " +
                                typeName(left) + ", right: " + typeName(right) + ")");
                        }

                        return primitiveType(Type::Boolean);
                    }

                    semanticError(expression.location, "unknown binary operator");
                }

                case ExprKind::Unary: {
                    const TypeRef operandType = checkExpression(
                        *expression.operand, scopes, initialized, methods, fields,
                        currentClass);

                    if (!isBooleanType(operandType)) {
                        semanticError(
                            expression.location,
                            "logical negation requires a boolean operand (actual: " +
                            typeName(operandType) + ")");
                    }

                    return primitiveType(Type::Boolean);
                }

                case ExprKind::Call: {
                    if (const BuiltinInfo *builtin =
                            findBuiltin(expression.callee);
                        builtin != nullptr) {
                        if (expression.arguments.size() !=
                            builtin->parameterTypes.size()) {
                            semanticError(
                                expression.location,
                                std::string(expression.callee) +
                                " expects " +
                                std::to_string(
                                    builtin->parameterTypes.size()
                                ) +
                                " argument(s)"
                            );
                        }

                        for (std::size_t i = 0;
                             i < expression.arguments.size();
                             ++i) {
                            const TypeRef argumentType = checkExpression(
                                *expression.arguments[i],
                                scopes,
                                initialized,
                                methods,
                                fields,
                                currentClass
                            );

                            if (!isAssignable(
                                    argumentType,
                                    builtin->parameterTypes[i])) {
                                semanticError(
                                    expression.arguments[i]->location,
                                    "argument to " +
                                    std::string(expression.callee) +
                                    " must have type " +
                                    typeName(builtin->parameterTypes[i]) +
                                    " (actual: " +
                                    typeName(argumentType) + ")"
                                );
                            }
                        }

                        return builtin->returnType;
                    }

                    if (expression.callee == "printInt") {
                        if (expression.arguments.size() != 1) {
                            semanticError(
                                expression.location,
                                "printInt expects one argument");
                        }
                        const TypeRef argumentType = checkExpression(
                            *expression.arguments[0],
                            scopes,
                            initialized,
                            methods,
                            fields,
                            currentClass);
                        if (!sameType(argumentType, primitiveType(Type::Int))) {
                            semanticError(
                                expression.arguments[0]->location,
                                "printInt argument must have type int (actual: " +
                                typeName(argumentType) + ")");
                        }
                        return primitiveType(Type::Void);
                    }

                    if (expression.callee == "printLong") {
                        if (expression.arguments.size() != 1) {
                            semanticError(
                                expression.location,
                                "printLong expects one argument");
                        }

                        const TypeRef argumentType = checkExpression(
                            *expression.arguments[0],
                            scopes,
                            initialized,
                            methods,
                            fields,
                            currentClass);

                        if (!sameType(argumentType, primitiveType(Type::Long))) {
                            semanticError(
                                expression.arguments[0]->location,
                                "printLong argument must have type long (actual: " +
                                typeName(argumentType) + ")");
                        }

                        return primitiveType(Type::Void);
                    }

                    if (expression.callee == "printShort") {
                        if (expression.arguments.size() != 1) {
                            semanticError(
                                expression.location,
                                "printShort expects one argument");
                        }

                        const TypeRef argumentType = checkExpression(
                            *expression.arguments[0], scopes, initialized,
                            methods, fields, currentClass);
                        if (!sameType(argumentType, primitiveType(Type::Short))) {
                            semanticError(
                                expression.arguments[0]->location,
                                "printShort argument must have type short (actual: " +
                                typeName(argumentType) + ")");
                        }
                        return primitiveType(Type::Void);
                    }

                    if (expression.callee == "printByte") {
                        if (expression.arguments.size() != 1) {
                            semanticError(expression.location, "printByte expects one argument");
                        }
                        const TypeRef argumentType = checkExpression(
                            *expression.arguments[0], scopes, initialized,
                            methods, fields, currentClass);
                        if (!sameType(argumentType, primitiveType(Type::Byte))) {
                            semanticError(
                                expression.arguments[0]->location,
                                "printByte argument must have type byte (actual: " +
                                typeName(argumentType) + ")");
                        }
                        return primitiveType(Type::Void);
                    }

                    if (expression.callee == "printChar") {
                        if (expression.arguments.size() != 1) {
                            semanticError(
                                expression.location,
                                "printChar expects one argument"
                            );
                        }

                        const TypeRef argumentType = checkExpression(
                            *expression.arguments[0],
                            scopes,
                            initialized,
                            methods,
                            fields,
                            currentClass
                        );

                        if (!sameType(argumentType, primitiveType(Type::Char))) {
                            semanticError(
                                expression.arguments[0]->location,
                                "printChar arguemnts must have type char (actual: " +
                                typeName(argumentType) + ")"
                            );
                        }

                        return primitiveType(Type::Void);
                    }

                    if (expression.callee == "printBool") {
                        if (expression.arguments.size() != 1) {
                            semanticError(
                                expression.location,
                                "printBool expects one argument"
                            );
                        }
                        const TypeRef argumentType = checkExpression(
                            *expression.arguments[0],
                            scopes,
                            initialized,
                            methods,
                            fields,
                            currentClass);
                        if (!isBooleanType(argumentType)) {
                            semanticError(
                                expression.arguments[0]->location,
                                "printBool arguments must have type boolean (actual: " +
                                typeName(argumentType) + ")");
                        }
                        return primitiveType(Type::Void);
                    }

                    if (expression.callee == "printString") {
                        if (expression.arguments.size() != 1) {
                            semanticError(expression.location, "printString expects one argument");
                        }
                        const TypeRef argumentType = checkExpression(
                            *expression.arguments[0], scopes, initialized,
                            methods, fields, currentClass);
                        if (!isStringType(argumentType)) {
                            semanticError(expression.arguments[0]->location,
                                          "printString argument must have type String (actual: " +
                                          typeName(argumentType) + ")");
                        }
                        return primitiveType(Type::Void);
                    }

                    const MethodSignature *callee =
                            findMethod(methods, currentClass, expression);
                    const std::string methodName =
                        methodDisplayName(currentClass, expression);
                    if (callee == nullptr) {
                        semanticError(
                            expression.location,
                            "unknown function: " + methodName +
                            " (unknown method)"
                        );
                    }

                    if (expression.arguments.size() !=
                        callee->parameterTypes.size()) {
                        semanticError(
                            expression.location,
                            "method " + methodName + " expects " +
                            std::to_string(callee->parameterTypes.size()) +
                            " arguments, got " +
                            std::to_string(expression.arguments.size())
                        );
                    }

                    for (std::size_t i = 0; i < expression.arguments.size(); ++i) {
                        const Expr &argument = *expression.arguments[i];
                        const TypeRef &parameter = callee->parameterTypes[i];

                        const TypeRef argumentType = checkExpression(
                            argument, scopes, initialized, methods, fields,
                            currentClass
                        );

                        if (!isAssignable(argumentType, parameter)) {
                            semanticError(
                                expression.arguments[i]->location,
                                "argument " + std::to_string(i) +
                                " type does not match parameter for method " +
                                methodName + " (expected: " +
                                typeName(parameter) + ", actual: " +
                                typeName(argumentType) + ")");
                        }
                    }

                    return callee->returnType;
                }
            }

            throw std::runtime_error("unknown expression kind");
        }

        Flow analyzeStatements(
            const std::vector<Stmt> &statements,
            Flow flow,
            Scopes &scopes,
            const MethodTable &methods,
            const FieldTable &fields,
            const Method &method,
            std::size_t &nextSymbolId,
            const std::string &currentClass,
            std::size_t loopDepth);

        Flow analyzeBlock(
            const std::vector<Stmt> &statements,
            Flow flow,
            Scopes &scopes,
            const MethodTable &methods,
            const FieldTable &fields,
            const Method &method,
            std::size_t &nextSymbolId,
            const std::string &currentClass,
            std::size_t loopDepth) {
            scopes.emplace_back();
            flow = analyzeStatements(
                statements, std::move(flow), scopes, methods, fields,
                method, nextSymbolId, currentClass, loopDepth);

            for (const auto &[name, symbol]: scopes.back()) {
                (void) name;
                flow.initialized.erase(symbol.id);
            }
            scopes.pop_back();
            return flow;
        }

        Flow analyzeStatement(
            const Stmt &statement,
            Flow flow,
            Scopes &scopes,
            const MethodTable &methods,
            const FieldTable &fields,
            const Method &method,
            std::size_t &nextSymbolId,
            const std::string &currentClass,
            std::size_t loopDepth
        ) {
            if (!flow.fallsThrough) {
                return flow;
            }

            switch (statement.kind) {
                case StmtKind::VarDecl: {
                    if (scopes.back().contains(statement.name)) {
                        semanticError(
                            statement.location,
                            "duplicate variable: " + statement.name);
                    }

                    if (statement.expression) {
                        const TypeRef initializerType = checkExpression(
                            *statement.expression,
                            scopes,
                            flow.initialized,
                            methods,
                            fields,
                            currentClass);

                        if (!isAssignable(
                            initializerType,
                            statement.declaredType)) {
                            semanticError(
                                statement.expression->location,
                                isReferenceType(statement.declaredType)
                                    ? "reference initializer must have type '" +
                                      statement.declaredType.className +
                                      "' or null (actual: " +
                                      typeName(initializerType) + ")"
                                    : "variable initializer must have type " +
                                      typeName(statement.declaredType) +
                                      " (actual: " +
                                      typeName(initializerType) + ")"
                            );
                        }
                    }

                    const std::size_t id = nextSymbolId++;
                    scopes.back().emplace(
                        statement.name, Symbol{
                            statement.declaredType,
                            id
                        });
                    if (statement.expression) {
                        flow.initialized.insert(id);
                    }
                    return flow;
                }

                case StmtKind::Assignment: {
                    const TypeRef valueType = checkExpression(
                        *statement.expression, scopes, flow.initialized,
                        methods, fields, currentClass);

                    if (statement.assignmentTarget) {
                        if (statement.assignmentTarget->kind == ExprKind::FieldAccess &&
                            statement.assignmentTarget->name == "length" &&
                            statement.assignmentTarget->left) {
                            const TypeRef receiverType = checkExpression(
                                *statement.assignmentTarget->left,
                                scopes,
                                flow.initialized,
                                methods,
                                fields,
                                currentClass
                            );

                            if (isStringType(receiverType)) {
                                semanticError(
                                    statement.assignmentTarget->location,
                                    "String.length is read-only"
                                );
                            }
                        }

                        const TypeRef targetType = checkExpression(
                            *statement.assignmentTarget, scopes,
                            flow.initialized, methods, fields, currentClass);
                        if (!isAssignable(valueType, targetType)) {
                            semanticError(
                                statement.expression->location,
                                targetType.kind == Type::Reference
                                    ? "reference assignment must match the field type or be null (expected: " +
                                      typeName(targetType) + ", actual: " +
                                      typeName(valueType) + ")"
                                    : "assignment value must have type " +
                                      typeName(targetType) + ", actual: " +
                                      typeName(valueType) + ")"
                            );
                        }
                        return flow;
                    }

                    const Symbol *symbol = findSymbol(scopes, statement.name);
                    if (symbol == nullptr) {
                        semanticError(
                            statement.location,
                            "unknown variable: " + statement.name);
                    }

                    if (!isAssignable(valueType, symbol->type)) {
                        semanticError(
                            statement.expression->location,
                            symbol->type.kind == Type::Reference
                                ? "reference assignment must have type '" +
                                  symbol->type.className +
                                  "' or null (actual: " +
                                  typeName(valueType) + ")"
                                : "assignment value must have type " +
                                  typeName(symbol->type) + ", actual: " +
                                  typeName(valueType) + ")"
                        );
                    }

                    flow.initialized.insert(symbol->id);
                    return flow;
                }

                case StmtKind::Expression:
                    checkExpression(
                        *statement.expression, scopes, flow.initialized,
                        methods, fields, currentClass);
                    return flow;

                case StmtKind::Return:
                    if (method.returnType.kind == Type::Void) {
                        if (statement.expression) {
                            semanticError(
                                statement.location,
                                "void method cannot return a value");
                        }
                    } else {
                        if (!statement.expression) {
                            semanticError(
                                statement.location,
                                "non-void method must return a value");
                        }
                        const TypeRef returnType = checkExpression(
                            *statement.expression,
                            scopes,
                            flow.initialized,
                            methods,
                            fields,
                            currentClass);
                        if (!isAssignable(
                            returnType,
                            method.returnType)) {
                            semanticError(
                                statement.expression->location,
                                method.returnType.kind == Type::Reference
                                    ? "return expression must have type '" +
                                      method.returnType.className +
                                      "' or null (actual: " +
                                      typeName(returnType) + ")"
                                    : "return expression must have type " +
                                      typeName(method.returnType) +
                                      ", actual: " +
                                      typeName(returnType) + ")"
                            );
                        }
                    }
                    flow.fallsThrough = false;
                    return flow;

                case StmtKind::Block:
                    return analyzeBlock(
                        statement.body, std::move(flow), scopes,
                        methods, fields, method, nextSymbolId,
                        currentClass, loopDepth);

                case StmtKind::Break:
                case StmtKind::Continue:
                    if (loopDepth == 0) {
                        semanticError(
                            statement.location,
                            statement.kind == StmtKind::Break
                                ? "'break' is only valid inside a while loop"
                                : "'continue' is only valid inside a while loop");
                    }
                    flow.fallsThrough = false;
                    return flow;

                case StmtKind::If: {
                    const TypeRef conditionType = checkExpression(
                        *statement.condition, scopes, flow.initialized,
                        methods, fields, currentClass);
                    if (conditionType.kind != Type::Boolean) {
                        semanticError(
                            statement.condition->location,
                            "if condition must have type boolean (actual: " +
                            typeName(conditionType) + ")");
                    }

                    Flow thenFlow = analyzeBlock(
                        statement.body, flow, scopes, methods, fields,
                        method, nextSymbolId, currentClass, loopDepth);
                    Flow elseFlow = flow;
                    if (statement.hasElse) {
                        elseFlow = analyzeBlock(
                            statement.elseBody, std::move(elseFlow), scopes,
                            methods, fields, method, nextSymbolId,
                            currentClass, loopDepth);
                    }

                    if (thenFlow.fallsThrough && elseFlow.fallsThrough) {
                        Initialized merged;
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
                    const TypeRef conditionType = checkExpression(
                        *statement.condition, scopes, flow.initialized,
                        methods, fields, currentClass);

                    if (conditionType.kind != Type::Boolean) {
                        semanticError(
                            statement.condition->location,
                            "while condition must have type boolean (actual: " +
                            typeName(conditionType) + ")");
                    }

                    (void) analyzeBlock(
                        statement.body, flow, scopes, methods, fields,
                        method, nextSymbolId, currentClass, loopDepth + 1);

                    return flow;
                }
            }

            throw std::runtime_error("unknown statement kind");
        }

        Flow analyzeStatements(
            const std::vector<Stmt> &statements,
            Flow flow,
            Scopes &scopes,
            const MethodTable &methods,
            const FieldTable &fields,
            const Method &method,
            std::size_t &nextSymbolId,
            const std::string &currentClass,
            std::size_t loopDepth) {
            for (const Stmt &statement: statements) {
                flow = analyzeStatement(
                    statement, std::move(flow), scopes, methods, fields,
                    method, nextSymbolId, currentClass, loopDepth);
            }
            return flow;
        }

        void checkMethod(
            const Method &method,
            const MethodTable &methods,
            const FieldTable &fields,
            const std::string &currentClass
        ) {
            Scopes scopes(1);
            Flow flow;
            std::size_t nextSymbolId = 0;

            for (const Parameter &parameter: method.parameters) {
                if (scopes.back().contains(parameter.name)) {
                    semanticError(
                        parameter.location,
                        "duplicate parameter: " + parameter.name);
                }
                const std::size_t id = nextSymbolId++;
                scopes.back().emplace(
                    parameter.name, Symbol{parameter.type, id});
                flow.initialized.insert(id);
            }

            flow = analyzeStatements(
                method.body, std::move(flow), scopes, methods, fields,
                method, nextSymbolId, currentClass, 0);

            if (method.returnType.kind != Type::Void && flow.fallsThrough) {
                semanticError(
                    method.location,
                    method.returnType.kind == Type::Int
                        ? "int method must return a value"
                        : method.returnType.kind == Type::Long
                              ? "long method must return a value"
                              : "method returning " + typeName(method.returnType) +
                                " must return a value");
            }
        }
    }

    struct SematicAnalyzer::AnalysisContext {
        std::unordered_set<std::string> classNames;
        FieldTable fields;
        MethodTable methods;
        const Method *mainMethod = nullptr;
    };

    void SematicAnalyzer::collectClassNames(
        const Program &program,
        AnalysisContext &context
    ) {
        for (const ClassDeclaration &declaration: program.classes) {
            if (!context.classNames.insert(declaration.name).second) {
                semanticError(
                    declaration.location,
                    "duplicate class: " + declaration.name
                );
            }
        }
    }

    void SematicAnalyzer::validateMethodTypes(
        const Program &program,
        const AnalysisContext &context
    ) {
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

    void SematicAnalyzer::validateRequiredMainClass(
        const Program &program
    ) {
        for (const ClassDeclaration &declaration: program.classes) {
            if (declaration.name == "Main") {
                return;
            }
        }

        throw std::runtime_error(
            "semantic error: missing required class 'Main'"
        );
    }

    void SematicAnalyzer::collectFields(
        const Program &program,
        AnalysisContext &context
    ) {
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
                    FieldInfo{field.type});
            }
        }
    }

    void SematicAnalyzer::collectMethods(
        const Program &program,
        AnalysisContext &context
    ) {
        for (const ClassDeclaration &declaration: program.classes) {
            for (const Method &method: declaration.methods) {
                if (method.name == "printInt" ||
                    method.name == "printShort" ||
                    method.name == "printLong" ||
                    method.name == "printChar" ||
                    method.name == "printByte" ||
                    method.name == "printBool") {
                    semanticError(
                        method.location,
                        "method name '" + method.name + "' is reserved"
                    );
                }

                if (!context.methods.emplace(
                    declaration.name + "." + method.name,
                    signatureOf(declaration.name, method)).second) {
                    semanticError(
                        method.location,
                        "duplicate method: " + declaration.name + "." +
                        method.name
                    );
                }

                if (declaration.name == "Main" && method.name == "main") {
                    context.mainMethod = &method;
                }
            }
        }
    }

    void SematicAnalyzer::validateEntryPoint(
        const AnalysisContext &context
    ) {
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

    void SematicAnalyzer::analyzeMethodBodies(
        const Program &program,
        const AnalysisContext &context
    ) {
        for (const ClassDeclaration &declaration: program.classes) {
            for (const Method &method: declaration.methods) {
                checkMethod(
                    method, context.methods, context.fields,
                    declaration.name);
            }
        }
    }

    void SematicAnalyzer::analyze(const Program &program, const SourceFile &sourceFile) {
        diagnosticSource = &sourceFile;
        AnalysisContext context;

        collectClassNames(program, context);
        validateMethodTypes(program, context);
        validateRequiredMainClass(program);
        collectFields(program, context);
        collectMethods(program, context);
        validateEntryPoint(context);
        analyzeMethodBodies(program, context);
    }
}
