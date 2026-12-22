#include <iostream>
#include <map>
#include <memory>
#include "llvm/IR/Argument.h"
#include "llvm/IR/BasicBlock.h"
#include "llvm/IR/DerivedTypes.h"
#include "llvm/IR/Function.h"
#include "llvm/IR/LLVMContext.h"
#include "llvm/IR/Module.h"
#include "llvm/IR/Constants.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/Verifier.h"

static std::unique_ptr<llvm::LLVMContext> context;
static std::unique_ptr<llvm::IRBuilder<>> builder;
static std::unique_ptr<llvm::Module> module;
static std::map<std::string, llvm::AllocaInst*> named_values;

static void init(const std::string& module_name) {
    context = std::make_unique<llvm::LLVMContext>();
    builder = std::make_unique<llvm::IRBuilder<>>(*context);
    module = std::make_unique<llvm::Module>(module_name, *context);
    named_values.clear();
}

static llvm::Type* convert_type_to_llvm(StaticType t) {
    switch (t.type) {
    case INT:
        return llvm::Type::getInt64Ty(*context);
    case BOOL:
        return llvm::Type::getInt1Ty(*context);
    }
    UNREACHABLE;
}

static llvm::AllocaInst* create_alloca(llvm::Function* fn, llvm::Type* t,
    std::string_view name) {

    // the current hook is restored when this goes out of scope
    llvm::IRBuilderBase::InsertPointGuard guard (*builder);
    builder->SetInsertPoint(&(fn->getEntryBlock()), fn->getEntryBlock().begin());

    return builder->CreateAlloca(t, nullptr, name);
}

static llvm::Value* literal_codegen(const Expr& expr) {

    assert(expr.type.type == INT || expr.type.type == BOOL);

    if (expr.type.type == INT) {
        int value = expr.value.int_value;
        auto int_type = llvm::Type::getInt64Ty(*context);
        return llvm::ConstantInt::get(int_type, value, true);
    }

    if (expr.type.type == BOOL) {
        bool value = expr.value.bool_value;
        auto bool_type = llvm::Type::getInt1Ty(*context);
        return llvm::ConstantInt::get(bool_type, value, true);
    }

    UNREACHABLE;
    return nullptr;
}

static llvm::Value* variable_codegen(const Expr& expr) {
    std::string name = std::string(expr.get_lexeme());
    if (!named_values.contains(name)) {
        std::cerr << "unknown variable name: " << name << std::endl;
        return nullptr;
    }
    llvm::AllocaInst* v = named_values[name];
    return builder->CreateLoad(v->getAllocatedType(), v);
}

static llvm::Value* build_log_negate(llvm::Value* inner) {

    auto bool_type = llvm::Type::getInt1Ty(*context);
    static llvm::Value* zero = llvm::ConstantInt::get(bool_type, false, true);
    return builder->CreateICmpEQ(inner, zero);
}

static llvm::Value* unary_codegen(const Program& program, const Expr& expr) {

    llvm::Value* v = expr_codegen(program, expr.args[0]);

    switch (expr.un_op) {
    case OP_UNARY_NEG:
        return builder->CreateNeg(v);
    case OP_UNARY_LOG_NEG:
        return build_log_negate(v);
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
    case OP_BINARY_EQ: {
        return builder->CreateICmpEQ(lhs_value, rhs_value);
    }
    case OP_BINARY_NE: {
        return builder->CreateICmpNE(lhs_value, rhs_value);
    }
    case OP_BINARY_LT: {
        return builder->CreateICmpSLT(lhs_value, rhs_value);
    }
    case OP_BINARY_LE: {
        return builder->CreateICmpSLE(lhs_value, rhs_value);
    }
    case OP_BINARY_GT: {
        return builder->CreateICmpSGT(lhs_value, rhs_value);
    }
    case OP_BINARY_GE: {
        return builder->CreateICmpSGE(lhs_value, rhs_value);
    }
    default:
        UNREACHABLE;
    }
}

