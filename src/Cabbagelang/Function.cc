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

#include <Cabbagelang/Function.h>
#include <Cabbagelang/UnsafeABI.h>

namespace cabbagelang {

namespace {

const unsigned int CODE_FIELD = 1;
const unsigned int SELF_FIELD = 2;
const unsigned int RESULT_FIELD = 3;
const unsigned int ARITY_FIELD = 4;
const unsigned int RECEIVER_FIELD = 5;
const unsigned int PARAMETERS_FIELD = 6;
const unsigned int CLASSES_FIELD = 7;

llvm::ConstantPointerNull* nullPointer(llvm::LLVMContext& context) {
    return llvm::ConstantPointerNull::get(llvm::cast<llvm::PointerType>(getPtr(context)));
}

llvm::FunctionCallee declareInvokeEntry(llvm::Module* module, llvm::LLVMContext& context) {
    llvm::FunctionType* type = llvm::FunctionType::get(llvm::Type::getInt64Ty(context),
                                                       {getPtr(context), getPtr(context), getPtr(context)},
                                                       false);
    return module->getOrInsertFunction("__cabbagelang_function_invoke", type);
}

llvm::GlobalVariable* declareErrorSlot(llvm::Module* module, llvm::LLVMContext& context) {
    if (llvm::GlobalVariable* existing = module->getGlobalVariable("__cabbagelang_function_error"))
        return existing;
    return new llvm::GlobalVariable(*module, llvm::Type::getInt32Ty(context), false,
                                    llvm::GlobalValue::ExternalLinkage, nullptr,
                                    "__cabbagelang_function_error");
}

llvm::FunctionCallee declareRaiseEntry(llvm::Module* module, llvm::LLVMContext& context) {
    llvm::FunctionType* type = llvm::FunctionType::get(llvm::Type::getVoidTy(context),
                                                       {llvm::Type::getInt32Ty(context)}, false);
    return module->getOrInsertFunction("__cabbagelang_raise_argument", type);
}

void defineFunctionMethods(llvm::Module* module, llvm::LLVMContext& context,
                           std::unordered_map<std::string, codegen::Function*>& functions,
                           std::unordered_map<std::string, llvm::Type*>& types) {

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

    auto finish = [&](llvm::IRBuilder<>& b, llvm::Function* func, llvm::Value* answer) {
        llvm::Value* code = b.CreateLoad(llvm::Type::getInt32Ty(context), declareErrorSlot(module, context));
        llvm::BasicBlock* refusedBlock = llvm::BasicBlock::Create(context, "refused", func);
        llvm::BasicBlock* doneBlock = llvm::BasicBlock::Create(context, "done", func);
        b.CreateCondBr(b.CreateICmpNE(code, b.getInt32(0)), refusedBlock, doneBlock);
        b.SetInsertPoint(refusedBlock);
        b.CreateCall(declareRaiseEntry(module, context), {code});
        b.CreateUnreachable();
        b.SetInsertPoint(doneBlock);
        b.CreateRet(answer);
    };

    {
        codegen::Function* function = new codegen::Function("Function.__init__", "void");
        functions["Function.__init__"] = function;
        function->addArgument("self", "Function");

        llvm::FunctionType* funcType = llvm::FunctionType::get(llvm::Type::getVoidTy(context), {getPtr(context)}, false);
        llvm::Function* func = llvm::Function::Create(funcType, llvm::Function::ExternalLinkage, "Function.__init__", module);
        func->getArg(0)->setName("self");

        llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", func);
        llvm::IRBuilder<> builder(entry);

        initTot(builder, func->getArg(0), types["Function"]);
        for (unsigned int field : {CODE_FIELD, SELF_FIELD, ARITY_FIELD, RECEIVER_FIELD})
            builder.CreateStore(builder.getInt64(0), builder.CreateStructGEP(types["Function"], func->getArg(0), field));
        builder.CreateStore(builder.getInt64(CBG_TYPE_ID_VOID), builder.CreateStructGEP(types["Function"], func->getArg(0), RESULT_FIELD));
        builder.CreateStore(nullPointer(context), builder.CreateStructGEP(types["Function"], func->getArg(0), PARAMETERS_FIELD));
        builder.CreateStore(nullPointer(context), builder.CreateStructGEP(types["Function"], func->getArg(0), CLASSES_FIELD));
        builder.CreateRetVoid();
    }

    {
        codegen::Function* function = new codegen::Function("Function.__del__", "void");
        functions["Function.__del__"] = function;
        function->addArgument("self", "Function");

        llvm::FunctionType* funcType = llvm::FunctionType::get(llvm::Type::getVoidTy(context), {getPtr(context)}, false);
        llvm::Function* func = llvm::Function::Create(funcType, llvm::Function::ExternalLinkage, "Function.__del__", module);
        func->getArg(0)->setName("self");

        llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", func);
        llvm::IRBuilder<> builder(entry);

        builder.CreateRetVoid();
    }

    {
        codegen::Function* function = new codegen::Function("Function.invoke", "long");
        functions["Function.invoke"] = function;
        function->addArgument("self", "Function");
        function->addArgument("arguments", "Array");

        llvm::FunctionType* funcType = llvm::FunctionType::get(llvm::Type::getInt64Ty(context), {getPtr(context), getPtr(context)}, false);
        llvm::Function* func = llvm::Function::Create(funcType, llvm::Function::ExternalLinkage, "Function.invoke", module);
        func->getArg(0)->setName("self");
        func->getArg(1)->setName("arguments");

        llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", func);
        llvm::IRBuilder<> builder(entry);

        llvm::Value* answer = builder.CreateCall(declareInvokeEntry(module, context),
                                                 {func->getArg(0), func->getArg(1), nullPointer(context)});
        finish(builder, func, answer);
    }

    {
        codegen::Function* function = new codegen::Function("Function.invokeInto", "long");
        functions["Function.invokeInto"] = function;
        function->addArgument("self", "Function");
        function->addArgument("arguments", "Array");
        function->addArgument("result", "Refer");

        llvm::FunctionType* funcType = llvm::FunctionType::get(llvm::Type::getInt64Ty(context), {getPtr(context), getPtr(context), getPtr(context)}, false);
        llvm::Function* func = llvm::Function::Create(funcType, llvm::Function::ExternalLinkage, "Function.invokeInto", module);
        func->getArg(0)->setName("self");
        func->getArg(1)->setName("arguments");
        func->getArg(2)->setName("result");

        llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", func);
        llvm::IRBuilder<> builder(entry);

        llvm::Value* answer = builder.CreateCall(declareInvokeEntry(module, context),
                                                 {func->getArg(0), func->getArg(1), func->getArg(2)});
        finish(builder, func, answer);
    }

    {
        codegen::Function* function = new codegen::Function("Function.arity", "int");
        functions["Function.arity"] = function;
        function->addArgument("self", "Function");

        llvm::FunctionType* funcType = llvm::FunctionType::get(llvm::Type::getInt32Ty(context), {getPtr(context)}, false);
        llvm::Function* func = llvm::Function::Create(funcType, llvm::Function::ExternalLinkage, "Function.arity", module);
        func->getArg(0)->setName("self");

        llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", func);
        llvm::IRBuilder<> builder(entry);
        builder.CreateRet(builder.CreateTrunc(
            builder.CreateLoad(llvm::Type::getInt64Ty(context),
                               builder.CreateStructGEP(types["Function"], func->getArg(0), ARITY_FIELD)),
            llvm::Type::getInt32Ty(context)));
    }
}

}

void defineFunctionClass(llvm::Module* module, llvm::LLVMContext &context,
                         std::unordered_map<std::string, std::vector<codegen::ClassMem*>>& classMemMap,
                         std::unordered_map<std::string, codegen::Function*>& functions,
                         std::unordered_map<std::string, llvm::Type*>& types,
                         std::unordered_map<std::string, std::vector<std::string>>& inhers) {
    std::vector<llvm::Type*> elements;
    elements.push_back(llvm::Type::getInt64Ty(context));

    elements.push_back(llvm::Type::getInt64Ty(context));
    elements.push_back(llvm::Type::getInt64Ty(context));
    elements.push_back(llvm::Type::getInt64Ty(context));
    elements.push_back(llvm::Type::getInt64Ty(context));
    elements.push_back(llvm::Type::getInt64Ty(context));
    elements.push_back(getPtr(context));
    elements.push_back(getPtr(context));

    types["Function"] = llvm::StructType::create(context, elements, "Function");
    inhers["Function"] = {};
    classMemMap["Function"] = std::vector<codegen::ClassMem*>(0);

    classMemMap["Function"].push_back(new codegen::ClassMem(codegen::FUNCTION, codegen::PUBLIC, "invoke", "long"));
    classMemMap["Function"].push_back(new codegen::ClassMem(codegen::FUNCTION, codegen::PUBLIC, "invokeInto", "long"));
    classMemMap["Function"].push_back(new codegen::ClassMem(codegen::FUNCTION, codegen::PUBLIC, "arity", "int"));

    defineFunctionMethods(module, context, functions, types);
}

}
