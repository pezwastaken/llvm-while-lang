#pragma once

#include <cassert>
#include <cstdint>
#include <string>
#include <vector>


struct ExprId {
    usize id = SIZE_MAX;

    bool valid() const {
        return id != SIZE_MAX;
    }
};

struct StmtId {
    usize id = SIZE_MAX;

    bool valid() const {
        return id != SIZE_MAX;
    }
};

struct FuncId {
    usize id = SIZE_MAX;

    bool valid() const {
        return id != SIZE_MAX;
    }
};

struct BlockId {
    usize id = SIZE_MAX;

    bool valid() const {
        return id != SIZE_MAX;
    }
};

enum ExprKind {
    INVALID_EXPR,
    LITERAL_EXPR,
    IDENTIFIER_EXPR,
    UNARY_EXPR,
    BINARY_EXPR,
    FN_CALL,
    INPUT_EXPR,
};

enum UnaryOperatorKind {
    OP_UNARY_NEG,
    OP_UNARY_LOG_NEG,
    OP_UNARY_ASSERT,
    OP_UNARY_INPUT_INT,
};

enum BinaryOperatorKind {
    OP_BINARY_ADD,
    OP_BINARY_DIFF,
    OP_BINARY_MUL,
    OP_BINARY_DIV,
    OP_BINARY_EQ,
    OP_BINARY_NE,
    OP_BINARY_LT,
    OP_BINARY_LE,
    OP_BINARY_GT,
    OP_BINARY_GE,
    OP_BINARY_LOG_AND,
    OP_BINARY_LOG_OR,
};

struct Expr {

    ExprKind kind;
    Token token;        // identifiers, fn calls
    StaticType type;

    union ExprValue {
        i32 int_value;
        bool bool_value;
    } value;

    UnaryOperatorKind un_op;
    BinaryOperatorKind bin_op;
    // ExprId left;
    // ExprId right;

    std::vector<ExprId> args;

    std::string_view get_lexeme() const {
        return token.lexeme;
    }

};

enum StmtKind {
    EXPR_STMT,
    ASSERT_STMT,
    ASSIGN_STMT,
    DECL_STMT,
    RET_STMT,
    IF_STMT,
    WHILE_STMT,
    BLOCK_STMT,
};

struct Stmt {

    StmtKind kind;
    Token token;

    union StmtData {

        struct { ExprId expr; } expr;
        struct { Token name; StaticType type; ExprId expr; } decl;
        struct { ExprId target; ExprId expr; } assign;
        struct { ExprId expr; } ret_stmt;
        struct { ExprId guard; BlockId then_branch; BlockId else_branch; } if_stmt;
        struct { ExprId guard; BlockId then_branch; } while_stmt;
        struct { BlockId block; } block_stmt;

        // explicit StmtData() {
        //     expr.expr = ExprId();
        // }
        //
        // ~StmtData() { }
    } as;

    // explicit Stmt(StmtKind k, Token t) : kind(k), token(t) {
    //
    // }
};

struct Block {
    std::vector<StmtId> inner_stmts;
};

struct FunctionParameter {
    StaticType type;
    std::string name;
};

struct FunctionPrototype {
    std::string name;
    StaticType return_type;
    std::vector<FunctionParameter> formals;
};

struct FunctionDef {
    FunctionPrototype proto;
    StmtId body;
};

struct Ast {
    std::vector<Expr> exprs;
    std::vector<Stmt> stmts;
    std::vector<FunctionDef> funcs;
    std::vector<Block> blocks;

    ExprId add(const Expr& e) {
        exprs.push_back(e);
        return {exprs.size() - 1};
    }

    StmtId add(const Stmt& s) {
        stmts.push_back(s);
        return {stmts.size() - 1};
    }

    FuncId add(const FunctionDef& f) {
        funcs.push_back(f);
        return {funcs.size() - 1};
    }

    BlockId add(const Block& b) {
        blocks.push_back(b);
        return {blocks.size() - 1};
    }

    const Expr& operator[](ExprId id) const {
        assert(id.valid());
        assert(id.id < exprs.size());
        return exprs[id.id];
    }

    // Expr& get_expr_mut(ExprId id) {
    //     assert(id.valid());
    //     assert(id.id < exprs.size());
    //     return exprs[id.id];
    // }

    const Stmt& operator[](StmtId id) const {
        assert(id.valid());
        assert(id.id < stmts.size());
        return stmts[id.id];
    }

    const FunctionDef& operator[](FuncId id) const {
        assert(id.valid());
        assert(id.id < funcs.size());
        return funcs[id.id];
    }

    const Block& operator[](BlockId id) const {
        assert(id.valid());
        assert(id.id < blocks.size());
        return blocks[id.id];
    }
};

struct Parser {
    Ast ast;
    const std::vector<Token>& tokens;
    usize pos;

    static Parser make(const std::vector<Token>& tokens) {
        return Parser {.ast = {}, .tokens = tokens, .pos = 0U};
    }
};

struct Program {
    std::vector<FuncId> func_defs;
    const Ast& ast;
};


Program parse_program(Parser& parser);
std::string dump_program(const Program& program);


