#include "Parser.hpp"

#include <initializer_list>
#include <utility>

namespace compiler_cpp {

Parser::Parser(std::vector<Token> tokens) : tokens_(std::move(tokens)) {}

std::shared_ptr<ASTNode> Parser::parse() {
    auto root = parseProgram();
    if (!isAtEnd()) {
        errors_.push_back("Unexpected trailing token: " + tokens_[index_].lexeme);
    }
    return root;
}

const std::vector<std::string>& Parser::getErrors() const {
    return errors_;
}

bool Parser::isAtEnd() const {
    return index_ >= tokens_.size() || tokens_[index_].type == TokenType::EOF_TOKEN;
}

bool Parser::check(TokenType type) const {
    return !isAtEnd() && tokens_[index_].type == type;
}

bool Parser::isStdQualified(TokenType type) const {
    return index_ + 2 < tokens_.size() &&
        tokens_[index_].type == TokenType::IDENTIFIER &&
        tokens_[index_].lexeme == "std" &&
        tokens_[index_ + 1].type == TokenType::SCOPE &&
        tokens_[index_ + 2].type == type;
}

bool Parser::matchStdQualifier() {
    if (index_ + 1 >= tokens_.size() ||
        tokens_[index_].type != TokenType::IDENTIFIER ||
        tokens_[index_].lexeme != "std" ||
        tokens_[index_ + 1].type != TokenType::SCOPE) {
        return false;
    }

    advance();
    advance();
    return true;
}

bool Parser::match(std::initializer_list<TokenType> types) {
    for (TokenType type : types) {
        if (check(type)) {
            advance();
            return true;
        }
    }
    return false;
}

Token Parser::advance() {
    if (!isAtEnd()) {
        return tokens_[index_++];
    }
    return tokens_.back();
}

Token Parser::peek() const {
    return isAtEnd() ? tokens_.back() : tokens_[index_];
}

Token Parser::previous() const {
    return index_ == 0 ? tokens_.front() : tokens_[index_ - 1];
}

Token Parser::consume(TokenType type, const std::string& message) {
    if (check(type)) {
        return advance();
    }
    errors_.push_back("Line " + std::to_string(peek().line) + ": " + message);
    return {type, "", peek().line, peek().column};
}

std::shared_ptr<ASTNode> Parser::makeNode(const std::string& type, const std::string& value, int line) const {
    return std::make_shared<ASTNode>(type, value, line);
}

std::string Parser::parseTypeName() {
    if (matchStdQualifier()) {
        if (match({TokenType::STRING_TYPE})) return "string";
        errors_.push_back("Line " + std::to_string(peek().line) + ": expected 'string' after 'std::'");
        return "unknown";
    }
    if (match({TokenType::INT})) return "int";
    if (match({TokenType::FLOAT})) return "float";
    if (match({TokenType::BOOL})) return "bool";
    if (match({TokenType::CHAR})) return "char";
    if (match({TokenType::STRING_TYPE})) return "string";
    errors_.push_back("Line " + std::to_string(peek().line) + ": expected a type");
    return "unknown";
}

std::shared_ptr<ASTNode> Parser::parseProgram() {
    auto program = makeNode("PROGRAM");

    while (check(TokenType::IDENTIFIER) && peek().lexeme == "using") {
        const Token directive = advance();
        if (!check(TokenType::IDENTIFIER) || peek().lexeme != "namespace") {
            errors_.push_back("Line " + std::to_string(directive.line) + ": expected 'namespace' after 'using'");
            break;
        }
        advance();
        if (!check(TokenType::IDENTIFIER) || peek().lexeme != "std") {
            errors_.push_back("Line " + std::to_string(peek().line) + ": only 'using namespace std' is supported");
            break;
        }
        advance();
        consume(TokenType::SEMICOLON, "expected ';' after using directive");
    }

    program->addChild(parseMainFunction());
    return program;
}

std::shared_ptr<ASTNode> Parser::parseMainFunction() {
    auto mainNode = makeNode("MAIN_FUNCTION");

    std::string type = parseTypeName();
    consume(TokenType::MAIN, "expected 'main'");
    consume(TokenType::LPAREN, "expected '(' after main");
    consume(TokenType::RPAREN, "expected ')' after main");
    mainNode->addChild(parseBlock());
    mainNode->setValue(type);
    return mainNode;
}

std::shared_ptr<ASTNode> Parser::parseBlock() {
    auto block = makeNode("BLOCK");
    consume(TokenType::LBRACE, "expected '{'");
    while (!check(TokenType::RBRACE) && !isAtEnd()) {
        block->addChild(parseStatement());
    }
    consume(TokenType::RBRACE, "expected '}'");
    return block;
}

std::shared_ptr<ASTNode> Parser::parseStatement() {
    if (check(TokenType::INT) || check(TokenType::FLOAT) || check(TokenType::BOOL) ||
        check(TokenType::CHAR) ||
        check(TokenType::STRING_TYPE) || isStdQualified(TokenType::STRING_TYPE)) {
        return parseDeclaration();
    }
    if (check(TokenType::IDENTIFIER)) {
        const std::size_t saved = index_;
        if (index_ + 1 < tokens_.size() &&
            (tokens_[index_ + 1].type == TokenType::ASSIGN ||
             tokens_[index_ + 1].type == TokenType::PLUS_ASSIGN)) {
            return parseAssignment();
        }
        if (index_ + 1 < tokens_.size() && tokens_[index_ + 1].type == TokenType::LPAREN) {
            return parseExpression();
        }
        if (index_ + 1 < tokens_.size() &&
            (tokens_[index_ + 1].type == TokenType::INCREMENT ||
             tokens_[index_ + 1].type == TokenType::DECREMENT)) {
            return parseAssignment();
        }
        index_ = saved;
    }
    if (check(TokenType::INCREMENT) || check(TokenType::DECREMENT)) {
        return parseAssignment();
    }
    if (check(TokenType::IF)) return parseIfStatement();
    if (check(TokenType::WHILE)) return parseWhileStatement();
    if (check(TokenType::FOR)) return parseForStatement();
    if (check(TokenType::CONTINUE)) return parseContinueStatement();
    if (check(TokenType::BREAK)) return parseBreakStatement();
    if (check(TokenType::COUT) || isStdQualified(TokenType::COUT)) return parsePrintStatement();
    if (check(TokenType::CIN) || isStdQualified(TokenType::CIN)) return parseInputStatement();
    if (check(TokenType::GETLINE) || isStdQualified(TokenType::GETLINE)) return parseGetlineStatement();
    if (check(TokenType::RETURN)) return parseReturnStatement();
    if (check(TokenType::LBRACE)) return parseBlock();

    errors_.push_back("Line " + std::to_string(peek().line) + ": unexpected statement");
    advance();
    return makeNode("UNKNOWN");
}

std::shared_ptr<ASTNode> Parser::parseDeclaration() {
    return parseDeclaration(true);
}

std::shared_ptr<ASTNode> Parser::parseDeclaration(bool consumeSemicolon) {
    std::string type = parseTypeName();
    auto declarations = makeNode("DECLARATION_LIST", type, peek().line);

    do {
        auto identifier = consume(TokenType::IDENTIFIER, "expected identifier in declaration");
        auto declaration = makeNode("DECLARATION", type, identifier.line);
        declaration->addChild(makeNode("IDENTIFIER", identifier.lexeme, identifier.line));

        if (match({TokenType::ASSIGN})) {
            declaration->addChild(parseExpression());
        }
        declarations->addChild(declaration);
    } while (match({TokenType::COMMA}));

    if (consumeSemicolon) {
        consume(TokenType::SEMICOLON, "expected ';' after declaration");
    }

    if (declarations->getChildren().size() == 1) {
        return declarations->getChildren().front();
    }
    return declarations;
}

std::shared_ptr<ASTNode> Parser::parseAssignment() {
    return parseAssignment(true);
}

std::shared_ptr<ASTNode> Parser::parseAssignment(bool consumeSemicolon) {
    const bool prefixIncrement = check(TokenType::INCREMENT) || check(TokenType::DECREMENT);
    Token operation;
    if (prefixIncrement) {
        operation = advance();
    }

    Token identifier = consume(TokenType::IDENTIFIER, "expected identifier in assignment");
    auto assignment = makeNode("ASSIGNMENT", identifier.lexeme, identifier.line);

    if (prefixIncrement || check(TokenType::INCREMENT) || check(TokenType::DECREMENT)) {
        if (!prefixIncrement) {
            operation = advance();
        }
        auto expression = makeNode("BINARY",
            operation.type == TokenType::INCREMENT ? "+" : "-", operation.line);
        expression->addChild(makeNode("IDENTIFIER", identifier.lexeme, identifier.line));
        expression->addChild(makeNode("INTEGER_LITERAL", "1", operation.line));
        assignment->addChild(expression);
    } else if (match({TokenType::PLUS_ASSIGN})) {
        auto expression = makeNode("BINARY", "+", identifier.line);
        expression->addChild(makeNode("IDENTIFIER", identifier.lexeme, identifier.line));
        expression->addChild(parseExpression());
        assignment->addChild(expression);
    } else {
        consume(TokenType::ASSIGN, "expected '=' in assignment");
        assignment->addChild(parseExpression());
    }

    if (consumeSemicolon) {
        consume(TokenType::SEMICOLON, "expected ';' after assignment");
    }
    return assignment;
}

std::shared_ptr<ASTNode> Parser::parseIfStatement() {
    auto ifNode = makeNode("IF");
    consume(TokenType::IF, "expected 'if'");
    consume(TokenType::LPAREN, "expected '(' after if");
    ifNode->addChild(parseExpression());
    consume(TokenType::RPAREN, "expected ')' after condition");
    ifNode->addChild(parseStatement());
    if (match({TokenType::ELSE})) {
        ifNode->addChild(parseStatement());
    }
    return ifNode;
}

std::shared_ptr<ASTNode> Parser::parseWhileStatement() {
    auto whileNode = makeNode("WHILE");
    consume(TokenType::WHILE, "expected 'while'");
    consume(TokenType::LPAREN, "expected '(' after while");
    whileNode->addChild(parseExpression());
    consume(TokenType::RPAREN, "expected ')' after condition");
    whileNode->addChild(parseStatement());
    return whileNode;
}

std::shared_ptr<ASTNode> Parser::parseForStatement() {
    auto forNode = makeNode("FOR");
    consume(TokenType::FOR, "expected 'for'");
    consume(TokenType::LPAREN, "expected '(' after for");

    if (!check(TokenType::SEMICOLON)) {
        if (check(TokenType::INT) || check(TokenType::FLOAT) || check(TokenType::BOOL) ||
            check(TokenType::CHAR) ||
            check(TokenType::STRING_TYPE) || isStdQualified(TokenType::STRING_TYPE)) {
            forNode->addChild(parseDeclaration(false));
        } else {
            forNode->addChild(parseAssignment(false));
        }
    } else {
        forNode->addChild(makeNode("EMPTY"));
    }
    consume(TokenType::SEMICOLON, "expected ';' after for init");

    if (!check(TokenType::SEMICOLON)) {
        forNode->addChild(parseExpression());
    } else {
        forNode->addChild(makeNode("EMPTY"));
    }
    consume(TokenType::SEMICOLON, "expected ';' after for condition");

    if (!check(TokenType::RPAREN)) {
        forNode->addChild(parseAssignment(false));
    } else {
        forNode->addChild(makeNode("EMPTY"));
    }
    consume(TokenType::RPAREN, "expected ')' after for update");
    forNode->addChild(parseStatement());
    return forNode;
}

std::shared_ptr<ASTNode> Parser::parseContinueStatement() {
    Token keyword = consume(TokenType::CONTINUE, "expected 'continue'");
    consume(TokenType::SEMICOLON, "expected ';' after continue");
    return makeNode("CONTINUE", "", keyword.line);
}

std::shared_ptr<ASTNode> Parser::parseBreakStatement() {
    Token keyword = consume(TokenType::BREAK, "expected 'break'");
    consume(TokenType::SEMICOLON, "expected ';' after break");
    return makeNode("BREAK", "", keyword.line);
}

std::shared_ptr<ASTNode> Parser::parsePrintStatement() {
    auto printNode = makeNode("PRINT");
    matchStdQualifier();
    consume(TokenType::COUT, "expected 'cout'");

    while (match({TokenType::SHIFT})) {
        if (check(TokenType::ENDL)) {
            printNode->addChild(makeNode("LITERAL", "endl", peek().line));
            advance();
        } else {
            printNode->addChild(parseExpression());
        }
    }

    consume(TokenType::SEMICOLON, "expected ';' after print statement");
    return printNode;
}

std::shared_ptr<ASTNode> Parser::parseInputStatement() {
    auto inputNode = makeNode("INPUT");
    matchStdQualifier();
    consume(TokenType::CIN, "expected 'cin'");

    while (match({TokenType::SHIFT})) {
        Token identifier = consume(TokenType::IDENTIFIER, "expected variable after input operator");
        if (!identifier.lexeme.empty()) {
            inputNode->addChild(makeNode("IDENTIFIER", identifier.lexeme, identifier.line));
        }
    }

    if (inputNode->getChildren().empty()) {
        errors_.push_back("Line " + std::to_string(peek().line) + ": expected input variable");
    }
    consume(TokenType::SEMICOLON, "expected ';' after input statement");
    return inputNode;
}

std::shared_ptr<ASTNode> Parser::parseGetlineStatement() {
    auto inputNode = makeNode("INPUT_LINE");
    matchStdQualifier();
    consume(TokenType::GETLINE, "expected 'getline'");
    consume(TokenType::LPAREN, "expected '(' after getline");
    matchStdQualifier();
    consume(TokenType::CIN, "expected 'cin' as getline source");
    consume(TokenType::COMMA, "expected ',' after getline source");
    Token identifier = consume(TokenType::IDENTIFIER, "expected destination variable in getline");
    if (!identifier.lexeme.empty()) {
        inputNode->addChild(makeNode("IDENTIFIER", identifier.lexeme, identifier.line));
    }
    consume(TokenType::RPAREN, "expected ')' after getline arguments");
    consume(TokenType::SEMICOLON, "expected ';' after getline");
    return inputNode;
}

std::shared_ptr<ASTNode> Parser::parseReturnStatement() {
    auto returnNode = makeNode("RETURN");
    consume(TokenType::RETURN, "expected 'return'");
    if (!check(TokenType::SEMICOLON)) {
        returnNode->addChild(parseExpression());
    }
    consume(TokenType::SEMICOLON, "expected ';' after return");
    return returnNode;
}

std::shared_ptr<ASTNode> Parser::parseExpression() {
    return parseLogicalOr();
}

std::shared_ptr<ASTNode> Parser::parseLogicalOr() {
    auto left = parseLogicalAnd();
    while (match({TokenType::OR})) {
        Token op = previous();
        auto right = parseLogicalAnd();
        auto node = makeNode("BINARY", op.lexeme, op.line);
        node->addChild(left);
        node->addChild(right);
        left = node;
    }
    return left;
}

std::shared_ptr<ASTNode> Parser::parseLogicalAnd() {
    auto left = parseEquality();
    while (match({TokenType::AND})) {
        Token op = previous();
        auto right = parseEquality();
        auto node = makeNode("BINARY", op.lexeme, op.line);
        node->addChild(left);
        node->addChild(right);
        left = node;
    }
    return left;
}

std::shared_ptr<ASTNode> Parser::parseEquality() {
    auto left = parseComparison();
    while (match({TokenType::EQUAL, TokenType::NOT_EQUAL})) {
        Token op = previous();
        auto right = parseComparison();
        auto node = makeNode("BINARY", op.lexeme, op.line);
        node->addChild(left);
        node->addChild(right);
        left = node;
    }
    return left;
}

std::shared_ptr<ASTNode> Parser::parseComparison() {
    auto left = parseAdditive();
    while (match({TokenType::LESS, TokenType::GREATER, TokenType::LESS_EQUAL, TokenType::GREATER_EQUAL})) {
        Token op = previous();
        auto right = parseAdditive();
        auto node = makeNode("BINARY", op.lexeme, op.line);
        node->addChild(left);
        node->addChild(right);
        left = node;
    }
    return left;
}

std::shared_ptr<ASTNode> Parser::parseAdditive() {
    auto left = parseMultiplicative();
    while (match({TokenType::PLUS, TokenType::MINUS})) {
        Token op = previous();
        auto right = parseMultiplicative();
        auto node = makeNode("BINARY", op.lexeme, op.line);
        node->addChild(left);
        node->addChild(right);
        left = node;
    }
    return left;
}

std::shared_ptr<ASTNode> Parser::parseMultiplicative() {
    auto left = parseUnary();
    while (match({TokenType::MULTIPLY, TokenType::DIVIDE, TokenType::MODULO})) {
        Token op = previous();
        auto right = parseUnary();
        auto node = makeNode("BINARY", op.lexeme, op.line);
        node->addChild(left);
        node->addChild(right);
        left = node;
    }
    return left;
}

std::shared_ptr<ASTNode> Parser::parseUnary() {
    if (match({TokenType::NOT, TokenType::PLUS, TokenType::MINUS})) {
        Token op = previous();
        auto operand = parseUnary();
        auto node = makeNode("UNARY", op.lexeme, op.line);
        node->addChild(operand);
        return node;
    }
    return parsePrimary();
}

std::shared_ptr<ASTNode> Parser::parsePrimary() {
    std::shared_ptr<ASTNode> expression;
    if (match({TokenType::INTEGER_LITERAL, TokenType::FLOAT_LITERAL, TokenType::STRING_LITERAL,
               TokenType::CHARACTER_LITERAL, TokenType::BOOLEAN_LITERAL})) {
        Token literal = previous();
        std::string literalType;
        if (literal.type == TokenType::INTEGER_LITERAL) literalType = "INTEGER_LITERAL";
        else if (literal.type == TokenType::FLOAT_LITERAL) literalType = "FLOAT_LITERAL";
        else if (literal.type == TokenType::STRING_LITERAL) literalType = "STRING_LITERAL";
        else if (literal.type == TokenType::CHARACTER_LITERAL) literalType = "CHARACTER_LITERAL";
        else literalType = "BOOLEAN_LITERAL";
        expression = makeNode(literalType, literal.lexeme, literal.line);
    } else if (check(TokenType::IDENTIFIER)) {
        Token ident = advance();
        expression = makeNode("IDENTIFIER", ident.lexeme, ident.line);
    } else if (match({TokenType::LPAREN})) {
        auto expr = parseExpression();
        consume(TokenType::RPAREN, "expected ')' after expression");
        expression = expr;
    } else {
        errors_.push_back("Line " + std::to_string(peek().line) + ": unexpected token in expression");
        advance();
        return makeNode("UNKNOWN");
    }

    while (true) {
        if (match({TokenType::LBRACKET})) {
            auto index = parseExpression();
            consume(TokenType::RBRACKET, "expected ']' after string index");
            auto stringIndex = makeNode("STRING_INDEX", "", expression->getLine());
            stringIndex->addChild(expression);
            stringIndex->addChild(index);
            expression = stringIndex;
        } else if (match({TokenType::DOT})) {
            Token member = consume(TokenType::IDENTIFIER, "expected string member after '.'");
            if (member.lexeme != "length") {
                errors_.push_back("Line " + std::to_string(member.line) + ": only string 'length()' is supported");
            }
            consume(TokenType::LPAREN, "expected '(' after string member");
            consume(TokenType::RPAREN, "expected ')' after string member");
            auto length = makeNode("STRING_LENGTH", "", member.line);
            length->addChild(expression);
            expression = length;
        } else {
            break;
        }
    }
    return expression;
}

}  // namespace compiler_cpp