static llvm::Value* fn_call_codegen(const Program& program, const Expr& expr) {

    llvm::Function* callee = module->getFunction(expr.get_lexeme());
    if (!callee) {
        std::cerr << "function " << expr.get_lexeme() << " not defined" << std::endl;
        return nullptr;
    }

    if (callee->arg_size() != expr.args.size()) {
        std::cerr << "function " << expr.get_lexeme() << " needs " <<
            callee ->arg_size() << " arguments" << std::endl;
        return nullptr;
    }

    std::vector<llvm::Value*> args;
    args.reserve(expr.args.size());
    for (ExprId e_id : expr.args) {
        llvm::Value* v = expr_codegen(program, e_id);
        args.push_back(v);
    }

    return builder->CreateCall(callee, args);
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
            return fn_call_codegen(program, expr);
        }
        case INPUT_EXPR: {
        }
        default: {
            UNREACHABLE;
        }
    }
}


static void stmt_codegen(const Program& program, StmtId s_id);

static void var_decl_codegen(const Program& program, const Stmt& s) {

    ExprId e = s.as.decl.expr;
    std::string_view name = s.as.decl.name.lexeme;

    llvm::Value* v = expr_codegen(program, e);
    assert(v);

    llvm::Function* current_fn = builder->GetInsertBlock()->getParent();

    llvm::Type* var_t = convert_type_to_llvm(s.as.decl.type);

    llvm::AllocaInst* alloca = create_alloca(current_fn, var_t, name);
    builder->CreateStore(v, alloca);

    named_values[std::string(name)] = alloca;
}

static void assign_codegen(const Program& program, const Stmt& s) {

    const Expr& lhs = program.ast[s.as.assign.target];
    std::string target = std::string(lhs.get_lexeme());

    llvm::Value* rhs = expr_codegen(program, s.as.assign.expr);

    builder->CreateStore(rhs, named_values[target]);
}

static void ret_codegen(const Program& program, const Stmt& s) {

    ExprId e = s.as.ret_stmt.expr;
    assert (e.valid());
    llvm::Value* v = expr_codegen(program, e);
    assert(v);

    llvm::ReturnInst* r = builder->CreateRet(v);
    assert(r);
    (void)r;
}

static void block_codegen(const Program& program, const Block& b) {
    for (StmtId s : b.inner_stmts) {
        stmt_codegen(program, s);
    }
}

static void if_codegen(const Program& program, const Stmt& s) {

    llvm::Value* guard = expr_codegen(program, s.as.if_stmt.guard);
    assert(guard);

    llvm::Function* current_fn = builder->GetInsertBlock()->getParent();

    bool has_else = s.as.if_stmt.else_branch.valid();

    llvm::BasicBlock* thenbb = llvm::BasicBlock::Create(*context, "if.then", current_fn);
    llvm::BasicBlock* elsebb = has_else ? llvm::BasicBlock::Create(*context, "if.else") : nullptr;
    llvm::BasicBlock* mergebb = llvm::BasicBlock::Create(*context, "if.end");

    builder->CreateCondBr(guard, thenbb, (elsebb ? elsebb : mergebb));

    const Block& then_block = program.ast[s.as.if_stmt.then_branch];
    builder->SetInsertPoint(thenbb);
    block_codegen(program, then_block);

    if (!(builder->GetInsertBlock()->getTerminator())) {
        // jump to merge if no terminator inside the generated block
        builder->CreateBr(mergebb);
    }

    // has else branch
    if (s.as.if_stmt.else_branch.valid()) {
        current_fn->insert(current_fn->end(), elsebb);

        const Block& else_block = program.ast[s.as.if_stmt.else_branch];
        builder->SetInsertPoint(elsebb);
        block_codegen(program, else_block);

        if (!(builder->GetInsertBlock()->getTerminator())) {
            builder->CreateBr(mergebb);
        }
    }

    current_fn->insert(current_fn->end(), mergebb);

    // it automatically hooks at the end of the specified block
    builder->SetInsertPoint(mergebb);
}

