#include "jaot/lexer.h"

#include <cctype>
#include <stdexcept>
#include <unordered_map>
#include <utility>

#include "jaot/diagnostics.h"

namespace JAOT {
    namespace {
        const std::unordered_map<std::string, TokenKind> keywords{
            {"class", TokenKind::KwClass},
            {"static", TokenKind::KwStatic},
            {"void", TokenKind::KwVoid},
            {"char", TokenKind::KwChar},
            {"byte", TokenKind::KwByte},
            {"int", TokenKind::KwInt},
            {"short", TokenKind::KwShort},
            {"long", TokenKind::KwLong},
            {"boolean", TokenKind::KwBoolean},
            {"String", TokenKind::KwString},
            {"true", TokenKind::KwTrue},
            {"false", TokenKind::KwFalse},
            {"return", TokenKind::KwReturn},
            {"if", TokenKind::KwIf},
            {"else", TokenKind::KwElse},
            {"while", TokenKind::KwWhile},
            {"break", TokenKind::KwBreak},
            {"continue", TokenKind::KwContinue},
            {"null", TokenKind::KwNull},
            {"new", TokenKind::KwNew},
        };

        [[noreturn]] void lexerError(
            const SourceFile &sourceFile,
            const SourceSpan span,
            std::string message,
            std::string help = {}
        ) {
            raiseDiagnostic({
                .severity = DiagnosticsSeverity::Error,
                .phase = DiagnosticPhase::Lexing,
                .span = span,
                .message = std::move(message),
                .fileName = sourceFile.name,
                .source = sourceFile.contents,
                .notes = {},
                .help = std::move(help)
            });
        }
    }

    const char *tokenKindName(TokenKind kind) {
        switch (kind) {
            case TokenKind::EndOfFile:
                return "end of file";

            case TokenKind::Identifier:
                return "identifier";

            case TokenKind::Character:
                return "character";

            case TokenKind::Integer:
                return "integer";

            case TokenKind::ByteInteger:
                return "byte integer";

            case TokenKind::ShortInteger:
                return "short integer";

            case TokenKind::LongInteger:
                return "long integer";

            case TokenKind::String:
                return "string";

            case TokenKind::KwClass:
                return "class";

            case TokenKind::KwStatic:
                return "static";

            case TokenKind::KwVoid:
                return "void";

            case TokenKind::KwChar:
                return "char";

            case TokenKind::KwByte:
                return "byte";

            case TokenKind::KwInt:
                return "int";

            case TokenKind::KwShort:
                return "short";

            case TokenKind::KwLong:
                return "long";

            case TokenKind::KwBoolean:
                return "boolean";

            case TokenKind::KwString:
                return "String";

            case TokenKind::KwTrue:
                return "true";

            case TokenKind::KwFalse:
                return "false";

            case TokenKind::KwReturn:
                return "return";

            case TokenKind::KwIf:
                return "if";

            case TokenKind::KwElse:
                return "else";

            case TokenKind::KwWhile:
                return "while";

            case TokenKind::KwBreak:
                return "break";

            case TokenKind::KwContinue:
                return "continue";

            case TokenKind::KwNull:
                return "null";

            case TokenKind::KwNew:
                return "new";

            case TokenKind::LBrace:
                return "{";

            case TokenKind::RBrace:
                return "}";

            case TokenKind::LParen:
                return "(";

            case TokenKind::RParen:
                return ")";

            case TokenKind::LBracket:
                return "[";

            case TokenKind::RBracket:
                return "]";

            case TokenKind::Semicolon:
                return ";";

            case TokenKind::Comma:
                return ",";

            case TokenKind::Dot:
                return ".";

            case TokenKind::Plus:
                return "+";

            case TokenKind::Minus:
                return "-";

            case TokenKind::Star:
                return "*";

            case TokenKind::Slash:
                return "/";

            case TokenKind::Equal:
                return "=";

            case TokenKind::EqualEqual:
                return "==";

            case TokenKind::BangEqual:
                return "!=";

            case TokenKind::Less:
                return "<";

            case TokenKind::LessEqual:
                return "<=";

            case TokenKind::Greater:
                return ">";

            case TokenKind::GreaterEqual:
                return ">=";

            case TokenKind::Bang:
                return "!";

            case TokenKind::And:
                return "&&";

            case TokenKind::Or:
                return "||";
        }

        return "unknown";
    }

