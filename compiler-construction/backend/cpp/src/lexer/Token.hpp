#pragma once

#include <string>

namespace compiler_cpp {

enum class TokenType {
    EOF_TOKEN,
    IDENTIFIER,
    INTEGER_LITERAL,
    FLOAT_LITERAL,
    STRING_LITERAL,
    CHARACTER_LITERAL,
    STRING_TYPE,
    BOOLEAN_LITERAL,

    INT,
    FLOAT,
    BOOL,
    CHAR,
    IF,
    ELSE,
    WHILE,
    FOR,
    CONTINUE,
    BREAK,
    RETURN,
    MAIN,
    COUT,
    CIN,
    GETLINE,
    ENDL,

    PLUS,
    MINUS,
    INCREMENT,
    DECREMENT,
    PLUS_ASSIGN,
    MULTIPLY,
    DIVIDE,
    MODULO,
    ASSIGN,
    EQUAL,
    NOT_EQUAL,
    LESS,
    LESS_EQUAL,
    GREATER,
    GREATER_EQUAL,
    AND,
    OR,
    NOT,
    SHIFT,
    SCOPE,
    DOT,

    LPAREN,
    RPAREN,
    LBRACKET,
    RBRACKET,
    LBRACE,
    RBRACE,
    SEMICOLON,
    COMMA,
    UNKNOWN
};

struct Token {
    TokenType type{TokenType::EOF_TOKEN};
    std::string lexeme;
    int line{1};
    int column{1};
};

std::string tokenTypeToString(TokenType type);

}  // namespace compiler_cpp
