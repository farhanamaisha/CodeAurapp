#include "ProgramExecutor.hpp"

#include <cmath>
#include <cstdint>
#include <limits>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <variant>
#include <vector>

namespace compiler_cpp {

namespace {

using Value = std::variant<std::int32_t, double, bool, char, std::string>;

struct Variable {
    std::string type;
    Value value;
};

constexpr std::size_t kMaxSteps = 1'000'000;
constexpr std::size_t kMaxOutputBytes = 1'048'576;

std::string runtimeMessage(const std::shared_ptr<ASTNode>& node, const std::string& message) {
    return "Runtime Error: Line " + std::to_string(node ? node->getLine() : 1) + ": " + message;
}

bool isNumeric(const Value& value) {
    return std::holds_alternative<std::int32_t>(value) ||
        std::holds_alternative<double>(value);
}

double asDouble(const Value& value) {
    if (std::holds_alternative<std::int32_t>(value)) {
        return static_cast<double>(std::get<std::int32_t>(value));
    }
    return std::get<double>(value);
}

bool isInteger(const Value& value) {
    return std::holds_alternative<std::int32_t>(value);
}

}  // namespace

struct ProgramExecutor::Impl {
    explicit Impl(const std::string& input) : inputStream(input) {}

    std::string run(const std::shared_ptr<ASTNode>& root) {
        executeNode(root);
        return output;
    }

    void tick(const std::shared_ptr<ASTNode>& node) {
        if (++steps > kMaxSteps) {
            throw std::runtime_error(runtimeMessage(node, "execution step limit exceeded."));
        }
    }

    void executeNode(const std::shared_ptr<ASTNode>& node) {
        if (!node || returned || continuing || breaking) {
            return;
        }
        tick(node);

        const auto& type = node->getType();
        const auto& children = node->getChildren();

        if (type == "PROGRAM" || type == "MAIN_FUNCTION" || type == "DECLARATION_LIST") {
            for (const auto& child : children) {
                executeNode(child);
                if (returned || continuing || breaking) return;
            }
            return;
        }
        if (type == "BLOCK") {
            scopes.emplace_back();
            for (const auto& child : children) {
                executeNode(child);
                if (returned || continuing || breaking) break;
            }
            scopes.pop_back();
            return;
        }
        if (type == "DECLARATION") {
            declare(node);
            return;
        }
        if (type == "ASSIGNMENT") {
            assign(node->getValue(), evaluate(children.front()), node);
            return;
        }
        if (type == "PRINT") {
            for (const auto& child : children) {
                if (child->getType() == "LITERAL" && child->getValue() == "endl") {
                    appendOutput("\n", node);
                } else {
                    appendOutput(valueToString(evaluate(child)), node);
                }
            }
            return;
        }
        if (type == "INPUT") {
            for (const auto& child : children) {
                readValue(child->getValue(), child, false);
            }
            return;
        }
        if (type == "INPUT_LINE") {
            if (!children.empty()) {
                readValue(children.front()->getValue(), children.front(), true);
            }
            return;
        }
        if (type == "IF") {
            if (children.size() < 2) {
                throw std::runtime_error(runtimeMessage(node, "invalid if statement."));
            }
            if (asBool(evaluate(children.front()), node)) {
                executeNode(children[1]);
            } else if (children.size() > 2) {
                executeNode(children[2]);
            }
            return;
        }
        if (type == "WHILE") {
            if (children.size() < 2) {
                throw std::runtime_error(runtimeMessage(node, "invalid while statement."));
            }
            while (asBool(evaluate(children.front()), node) && !returned) {
                tick(node);
                executeNode(children[1]);
                if (breaking) {
                    breaking = false;
                    break;
                }
                continuing = false;
            }
            return;
        }
        if (type == "FOR") {
            executeFor(node);
            return;
        }
        if (type == "RETURN") {
            if (!children.empty()) {
                evaluate(children.front());
            }
            returned = true;
            return;
        }
        if (type == "CONTINUE") {
            continuing = true;
            return;
        }
        if (type == "BREAK") {
            breaking = true;
            return;
        }
        if (type == "EMPTY") {
            return;
        }

        throw std::runtime_error(runtimeMessage(node, "unsupported statement '" + type + "'."));
    }