    Lexer::Lexer(SourceFile sourceFile)
        : source_(sourceFile.contents),
          sourceFile_(std::move(sourceFile)) {
    }

    char Lexer::peek() const {
        if (offset_ >= source_.size()) {
            return 0;
        }

        return source_[offset_];
    }

    char Lexer::advance() {
        const char c = peek();

        if (c == 0) {
            return c;
        }

        ++offset_;

        if (c == '\n') {
            ++line_;
            column_ = 1;
        } else {
            ++column_;
        }

        return c;
    }

    bool Lexer::match(char expected) {
        if (peek() != expected) {
            return false;
        }

        advance();
        return true;
    }

    void Lexer::skipWhitespace() {
        while (true) {
            const char c = peek();

            if (std::isspace(static_cast<unsigned char>(c))) {
                advance();
                continue;
            }

            if (c == '/' && offset_ + 1 < source_.size() &&
                source_[offset_ + 1] == '/') {
                while (peek() != '\n' && peek() != 0) {
                    advance();
                }

                continue;
            }

            if (c == '/' && offset_ + 1 < source_.size() &&
                source_[offset_ + 1] == '*') {
                const std::size_t commentLine = line_;
                const std::size_t commentColumn = column_;

                advance();
                advance();

                while (true) {
                    if (peek() == 0) {
                        raiseDiagnostic({
                            .severity = DiagnosticsSeverity::Error,
                            .phase = DiagnosticPhase::Lexing,
                            .span = SourceSpan::point(commentLine, commentColumn),
                            .message = "unterminated block comment",
                            .fileName = sourceFile_.name,
                            .source = sourceFile_.contents,
                            .notes = {},
                            .help = {}
                        });
                    }

                    if (peek() == '*' && offset_ + 1 < source_.size() &&
                        source_[offset_ + 1] == '/') {
                        advance();
                        advance();
                        break;
                    }

                    advance();
                }

                continue;
            }

            break;
        }
    }

    Token Lexer::identifierOrKeyword() {
        const std::size_t startLine = line_;
        const std::size_t startColumn = column_;

        std::string text;

        while (std::isalnum(static_cast<unsigned char>(peek())) || peek() == '_') {
            text += advance();
        }

        const auto it = keywords.find(text);

        const TokenKind kind =
                it == keywords.end() ? TokenKind::Identifier : it->second;

        return {kind, text, startLine, startColumn};
    }

    Token Lexer::character() {
        const std::size_t startLine = line_;
        const std::size_t startColumn = column_;

        if (peek() == '\0' || peek() == '\n') {
            error("unterminated character literal"); // char c = '
        }

        char value = advance();

        if (value == '\\') {
            if (peek() == '\0' || peek() == '\n') {
                error("unterminated character literal"); // char c = '\\'
            }

            switch (advance()) {
                case '0':
                    value = '\0';
                    break;
                case 'n':
                    value = '\n';
                    break;
                case 'r':
                    value = '\r';
                    break;
                case 't':
                    value = '\t';
                    break;
                case '\\':
                    value = '\\';
                    break;
                case '\'':
                    value = '\'';
                    break;
                default:
                    error("unknown character escape");
            }
        }

        if (!match('\'')) {
            error("character literal must contain exactly one character");
        }

        return {
            .kind = TokenKind::Character,
            .text = std::string(1, value),
            .line = startLine,
            .column = startColumn
        };
    }

    Token Lexer::integer() {
        const std::size_t startLine = line_;
        const std::size_t startColumn = column_;

        std::string text;

        while (std::isdigit(static_cast<unsigned char>(peek()))) {
            text += advance();
        }

        TokenKind kind = TokenKind::Integer;

        if (peek() == 'B' || peek() == 'b') {
            text += advance();
            kind = TokenKind::ByteInteger;
        } else if (peek() == 'S' || peek() == 's') {
            text += advance();
            kind = TokenKind::ShortInteger;
        } else if (peek() == 'L' || peek() == 'l') {
            text += advance();
            kind = TokenKind::LongInteger;
        }

        return {kind, text, startLine, startColumn};
    }

