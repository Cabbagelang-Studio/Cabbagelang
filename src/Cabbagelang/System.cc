// MIT License
//
// Copyright (c) 2027 Cabbagelang Studio
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in all
// copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
// SOFTWARE.

#include <Cabbagelang/System.h>
#include <llvm/IR/Function.h>
#include <llvm/IR/Module.h>
#include <string>
#include <utility>
#include <vector>

namespace cabbagelang {

namespace {

llvm::Value* stringData(llvm::IRBuilder<>& builder, llvm::Type* stringType, llvm::Value* string) {
    return builder.CreateLoad(getPtr(builder.getContext()), builder.CreateStructGEP(stringType, string, 1));
}

llvm::Type* llvmType(llvm::LLVMContext& context, const std::string& typeName) {
    if (typeName == "int") return llvm::Type::getInt32Ty(context);
    if (typeName == "void") return llvm::Type::getVoidTy(context);
    return getPtr(context);
}

llvm::Function* declareMethod(llvm::Module* module, llvm::LLVMContext& context,
                              std::unordered_map<std::string, codegen::Function*>& functions,
                              const std::string& name, const std::string& returnType,
                              const std::vector<std::pair<std::string, std::string>>& arguments) {
    codegen::Function* meta = new codegen::Function(name, returnType);
    functions[name] = meta;

    std::vector<llvm::Type*> parameterTypes;
    for (const std::pair<std::string, std::string>& argument : arguments) {
        meta->addArgument(argument.first, argument.second);
        parameterTypes.push_back(llvmType(context, argument.second));
    }

    llvm::FunctionType* funcType = llvm::FunctionType::get(
        llvmType(context, returnType), parameterTypes, false);
    llvm::Function* func = llvm::Function::Create(funcType, llvm::Function::ExternalLinkage, name, module);
    for (size_t i = 0; i < arguments.size(); i++) {
        func->getArg(i)->setName(arguments[i].first);
    }
    return func;
}

void defineSystemSystem(llvm::Module* module, llvm::LLVMContext& context,
                        std::unordered_map<std::string, codegen::Function*>& functions,
                        const std::unordered_map<std::string, llvm::Type*>& types) {
    llvm::Function* func = declareMethod(module, context, functions, "System.system", "int",
                                         {{"command", "String"}});

    llvm::FunctionType* runtimeType = llvm::FunctionType::get(
        llvm::Type::getInt32Ty(context), {getPtr(context)}, false);
    llvm::FunctionCallee runtime = module->getOrInsertFunction("__cabbagelang_system_system", runtimeType);

    llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", func);
    llvm::IRBuilder<> builder(entry);
    llvm::Value* commandData = stringData(builder, types.at("String"), func->getArg(0));
    builder.CreateRet(builder.CreateCall(runtime, {commandData}));
}

void defineSystemGetenv(llvm::Module* module, llvm::LLVMContext& context,
                        std::unordered_map<std::string, codegen::Function*>& functions,
                        const std::unordered_map<std::string, llvm::Type*>& types) {
    llvm::Function* func = declareMethod(module, context, functions, "System.getenv", "String",
                                         {{"name", "String"}});

    llvm::FunctionType* runtimeType = llvm::FunctionType::get(
        getPtr(context), {getPtr(context)}, false);
    llvm::FunctionCallee runtime = module->getOrInsertFunction("__cabbagelang_system_getenv", runtimeType);

    llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", func);
    llvm::IRBuilder<> builder(entry);
    llvm::Value* nameData = stringData(builder, types.at("String"), func->getArg(0));
    builder.CreateRet(builder.CreateCall(runtime, {nameData}));
}

void defineSystemSetenv(llvm::Module* module, llvm::LLVMContext& context,
                        std::unordered_map<std::string, codegen::Function*>& functions,
                        const std::unordered_map<std::string, llvm::Type*>& types) {
    llvm::Function* func = declareMethod(module, context, functions, "System.setenv", "int",
                                         {{"name", "String"}, {"value", "String"}, {"overwrite", "int"}});

    llvm::FunctionType* runtimeType = llvm::FunctionType::get(
        llvm::Type::getInt32Ty(context), {getPtr(context), getPtr(context), llvm::Type::getInt32Ty(context)}, false);
    llvm::FunctionCallee runtime = module->getOrInsertFunction("__cabbagelang_system_setenv", runtimeType);

    llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", func);
    llvm::IRBuilder<> builder(entry);
    llvm::Value* nameData = stringData(builder, types.at("String"), func->getArg(0));
    llvm::Value* valueData = stringData(builder, types.at("String"), func->getArg(1));
    builder.CreateRet(builder.CreateCall(runtime, {nameData, valueData, func->getArg(2)}));
}

void defineSystemPlatform(llvm::Module* module, llvm::LLVMContext& context,
                          std::unordered_map<std::string, codegen::Function*>& functions) {
    llvm::Function* func = declareMethod(module, context, functions, "System.platform", "String", {});

    llvm::FunctionType* runtimeType = llvm::FunctionType::get(getPtr(context), {}, false);
    llvm::FunctionCallee runtime = module->getOrInsertFunction("__cabbagelang_system_platform", runtimeType);

    llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", func);
    llvm::IRBuilder<> builder(entry);
    builder.CreateRet(builder.CreateCall(runtime));
}

void defineSystemExit(llvm::Module* module, llvm::LLVMContext& context,
                      std::unordered_map<std::string, codegen::Function*>& functions) {
    llvm::Function* func = declareMethod(module, context, functions, "System.exit", "void",
                                         {{"status", "int"}});

    llvm::FunctionType* runtimeType = llvm::FunctionType::get(
        llvm::Type::getVoidTy(context), {llvm::Type::getInt32Ty(context)}, false);
    llvm::FunctionCallee runtime = module->getOrInsertFunction("__cabbagelang_system_exit", runtimeType);

    llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", func);
    llvm::IRBuilder<> builder(entry);
    llvm::CallInst* call = builder.CreateCall(runtime, {func->getArg(0)});
    call->setDoesNotReturn();
    builder.CreateUnreachable();
}

}

void defineSystemMethods(llvm::Module* module, llvm::LLVMContext &context,
                         std::unordered_map<std::string, codegen::Function*>& functions,
                         std::unordered_map<std::string, llvm::Type*> types) {
    codegen::Function* function = new codegen::Function("System.args", "Array");
    functions["System.args"] = function;
    function->addArgument("args", "Array");

    llvm::FunctionType* funcType = llvm::FunctionType::get(getPtr(context), {getPtr(context)}, false);
    llvm::Function* func = llvm::Function::Create(funcType, llvm::Function::ExternalLinkage, "System.args", module);
    func->getArg(0)->setName("args");

    llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", func);
    llvm::IRBuilder<> builder(entry);

    builder.CreateRet(func->getArg(0));

    defineSystemSystem(module, context, functions, types);
    defineSystemGetenv(module, context, functions, types);
    defineSystemSetenv(module, context, functions, types);
    defineSystemPlatform(module, context, functions);
    defineSystemExit(module, context, functions);
}

void defineSystemClass(llvm::Module* module, llvm::LLVMContext &context,
                       std::unordered_map<std::string, std::vector<codegen::ClassMem*>>& classMemMap,
                       std::unordered_map<std::string, codegen::Function*>& functions,
                       std::unordered_map<std::string, llvm::Type*>& types,
                       std::unordered_map<std::string, std::vector<std::string>>& inhers) {

    types["System"] = llvm::StructType::create(context, {}, "System");
    inhers["System"] = {};
    classMemMap["System"] = std::vector<codegen::ClassMem*>(0);

    codegen::ClassMem* argsFunc = new codegen::ClassMem(codegen::FUNCTION, codegen::STATIC_PUBLIC, "args", "Array");
    classMemMap["System"].push_back(argsFunc);

    codegen::ClassMem* systemFunc = new codegen::ClassMem(codegen::FUNCTION, codegen::STATIC_PUBLIC, "system", "int");
    classMemMap["System"].push_back(systemFunc);

    codegen::ClassMem* getenvFunc = new codegen::ClassMem(codegen::FUNCTION, codegen::STATIC_PUBLIC, "getenv", "String");
    classMemMap["System"].push_back(getenvFunc);

    codegen::ClassMem* setenvFunc = new codegen::ClassMem(codegen::FUNCTION, codegen::STATIC_PUBLIC, "setenv", "int");
    classMemMap["System"].push_back(setenvFunc);

    codegen::ClassMem* platformFunc = new codegen::ClassMem(codegen::FUNCTION, codegen::STATIC_PUBLIC, "platform", "String");
    classMemMap["System"].push_back(platformFunc);

    codegen::ClassMem* exitFunc = new codegen::ClassMem(codegen::FUNCTION, codegen::STATIC_PUBLIC, "exit", "void");
    classMemMap["System"].push_back(exitFunc);

    defineSystemMethods(module, context, functions, types);
}

}
