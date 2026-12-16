#include <iostream>
#include <map>
#include <memory>
#include "llvm/IR/LLVMContext.h"
#include "llvm/IR/Module.h"
#include "llvm/IR/Constants.h"
#include "llvm/IR/IRBuilder.h"

static std::unique_ptr<llvm::LLVMContext> context;
static std::unique_ptr<llvm::IRBuilder<>> builder;
static std::unique_ptr<llvm::Module> module;
static std::map<std::string, llvm::Value*> named_values;

static llvm::Value* literal_codegen(const Expr& expr) {
    int value = expr.value.int_value;
    auto int_type = llvm::Type::getInt32Ty(*context);
    return llvm::ConstantInt::get(int_type, value, true);
}

static llvm::Value* variable_codegen(const Expr& expr) {
    std::string name = std::string(expr.get_lexeme());
    llvm::Value* v = named_values[name];
    if (v == nullptr) {
        std::cerr << "unknown variable name: " << name << std::endl;
    }
    return v;
}

static llvm::Value* unary_codegen(const Program& program, const Expr& expr) {

    llvm::Value* v = expr_codegen(program, expr.args[0]);
    switch (expr.un_op) {
    case OP_UNARY_NEG:
        return builder->CreateNeg(v);
    default:
        UNSUPPORTED;
    }
}

static llvm::Value* binary_codegen(const Program& program, const Expr& expr) {

    llvm::Value* lhs_value = expr_codegen(program, expr.args[0]);
    llvm::Value* rhs_value = expr_codegen(program, expr.args[1]);

    switch (expr.bin_op) {
    case OP_BINARY_ADD: {
        return builder->CreateAdd(lhs_value, rhs_value);
    }
    case OP_BINARY_DIFF: {
        return builder->CreateSub(lhs_value, rhs_value);
    }
    case OP_BINARY_MUL: {
        return builder->CreateMul(lhs_value, rhs_value);
    }
    case OP_BINARY_DIV: {
        return builder->CreateSDiv(lhs_value, rhs_value);
    }
    default:
        UNREACHABLE;
    }
}

llvm::Value* expr_codegen(const Program& program, ExprId expr_id) {

    assert(expr_id.valid());
    const Expr& expr = program.ast[expr_id];

    switch(expr.kind) {
        case LITERAL_EXPR: {
            return literal_codegen(expr);
        }
        case IDENTIFIER_EXPR: {
            return variable_codegen(expr);
        }
        case UNARY_EXPR: {
            return unary_codegen(program, expr);
        }
        case BINARY_EXPR: {
            return binary_codegen(program, expr);
        }
        case FN_CALL: {
        }
        case INPUT_EXPR: {
        }
        default: {
            UNREACHABLE;
        }
    }

}


