#pragma once

#include <memory>
#include <string>

#include "../ast/ASTNode.hpp"

namespace compiler_cpp {

class ProgramExecutor {
public:
    explicit ProgramExecutor(const std::string& input);
    ~ProgramExecutor();

    std::string execute(const std::shared_ptr<ASTNode>& root);
    const std::string& getOutput() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace compiler_cpp
