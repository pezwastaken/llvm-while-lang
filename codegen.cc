#include <map>
#include <memory>

static std::unique_ptr<llvm::LLVMContext> TheContext;
static std::unique_ptr<llvm::AttrBuilder> Builder;
static std::unique_ptr<llvm::Module> TheModule;
static std::map<std::string, llvm::Value*> NamedValues;