    void executeFor(const std::shared_ptr<ASTNode>& node) {
        const auto& children = node->getChildren();
        if (children.size() < 4) {
            throw std::runtime_error(runtimeMessage(node, "invalid for statement."));
        }

        scopes.emplace_back();
        executeNode(children[0]);
        while (!returned &&
               (children[1]->getType() == "EMPTY" || asBool(evaluate(children[1]), node))) {
            tick(node);
            executeNode(children[3]);
            if (returned) break;
            if (breaking) {
                breaking = false;
                break;
            }
            continuing = false;
            executeNode(children[2]);
        }
        scopes.pop_back();
    }

    void declare(const std::shared_ptr<ASTNode>& node) {
        const auto& children = node->getChildren();
        if (children.empty()) {
            throw std::runtime_error(runtimeMessage(node, "invalid declaration."));
        }

        Value initialValue;
        if (node->getValue() == "int") initialValue = std::int32_t{0};
        else if (node->getValue() == "float") initialValue = 0.0;
        else if (node->getValue() == "bool") initialValue = false;
        else if (node->getValue() == "char") initialValue = '\0';
        else if (node->getValue() == "string") initialValue = std::string{};
        else throw std::runtime_error(runtimeMessage(node, "unsupported variable type."));

        if (children.size() > 1) {
            initialValue = convertValue(evaluate(children.back()), node->getValue(), node);
        }

        if (scopes.empty()) scopes.emplace_back();
        scopes.back()[children.front()->getValue()] = {node->getValue(), std::move(initialValue)};
    }

    void assign(const std::string& name, const Value& value, const std::shared_ptr<ASTNode>& node) {
        Variable* variable = findVariable(name);
        if (!variable) {
            throw std::runtime_error(runtimeMessage(node, "undeclared variable '" + name + "'."));
        }
        variable->value = convertValue(value, variable->type, node);
    }

    Variable* findVariable(const std::string& name) {
        for (auto scope = scopes.rbegin(); scope != scopes.rend(); ++scope) {
            auto variable = scope->find(name);
            if (variable != scope->end()) return &variable->second;
        }
        return nullptr;
    }

    Value evaluate(const std::shared_ptr<ASTNode>& node) {
        if (!node) {
            throw std::runtime_error(runtimeMessage(node, "invalid expression."));
        }
        tick(node);

        const auto& type = node->getType();
        const auto& value = node->getValue();
        const auto& children = node->getChildren();

        if (type == "IDENTIFIER") {
            Variable* variable = findVariable(value);
            if (!variable) {
                throw std::runtime_error(runtimeMessage(node, "undeclared variable '" + value + "'."));
            }
            return variable->value;
        }
        if (type == "BOOLEAN_LITERAL") return value == "true";
        if (type == "CHARACTER_LITERAL") {
            if (value.size() != 1) {
                throw std::runtime_error(runtimeMessage(node, "invalid character literal."));
            }
            return value.front();
        }
        if (type == "STRING_LITERAL" || type == "LITERAL") return value;
        if (type == "STRING_LENGTH") {
            const Value stringValue = evaluate(children.front());
            if (!std::holds_alternative<std::string>(stringValue)) {
                throw std::runtime_error(runtimeMessage(node, "length() requires a string value."));
            }
            const std::size_t length = std::get<std::string>(stringValue).size();
            if (length > static_cast<std::size_t>(std::numeric_limits<std::int32_t>::max())) {
                throw std::runtime_error(runtimeMessage(node, "string length is out of range."));
            }
            return static_cast<std::int32_t>(length);
        }
        if (type == "STRING_INDEX") {
            const Value stringValue = evaluate(children.front());
            const Value indexValue = evaluate(children.back());
            if (!std::holds_alternative<std::string>(stringValue) || !isInteger(indexValue)) {
                throw std::runtime_error(runtimeMessage(node, "string indexing requires a string and integer index."));
            }
            const std::string& string = std::get<std::string>(stringValue);
            const std::int32_t index = std::get<std::int32_t>(indexValue);
            if (index < 0 || static_cast<std::size_t>(index) >= string.size()) {
                throw std::runtime_error(runtimeMessage(node, "string index is out of range."));
            }
            return string[static_cast<std::size_t>(index)];
        }
        if (type == "FLOAT_LITERAL") {
            try {
                return std::stod(value);
            } catch (const std::invalid_argument&) {
                throw std::runtime_error(runtimeMessage(node, "invalid floating-point literal."));
            } catch (const std::out_of_range&) {
                throw std::runtime_error(runtimeMessage(node, "invalid floating-point literal."));
            }
        }
        if (type == "INTEGER_LITERAL") {
            try {
                const long long parsed = std::stoll(value);
                if (parsed < std::numeric_limits<std::int32_t>::min() ||
                    parsed > std::numeric_limits<std::int32_t>::max()) {
                    throw std::out_of_range("integer literal");
                }
                return static_cast<std::int32_t>(parsed);
            } catch (const std::invalid_argument&) {
                throw std::runtime_error(runtimeMessage(node, "integer literal is out of range."));
            } catch (const std::out_of_range&) {
                throw std::runtime_error(runtimeMessage(node, "integer literal is out of range."));
            }
        }
        if (type == "LITERAL") return value;
        if (type == "UNARY") {
            if (children.empty()) {
                throw std::runtime_error(runtimeMessage(node, "invalid unary expression."));
            }
            return evaluateUnary(value, evaluate(children.front()), node);
        }
        if (type == "BINARY") {
            if (children.size() < 2) {
                throw std::runtime_error(runtimeMessage(node, "invalid binary expression."));
            }
            const Value left = evaluate(children.front());
            if (value == "&&" && !asBool(left, node)) return false;
            if (value == "||" && asBool(left, node)) return true;
            const Value right = evaluate(children.back());
            return evaluateBinary(value, left, right, node);
        }

        throw std::runtime_error(runtimeMessage(node, "unsupported expression '" + type + "'."));
    }

