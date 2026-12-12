#pragma once

#include "jaot/token.h"
#include "jaot/types.h"
#include "jaot/diagnostics.h"

#include <memory>
#include <cstdint>
#include <string>
#include <vector>

namespace JAOT {
    enum class ExprKind {
        Character,
        String,
        Integer,
        ByteInteger,
        ShortInteger,
        LongInteger,
        Boolean,
        Null,
        NewObject,
        NewArray,
        Variable,
        FieldAccess,
        ArrayAccess,
        Binary,
        Unary,
        Call,
    };

    struct Expr {
        ExprKind kind;
        SourceLocation location{};

        int64_t integer = 0;
        bool boolean = false;
        std::string stringValue;

        std::string name;
        std::string op;
        std::string callee;
        std::string calleeClass;
        std::string className;

        TypeRef arrayElementType;

        std::vector<std::unique_ptr<Expr> > arguments;

        std::unique_ptr<Expr> left;
        std::unique_ptr<Expr> right;
        std::unique_ptr<Expr> operand;
    };

    enum class StmtKind {
        VarDecl,
        Assignment,
        Expression,
        Return,
        Block,
        If,
        While,
        Break,
        Continue,
    };

    struct Stmt {
        StmtKind kind;
        SourceLocation location{};
        TypeRef declaredType = primitiveType(Type::Int);

        std::string name;
        std::unique_ptr<Expr> expression;
        std::unique_ptr<Expr> assignmentTarget;
        std::unique_ptr<Expr> condition;

        std::vector<Stmt> body;
        std::vector<Stmt> elseBody;
        bool hasElse = false;
    };

    struct Parameter {
        TypeRef type = primitiveType(Type::Int);
        std::string name;
        SourceLocation location{};
    };

    struct Field {
        TypeRef type = primitiveType(Type::Int);
        std::string name;
        SourceLocation location{};
    };

    struct Method {
        TypeRef returnType = primitiveType(Type::Void);
        std::string name;
        std::vector<Parameter> parameters;
        std::vector<Stmt> body;
        SourceLocation location{};
    };

    struct ClassDeclaration {
        std::string name;
        SourceLocation location{};
        std::vector<Field> fields;
        std::vector<Method> methods;
    };

    struct Program {
        std::vector<ClassDeclaration> classes;
    };

    struct ParsedType {
        TypeRef type;
        SourceLocation location{};
    };

    class Parser {
    public:
        Parser(std::vector<Token> tokens, SourceFile sourceFile);

        Program parse();

    private:
        const Token &current() const;

        const Token &previous() const;

        bool check(TokenKind kind) const;

        bool match(TokenKind kind);

        const Token &consume(TokenKind kind, const char *message);

        ParsedType parseType(bool allowVoid);

        ClassDeclaration parseClass();

        Field parseField();

        Method parseMethod();

        std::vector<Stmt> parseBlock();

        Stmt parseStatement();

        Stmt parseVariableDeclaration(TypeRef type);

        Stmt parseAssignment();

        Stmt parseReturn();

        Stmt parseIf();

        Stmt parseWhile();

        Stmt parseBreak();

        Stmt parseContinue();

        std::unique_ptr<Expr> parseExpression();

        std::unique_ptr<Expr> parseEquality();

        std::unique_ptr<Expr> parseComparison();

        std::unique_ptr<Expr> parseAddition();

        std::unique_ptr<Expr> parseMultiplication();

        std::unique_ptr<Expr> parseUnary();

        std::unique_ptr<Expr> parsePrimary();

        std::unique_ptr<Expr> parseLogicalOr();

        std::unique_ptr<Expr> parseLogicalAnd();

        std::unique_ptr<Expr> makeBinary(const Token &operatorToken, std::unique_ptr<Expr> left,
                                         std::unique_ptr<Expr> right);

        [[noreturn]] void error(const std::string &message) const;

        std::vector<Token> tokens_;
        SourceFile sourceFile_;

        std::size_t index_ = 0;
    };
} // namespace JAOT