static void while_codegen(const Program& program, const Stmt& s) {

    llvm::Function* current_fn = builder->GetInsertBlock()->getParent();

    // condition block -> then block -> after loop block

    llvm::BasicBlock* eval_cond_bb = llvm::BasicBlock::Create(*context, "while.cond");
    llvm::BasicBlock* then_bb = llvm::BasicBlock::Create(*context, "while.body");
    llvm::BasicBlock* after_bb = llvm::BasicBlock::Create(*context, "while.end");

    builder->CreateBr(eval_cond_bb);

    current_fn->insert(current_fn->end(), eval_cond_bb);
    builder->SetInsertPoint(eval_cond_bb);

    llvm::Value* guard = expr_codegen(program, s.as.while_stmt.guard);
    assert(guard);

    builder->CreateCondBr(guard, then_bb, after_bb);

    const Block& then_block = program.ast[s.as.while_stmt.then_branch];

    current_fn->insert(current_fn->end(), then_bb);
    builder->SetInsertPoint(then_bb);

    block_codegen(program, then_block);

    if (!(builder->GetInsertBlock()->getTerminator())) {

        // jump to start if no terminator
        builder->CreateBr(eval_cond_bb);
    }

    current_fn->insert(current_fn->end(), after_bb);
    builder->SetInsertPoint(after_bb);
}


static void stmt_codegen(const Program& program, StmtId s_id) {

    assert(s_id.valid());
    const Stmt& s = program.ast[s_id];
    switch (s.kind) {
    case DECL_STMT: {
        var_decl_codegen(program, s);
        break;
    }
    case RET_STMT: {
        ret_codegen(program, s);
        break;
    }
    case BLOCK_STMT: {
        BlockId b_id = s.as.block_stmt.block;
        const Block& block = program.ast[b_id];
        block_codegen(program, block);
        break;
    }
    case ASSIGN_STMT: {
        assign_codegen(program, s);
        break;
    }
    case IF_STMT: {
        if_codegen(program, s);
        break;
    }
    case WHILE_STMT: {
        while_codegen(program, s);
        break;
    }
    case EXPR_STMT:
    case ASSERT_STMT:
    default:
        UNSUPPORTED;
    }
}


static llvm::Function* fn_proto_codegen(const Program& program, const FunctionPrototype& proto) {

    std::vector<llvm::Type*> param_types;
    for (const auto& param: proto.formals) {
        // StaticType t = param.type;
        llvm::Type* t = convert_type_to_llvm(param.type);
        param_types.push_back(t);
    }

    llvm::Type* ret_type = convert_type_to_llvm(proto.return_type);
    assert(ret_type);

    llvm::FunctionType* fn_type =
        llvm::FunctionType::get(ret_type, param_types, false);
    assert(fn_type);

    llvm::Function* fn =
        llvm::Function::Create(fn_type, llvm::Function::ExternalLinkage,
                proto.name, module.get());
    assert(fn);

    usize i = 0U;
    for (auto& param: fn->args()) {
        param.setName(proto.formals[i].name);
        ++i;
    }

    return fn;
}

static llvm::Function* fn_codegen(const Program& program, const FunctionDef& def) {

    std::cout << "generating ir for function " << def.proto.name << std::endl;

    llvm::Function* decl = fn_proto_codegen(program, def.proto);
    assert(decl);
    llvm::BasicBlock* bb = llvm::BasicBlock::Create(*context, "entry", decl);
    assert(bb);
    builder->SetInsertPoint(bb);

    named_values.clear();

    for (llvm::Argument& param: decl->args()) {
        std::string name (param.getName());

        llvm::AllocaInst* slot = create_alloca(decl, param.getType(), name);
        builder->CreateStore(&param, slot);

        named_values[name] = slot;
    }

    stmt_codegen(program, def.body);

    module->print(llvm::outs(), nullptr);

    if (llvm::verifyFunction(*decl, &llvm::errs())) {
        decl->eraseFromParent();
        return nullptr;
    }

    return decl;
}

void program_codegen(const Program &program) {

    init("main_module");

    for (FuncId f_id : program.func_defs) {
        fn_codegen(program, program.ast[f_id]);
    }

    // module->print(llvm::outs(), nullptr);
}