    Value evaluateUnary(const std::string& op, const Value& operand, const std::shared_ptr<ASTNode>& node) {
        if (op == "!") return !asBool(operand, node);
        if (!isNumeric(operand)) {
            throw std::runtime_error(runtimeMessage(node, "unary operator requires a numeric value."));
        }
        if (op == "+") return operand;
        if (op == "-" && isInteger(operand)) {
            const auto number = std::get<std::int32_t>(operand);
            if (number == std::numeric_limits<std::int32_t>::min()) {
                throw std::runtime_error(runtimeMessage(node, "integer overflow."));
            }
            return static_cast<std::int32_t>(-number);
        }
        if (op == "-") return -std::get<double>(operand);
        throw std::runtime_error(runtimeMessage(node, "unsupported unary operator '" + op + "'."));
    }

    Value evaluateBinary(const std::string& op, const Value& left, const Value& right,
                         const std::shared_ptr<ASTNode>& node) {
        if (op == "&&") return asBool(left, node) && asBool(right, node);
        if (op == "||") return asBool(left, node) || asBool(right, node);

        if (op == "==" || op == "!=") {
            bool equal = false;
            if (isNumeric(left) && isNumeric(right)) {
                equal = asDouble(left) == asDouble(right);
            } else if (left.index() == right.index()) {
                equal = left == right;
            }
            return op == "==" ? equal : !equal;
        }

        if (std::holds_alternative<char>(left) && std::holds_alternative<char>(right)) {
            const char lhs = std::get<char>(left);
            const char rhs = std::get<char>(right);
            if (op == "<") return lhs < rhs;
            if (op == ">") return lhs > rhs;
            if (op == "<=") return lhs <= rhs;
            if (op == ">=") return lhs >= rhs;
        }

        if (!isNumeric(left) || !isNumeric(right)) {
            throw std::runtime_error(runtimeMessage(node, "operator '" + op + "' requires numeric operands."));
        }

        if (op == "<") return asDouble(left) < asDouble(right);
        if (op == ">") return asDouble(left) > asDouble(right);
        if (op == "<=") return asDouble(left) <= asDouble(right);
        if (op == ">=") return asDouble(left) >= asDouble(right);

        if (isInteger(left) && isInteger(right)) {
            const std::int64_t lhs = std::get<std::int32_t>(left);
            const std::int64_t rhs = std::get<std::int32_t>(right);
            std::int64_t result = 0;
            if (op == "+") result = lhs + rhs;
            else if (op == "-") result = lhs - rhs;
            else if (op == "*") result = lhs * rhs;
            else if (op == "/") {
                if (rhs == 0) throw std::runtime_error(runtimeMessage(node, "division by zero."));
                result = lhs / rhs;
            } else if (op == "%") {
                if (rhs == 0) throw std::runtime_error(runtimeMessage(node, "modulo by zero."));
                result = lhs % rhs;
            } else {
                throw std::runtime_error(runtimeMessage(node, "unsupported operator '" + op + "'."));
            }
            if (result < std::numeric_limits<std::int32_t>::min() ||
                result > std::numeric_limits<std::int32_t>::max()) {
                throw std::runtime_error(runtimeMessage(node, "integer overflow."));
            }
            return static_cast<std::int32_t>(result);
        }

        const double lhs = asDouble(left);
        const double rhs = asDouble(right);
        double result = 0;
        if (op == "+") result = lhs + rhs;
        else if (op == "-") result = lhs - rhs;
        else if (op == "*") result = lhs * rhs;
        else if (op == "/") {
            if (rhs == 0.0) throw std::runtime_error(runtimeMessage(node, "division by zero."));
            result = lhs / rhs;
        } else {
            throw std::runtime_error(runtimeMessage(node, "unsupported operator '" + op + "'."));
        }
        if (!std::isfinite(result)) {
            throw std::runtime_error(runtimeMessage(node, "floating-point overflow."));
        }
        return result;
    }

