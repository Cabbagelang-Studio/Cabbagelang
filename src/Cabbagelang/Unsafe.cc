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

#include <Cabbagelang/Unsafe.h>

namespace cabbagelang {
namespace {

void defineAddressOf(llvm::Module* module,
                     llvm::LLVMContext& context,
                     std::unordered_map<std::string, codegen::Function*>& functions,
                     const std::unordered_map<std::string, llvm::Type*>& types) {
    codegen::Function* meta = new codegen::Function("Unsafe.addressOf", "long");
    meta->addArgument("reference", "Refer");
    functions["Unsafe.addressOf"] = meta;

    llvm::FunctionType* functionType = llvm::FunctionType::get(
        llvm::Type::getInt64Ty(context), {getPtr(context)}, false);
    llvm::Function* function = llvm::Function::Create(
        functionType, llvm::Function::ExternalLinkage, "Unsafe.addressOf", module);
    function->getArg(0)->setName("reference");

    llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", function);
    llvm::IRBuilder<> builder(entry);
    llvm::Value* slot = builder.CreateLoad(
        getPtr(context), builder.CreateStructGEP(types.at("Refer"), function->getArg(0), 2));
    builder.CreateRet(builder.CreatePtrToInt(slot, builder.getInt64Ty()));
}

void defineObjectAddress(llvm::Module* module,
                         llvm::LLVMContext& context,
                         std::unordered_map<std::string, codegen::Function*>& functions,
                         const std::unordered_map<std::string, llvm::Type*>& types) {
    codegen::Function* meta = new codegen::Function("Unsafe.objectAddress", "long");
    meta->addArgument("reference", "Refer");
    functions["Unsafe.objectAddress"] = meta;

    llvm::FunctionType* functionType = llvm::FunctionType::get(
        llvm::Type::getInt64Ty(context), {getPtr(context)}, false);
    llvm::Function* function = llvm::Function::Create(
        functionType, llvm::Function::ExternalLinkage, "Unsafe.objectAddress", module);
    function->getArg(0)->setName("reference");

    llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", function);
    llvm::IRBuilder<> builder(entry);
    llvm::Value* slot = builder.CreateLoad(
        getPtr(context), builder.CreateStructGEP(types.at("Refer"), function->getArg(0), 2));
    llvm::Value* object = builder.CreateLoad(getPtr(context), slot);
    builder.CreateRet(builder.CreatePtrToInt(object, builder.getInt64Ty()));
}

void defineStringData(llvm::Module* module,
                      llvm::LLVMContext& context,
                      std::unordered_map<std::string, codegen::Function*>& functions,
                      const std::unordered_map<std::string, llvm::Type*>& types) {
    codegen::Function* meta = new codegen::Function("Unsafe.stringData", "long");
    meta->addArgument("value", "String");
    functions["Unsafe.stringData"] = meta;

    llvm::FunctionType* functionType = llvm::FunctionType::get(
        llvm::Type::getInt64Ty(context), {getPtr(context)}, false);
    llvm::Function* function = llvm::Function::Create(
        functionType, llvm::Function::ExternalLinkage, "Unsafe.stringData", module);
    function->getArg(0)->setName("value");

    llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", function);
    llvm::IRBuilder<> builder(entry);
    llvm::Value* data = builder.CreateLoad(
        getPtr(context), builder.CreateStructGEP(types.at("String"), function->getArg(0), 1));
    builder.CreateRet(builder.CreatePtrToInt(data, builder.getInt64Ty()));
}

}

void defineUnsafeClass(llvm::Module* module,
                       llvm::LLVMContext& context,
                       std::unordered_map<std::string, std::vector<codegen::ClassMem*>>& classMemMap,
                       std::unordered_map<std::string, codegen::Function*>& functions,
                       std::unordered_map<std::string, llvm::Type*>& types,
                       std::unordered_map<std::string, std::vector<std::string>>& inhers) {
    types["Unsafe"] = llvm::StructType::create(context, {}, "Unsafe");
    inhers["Unsafe"] = {};
    classMemMap["Unsafe"] = {};

    classMemMap["Unsafe"].push_back(
        new codegen::ClassMem(codegen::FUNCTION, codegen::STATIC_PUBLIC, "syscall_C", "long"));
    classMemMap["Unsafe"].push_back(
        new codegen::ClassMem(codegen::FUNCTION, codegen::STATIC_PUBLIC, "addressOf", "long"));
    classMemMap["Unsafe"].push_back(
        new codegen::ClassMem(codegen::FUNCTION, codegen::STATIC_PUBLIC, "objectAddress", "long"));
    classMemMap["Unsafe"].push_back(
        new codegen::ClassMem(codegen::FUNCTION, codegen::STATIC_PUBLIC, "stringData", "long"));

    codegen::Function* syscallMeta = new codegen::Function("Unsafe.syscall_C", "long", true);
    syscallMeta->addArgument("fName", "String");
    functions["Unsafe.syscall_C"] = syscallMeta;

    llvm::FunctionType* syscallType = llvm::FunctionType::get(
        llvm::Type::getInt64Ty(context), {getPtr(context), getPtr(context)}, false);
    llvm::Function* syscall = llvm::Function::Create(
        syscallType, llvm::Function::ExternalLinkage, "Unsafe.syscall_C", module);
    syscall->getArg(0)->setName("fName");
    syscall->getArg(1)->setName("__args__");

    llvm::FunctionType* runtimeType = llvm::FunctionType::get(
        llvm::Type::getInt64Ty(context), {getPtr(context), getPtr(context)}, false);
    llvm::FunctionCallee runtime = module->getOrInsertFunction(
        "__cabbagelang_unsafe_syscall_C", runtimeType);

    llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", syscall);
    llvm::IRBuilder<> builder(entry);
    llvm::Value* nameData = builder.CreateLoad(
        getPtr(context), builder.CreateStructGEP(types.at("String"), syscall->getArg(0), 1));
    llvm::Value* result = builder.CreateCall(runtime, {nameData, syscall->getArg(1)});
    builder.CreateRet(result);

    defineAddressOf(module, context, functions, types);
    defineObjectAddress(module, context, functions, types);
    defineStringData(module, context, functions, types);
}

}
