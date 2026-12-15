
#include "llvm/IR/LLVMContext.h"
#include "llvm/IR/Module.h"
#include <iostream>

int main() {
    llvm::LLVMContext ctx;
    llvm::Module mod("test", ctx);
    mod.print(llvm::outs(), nullptr);
}