    Token Lexer::stringLiteral() {
        const std::size_t startLine = line_;
        const std::size_t startColumn = column_;

        std::string value;

        while (peek() != '"' && peek() != '\0' && peek() != '\n') {
            char character = advance();

            if (character != '\\') {
                value += character;
                continue;
            }

            if (peek() == '\0' || peek() == '\n') {
                error("unterminated string literal");
            }

            switch (advance()) {
                case 'n':
                    value += '\n';
                    break;
                case '0':
                    value += '\0';
                    break;
                case 'r':
                    value += '\r';
                    break;
                case 't':
                    value += '\t';
                    break;
                case '\\':
                    value += '\\';
                    break;
                case '"':
                    value += '"';
                    break;
                default:
                    error("unknown string escape");
            }
        }

        if (!match('"')) {
            error("unterminated string literal");
        }

        return {
            .kind = TokenKind::String,
            .text = std::move(value),
            .line = startLine,
            .column = startColumn
        };
    }

    void Lexer::error(const std::string &message) const {
        lexerError(
            sourceFile_,
            SourceSpan::point(line_, column_),
            message
        );
    }

    std::vector<Token> Lexer::lex() {
        std::vector<Token> tokens;

        while (true) {
            skipWhitespace();

            const std::size_t line = line_;
            const std::size_t column = column_;

            const char c = peek();

            if (c == 0) {
                tokens.push_back({TokenKind::EndOfFile, "", line, column});

                return tokens;
            }

            if (std::isalpha(static_cast<unsigned char>(c)) || c == '_') {
                tokens.push_back(identifierOrKeyword());
                continue;
            }

            if (std::isdigit(static_cast<unsigned char>(c))) {
                tokens.push_back(integer());
                continue;
            }

            advance();

            switch (c) {
                case '"':
                    tokens.push_back(stringLiteral());
                    break;
                case '{':
                    tokens.push_back({TokenKind::LBrace, "{", line, column});
                    break;

                case '}':
                    tokens.push_back({TokenKind::RBrace, "}", line, column});
                    break;

                case '(':
                    tokens.push_back({TokenKind::LParen, "(", line, column});
                    break;

                case ')':
                    tokens.push_back({TokenKind::RParen, ")", line, column});
                    break;

                case '[':
                    tokens.push_back({TokenKind::LBracket, "[", line, column});
                    break;

                case ']':
                    tokens.push_back({TokenKind::RBracket, "]", line, column});
                    break;

                case ';':
                    tokens.push_back({TokenKind::Semicolon, ";", line, column});
                    break;

                case ',':
                    tokens.push_back({TokenKind::Comma, ",", line, column});
                    break;

                case '.':
                    tokens.push_back({TokenKind::Dot, ".", line, column});
                    break;

                case '+':
                    tokens.push_back({TokenKind::Plus, "+", line, column});
                    break;

                case '-':
                    tokens.push_back({TokenKind::Minus, "-", line, column});
                    break;

                case '*':
                    tokens.push_back({TokenKind::Star, "*", line, column});
                    break;

                case '/':
                    tokens.push_back({TokenKind::Slash, "/", line, column});
                    break;

                case '=':
                    if (match('=')) {
                        tokens.push_back({TokenKind::EqualEqual, "==", line, column});
                    } else {
                        tokens.push_back({TokenKind::Equal, "=", line, column});
                    }
                    break;

                case '!':
                    if (match('=')) {
                        tokens.push_back({TokenKind::BangEqual, "!=", line, column});
                    } else {
                        tokens.push_back({TokenKind::Bang, "!", line, column});
                    }
                    break;

                case '<':
                    if (match('=')) {
                        tokens.push_back({TokenKind::LessEqual, "<=", line, column});
                    } else {
                        tokens.push_back({TokenKind::Less, "<", line, column});
                    }
                    break;

                case '>':
                    if (match('=')) {
                        tokens.push_back({TokenKind::GreaterEqual, ">=", line, column});
                    } else {
                        tokens.push_back({TokenKind::Greater, ">", line, column});
                    }
                    break;

                case '&':
                    if (match('&')) {
                        tokens.push_back({TokenKind::And, "&&", line, column});
                    } else {
                        error("unexpected character '&'");
                    }
                    break;

                case '|':
                    if (match('|')) {
                        tokens.push_back({TokenKind::Or, "||", line, column});
                    } else {
                        error("unexpected character '|'");
                    }
                    break;

                case '\'':
                    tokens.push_back(character());
                    break;

                default:
                    error(std::string("unexpected character '") + c + "'");
            }
        }
    }
} // namespace JAOT