    bool asBool(const Value& value, const std::shared_ptr<ASTNode>& node) const {
        if (!std::holds_alternative<bool>(value)) {
            throw std::runtime_error(runtimeMessage(node, "condition is not boolean."));
        }
        return std::get<bool>(value);
    }

    Value convertValue(const Value& value, const std::string& targetType,
                       const std::shared_ptr<ASTNode>& node) const {
        if (targetType == "float" && std::holds_alternative<std::int32_t>(value)) {
            return static_cast<double>(std::get<std::int32_t>(value));
        }
        if ((targetType == "int" && std::holds_alternative<std::int32_t>(value)) ||
            (targetType == "float" && std::holds_alternative<double>(value)) ||
            (targetType == "bool" && std::holds_alternative<bool>(value)) ||
            (targetType == "char" && std::holds_alternative<char>(value)) ||
            (targetType == "string" && std::holds_alternative<std::string>(value))) {
            return value;
        }
        throw std::runtime_error(runtimeMessage(node, "value type does not match variable type."));
    }

    void readValue(const std::string& name, const std::shared_ptr<ASTNode>& node, bool line) {
        Variable* variable = findVariable(name);
        if (!variable) {
            throw std::runtime_error(runtimeMessage(node, "undeclared variable '" + name + "'."));
        }

        if (variable->type == "string") {
            std::string value;
            const bool read = line ? static_cast<bool>(std::getline(inputStream, value))
                                   : static_cast<bool>(inputStream >> value);
            if (!read) {
                throw std::runtime_error(runtimeMessage(node, "no input available for '" + name + "'."));
            }
            variable->value = std::move(value);
            return;
        }
        if (variable->type == "int") {
            long long value = 0;
            if (!(inputStream >> value) ||
                value < std::numeric_limits<std::int32_t>::min() ||
                value > std::numeric_limits<std::int32_t>::max()) {
                throw std::runtime_error(runtimeMessage(node, "invalid or missing integer input for '" + name + "'."));
            }
            variable->value = static_cast<std::int32_t>(value);
            return;
        }
        if (variable->type == "float") {
            double value = 0;
            if (!(inputStream >> value) || !std::isfinite(value)) {
                throw std::runtime_error(runtimeMessage(node, "invalid or missing numeric input for '" + name + "'."));
            }
            variable->value = value;
            return;
        }
        if (variable->type == "bool") {
            int value = 0;
            if (!(inputStream >> value)) {
                throw std::runtime_error(runtimeMessage(node, "invalid or missing boolean input for '" + name + "'."));
            }
            variable->value = value != 0;
        }
    }

    std::string valueToString(const Value& value) const {
        if (std::holds_alternative<std::string>(value)) return std::get<std::string>(value);
        if (std::holds_alternative<bool>(value)) return std::get<bool>(value) ? "1" : "0";
        if (std::holds_alternative<char>(value)) return std::string(1, std::get<char>(value));
        std::ostringstream stream;
        if (std::holds_alternative<std::int32_t>(value)) {
            stream << std::get<std::int32_t>(value);
        } else {
            stream << std::get<double>(value);
        }
        return stream.str();
    }

    void appendOutput(const std::string& value, const std::shared_ptr<ASTNode>& node) {
        if (value.size() > kMaxOutputBytes - output.size()) {
            throw std::runtime_error(runtimeMessage(node, "program output limit exceeded."));
        }
        output += value;
    }

    std::istringstream inputStream;
    std::vector<std::map<std::string, Variable>> scopes;
    std::string output;
    std::size_t steps{0};
    bool returned{false};
    bool continuing{false};
    bool breaking{false};
};

ProgramExecutor::ProgramExecutor(const std::string& input)
    : impl_(std::make_unique<Impl>(input)) {}

ProgramExecutor::~ProgramExecutor() = default;

std::string ProgramExecutor::execute(const std::shared_ptr<ASTNode>& root) {
    return impl_->run(root);
}

const std::string& ProgramExecutor::getOutput() const {
    return impl_->output;
}

}  // namespace compiler_cpp
