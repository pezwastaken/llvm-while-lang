#pragma once

#include "llvm/IR/LLVMContext.h"
#include "llvm/IR/Module.h"

llvm::Value* expr_codegen(const Program& program, ExprId expr_id);

