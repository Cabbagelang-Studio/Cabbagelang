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

#include <Cabbagelang/Exception.h>

namespace cabbagelang {

const std::vector<std::string> exceptionSubclasses = {
    "NullPointerException",
    "TypeException",
    "RangeException",
    "ArgumentException",
    "SystemException",
    "ArithmeticException",
};

void defineExceptionSubclass(llvm::Module* module, llvm::LLVMContext &context, const std::string& name,
                             std::unordered_map<std::string, std::vector<codegen::ClassMem*>>& classMemMap,
                             std::unordered_map<std::string, codegen::Function*>& functions,
                             std::unordered_map<std::string, llvm::Type*>& types,
                             std::unordered_map<std::string, std::vector<std::string>>& inhers) {
    types[name] = types["Exception"];
    inhers[name] = {"Exception"};
    classMemMap[name] = std::vector<codegen::ClassMem*>(0);
    classMemMap[name].push_back(new codegen::ClassMem(codegen::FUNCTION, codegen::PUBLIC, "what", "String"));

    auto initTot = [&](llvm::IRBuilder<>& b, llvm::Value* selfPtr, llvm::Type* classType) {
        llvm::GlobalVariable* totVar = module->getGlobalVariable("__tot");
        if (!totVar) {
            totVar = new llvm::GlobalVariable(*module, b.getInt64Ty(), false, llvm::GlobalValue::ExternalLinkage, b.getInt64(0), "__tot");
        }
        llvm::Value* oldTot = b.CreateLoad(b.getInt64Ty(), totVar);
        llvm::Value* newTot = b.CreateAdd(oldTot, b.getInt64(1));
        b.CreateStore(newTot, totVar);
        b.CreateStore(newTot, b.CreateStructGEP(classType, selfPtr, 0));
    };

    {
        codegen::Function* function = new codegen::Function(name + ".__init__", "void");
        functions[name + ".__init__"] = function;
        function->addArgument("self", name);
        function->addArgument("message", "String");

        llvm::FunctionType* funcType = llvm::FunctionType::get(llvm::Type::getVoidTy(context), {getPtr(context), getPtr(context)}, false);
        llvm::Function* func = llvm::Function::Create(funcType, llvm::Function::ExternalLinkage, name + ".__init__", module);
        func->getArg(0)->setName("self");
        func->getArg(1)->setName("message");

        llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", func);
        llvm::IRBuilder<> builder(entry);

        initTot(builder, func->getArg(0), types["Exception"]);
        builder.CreateStore(func->getArg(1), builder.CreateStructGEP(types["Exception"], func->getArg(0), 1));
        builder.CreateRetVoid();
    }

    {
        codegen::Function* function = new codegen::Function(name + ".what", "String");
        functions[name + ".what"] = function;
        function->addArgument("self", name);

        llvm::FunctionType* funcType = llvm::FunctionType::get(getPtr(context), {getPtr(context)}, false);
        llvm::Function* func = llvm::Function::Create(funcType, llvm::Function::ExternalLinkage, name + ".what", module);
        func->getArg(0)->setName("self");

        llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", func);
        llvm::IRBuilder<> builder(entry);
        builder.CreateRet(builder.CreateLoad(getPtr(context), builder.CreateStructGEP(types["Exception"], func->getArg(0), 1)));
    }

    {
        codegen::Function* function = new codegen::Function(name + ".__del__", "void");
        functions[name + ".__del__"] = function;
        function->addArgument("self", name);

        llvm::FunctionType* funcType = llvm::FunctionType::get(llvm::Type::getVoidTy(context), {getPtr(context)}, false);
        llvm::Function* func = llvm::Function::Create(funcType, llvm::Function::ExternalLinkage, name + ".__del__", module);
        func->getArg(0)->setName("self");
        llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", func);
        llvm::IRBuilder<> builder(entry);
        builder.CreateRetVoid();
    }
}

void defineExceptionMethods(llvm::Module* module, llvm::LLVMContext &context,
                            std::unordered_map<std::string, codegen::Function*>& functions,
                            std::unordered_map<std::string, llvm::Type*> types) {

    auto initTot = [&](llvm::IRBuilder<>& b, llvm::Value* selfPtr, llvm::Type* classType) {
        llvm::GlobalVariable* totVar = module->getGlobalVariable("__tot");
        if (!totVar) {
            totVar = new llvm::GlobalVariable(*module, b.getInt64Ty(), false, llvm::GlobalValue::ExternalLinkage, b.getInt64(0), "__tot");
        }
        llvm::Value* oldTot = b.CreateLoad(b.getInt64Ty(), totVar);
        llvm::Value* newTot = b.CreateAdd(oldTot, b.getInt64(1));
        b.CreateStore(newTot, totVar);
        b.CreateStore(newTot, b.CreateStructGEP(classType, selfPtr, 0));
    };

    {
        codegen::Function* function = new codegen::Function("Exception.__init__", "void");
        functions["Exception.__init__"] = function;
        function->addArgument("self", "Exception");
        function->addArgument("message", "String");

        llvm::FunctionType* funcType = llvm::FunctionType::get(llvm::Type::getVoidTy(context), {getPtr(context), getPtr(context)}, false);
        llvm::Function* func = llvm::Function::Create(funcType, llvm::Function::ExternalLinkage, "Exception.__init__", module);
        func->getArg(0)->setName("self");
        func->getArg(1)->setName("message");

        llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", func);
        llvm::IRBuilder<> builder(entry);

        initTot(builder, func->getArg(0), types["Exception"]);
        builder.CreateStore(func->getArg(1), builder.CreateStructGEP(types["Exception"], func->getArg(0), 1));
        builder.CreateRetVoid();
    }

    {
        codegen::Function* function = new codegen::Function("Exception.what", "String");
        functions["Exception.what"] = function;
        function->addArgument("self", "Exception");

        llvm::FunctionType* funcType = llvm::FunctionType::get(getPtr(context), {getPtr(context)}, false);
        llvm::Function* func = llvm::Function::Create(funcType, llvm::Function::ExternalLinkage, "Exception.what", module);
        func->getArg(0)->setName("self");

        llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", func);
        llvm::IRBuilder<> builder(entry);
        builder.CreateRet(builder.CreateLoad(getPtr(context), builder.CreateStructGEP(types["Exception"], func->getArg(0), 1)));
    }

    {
        codegen::Function* function = new codegen::Function("Exception.__del__", "void");
        functions["Exception.__del__"] = function;
        function->addArgument("self", "Exception");

        llvm::FunctionType* funcType = llvm::FunctionType::get(llvm::Type::getVoidTy(context), {getPtr(context)}, false);
        llvm::Function* func = llvm::Function::Create(funcType, llvm::Function::ExternalLinkage, "Exception.__del__", module);
        func->getArg(0)->setName("self");

        llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", func);
        llvm::IRBuilder<> builder(entry);

        builder.CreateRetVoid();
    }
}

void defineExceptionClass(llvm::Module* module, llvm::LLVMContext &context,
                          std::unordered_map<std::string, std::vector<codegen::ClassMem*>>& classMemMap,
                          std::unordered_map<std::string, codegen::Function*>& functions,
                          std::unordered_map<std::string, llvm::Type*>& types,
                          std::unordered_map<std::string, std::vector<std::string>>& inhers) {
    std::vector<llvm::Type*> elements;
    elements.push_back(llvm::Type::getInt64Ty(context));
    elements.push_back(getPtr(context));

    types["Exception"] = llvm::StructType::create(context, elements, "Exception");
    inhers["Exception"] = {};
    classMemMap["Exception"] = std::vector<codegen::ClassMem*>(0);

    codegen::ClassMem* excWhat = new codegen::ClassMem(codegen::FUNCTION, codegen::PUBLIC, "what", "String");
    classMemMap["Exception"].push_back(excWhat);

    defineExceptionMethods(module, context, functions, types);
    for (const auto& name : exceptionSubclasses)
        defineExceptionSubclass(module, context, name, classMemMap, functions, types, inhers);
}

}
