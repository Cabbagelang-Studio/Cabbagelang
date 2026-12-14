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

#include <Cabbagelang/Refer.h>

namespace cabbagelang {

void defineReferMethods(llvm::Module* module, llvm::LLVMContext &context,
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
        codegen::Function* function = new codegen::Function("Refer.__init__", "void");
        functions["Refer.__init__"] = function;
        function->addArgument("self", "Refer");

        llvm::FunctionType* funcType = llvm::FunctionType::get(llvm::Type::getVoidTy(context), {getPtr(context)}, false);
        llvm::Function* func = llvm::Function::Create(funcType, llvm::Function::ExternalLinkage, "Refer.__init__", module);
        func->getArg(0)->setName("self");

        llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", func);
        llvm::IRBuilder<> builder(entry);

        initTot(builder, func->getArg(0), types["Refer"]);
        builder.CreateRetVoid();
    }

    {
        codegen::Function* function = new codegen::Function("Refer.__del__", "void");
        functions["Refer.__del__"] = function;
        function->addArgument("self", "Refer");

        llvm::FunctionType* funcType = llvm::FunctionType::get(llvm::Type::getVoidTy(context), {getPtr(context)}, false);
        llvm::Function* func = llvm::Function::Create(funcType, llvm::Function::ExternalLinkage, "Refer.__del__", module);
        func->getArg(0)->setName("self");

        llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", func);
        llvm::IRBuilder<> builder(entry);

        builder.CreateRetVoid();
    }

    {
        codegen::Function* function = new codegen::Function("Refer.typeId", "long");
        functions["Refer.typeId"] = function;
        function->addArgument("self", "Refer");

        llvm::FunctionType* funcType = llvm::FunctionType::get(llvm::Type::getInt64Ty(context), {getPtr(context)}, false);
        llvm::Function* func = llvm::Function::Create(funcType, llvm::Function::ExternalLinkage, "Refer.typeId", module);
        func->getArg(0)->setName("self");

        llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", func);
        llvm::IRBuilder<> builder(entry);
        builder.CreateRet(builder.CreateLoad(llvm::Type::getInt64Ty(context),
                                             builder.CreateStructGEP(types["Refer"], func->getArg(0), 1)));
    }

    {
        codegen::Function* function = new codegen::Function("Refer.slotSize", "long");
        functions["Refer.slotSize"] = function;
        function->addArgument("self", "Refer");

        llvm::FunctionType* funcType = llvm::FunctionType::get(llvm::Type::getInt64Ty(context), {getPtr(context)}, false);
        llvm::Function* func = llvm::Function::Create(funcType, llvm::Function::ExternalLinkage, "Refer.slotSize", module);
        func->getArg(0)->setName("self");

        llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", func);
        llvm::IRBuilder<> builder(entry);
        builder.CreateRet(builder.CreateLoad(llvm::Type::getInt64Ty(context),
                                             builder.CreateStructGEP(types["Refer"], func->getArg(0), 6)));
    }
}

void defineReferClass(llvm::Module* module, llvm::LLVMContext &context,
                      std::unordered_map<std::string, std::vector<codegen::ClassMem*>>& classMemMap,
                      std::unordered_map<std::string, codegen::Function*>& functions,
                      std::unordered_map<std::string, llvm::Type*>& types,
                      std::unordered_map<std::string, std::vector<std::string>>& inhers) {
    std::vector<llvm::Type*> elements;
    elements.push_back(llvm::Type::getInt64Ty(context));
    elements.push_back(llvm::Type::getInt64Ty(context));
    elements.push_back(getPtr(context));

    elements.push_back(getPtr(context));
    elements.push_back(llvm::Type::getInt32Ty(context));
    elements.push_back(getPtr(context));

    elements.push_back(llvm::Type::getInt64Ty(context));

    types["Refer"] = llvm::StructType::create(context, elements, "Refer");
    inhers["Refer"] = {};
    classMemMap["Refer"] = std::vector<codegen::ClassMem*>(0);

    codegen::ClassMem* typeIdFun = new codegen::ClassMem(codegen::FUNCTION, codegen::PUBLIC, "typeId", "long");
    classMemMap["Refer"].push_back(typeIdFun);
    codegen::ClassMem* slotSizeFun = new codegen::ClassMem(codegen::FUNCTION, codegen::PUBLIC, "slotSize", "long");
    classMemMap["Refer"].push_back(slotSizeFun);

    defineReferMethods(module, context, functions, types);
}

}
