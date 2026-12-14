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

#include <Cabbagelang/Generic.h>
#include <Cabbagelang/UnsafeABI.h>

namespace cabbagelang {

void defineGenericMethods(llvm::Module* module, llvm::LLVMContext &context,
                          std::unordered_map<std::string, codegen::Function*>& functions,
                          std::unordered_map<std::string, llvm::Type*> types) {

    codegen::Function* function = new codegen::Function("Generic.actual", "long");
    functions["Generic.actual"] = function;
    function->addArgument("element", "Generic");

    llvm::FunctionType* funcType = llvm::FunctionType::get(llvm::Type::getInt64Ty(context), {getPtr(context)}, false);
    llvm::Function* func = llvm::Function::Create(funcType, llvm::Function::ExternalLinkage, "Generic.actual", module);
    func->getArg(0)->setName("element");

    llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", func);
    llvm::IRBuilder<> builder(entry);
    builder.CreateRet(builder.CreateLoad(llvm::Type::getInt64Ty(context), builder.CreateStructGEP(types["Generic"], func->getArg(0), 1)));
}

void defineGenericToDouble(llvm::Module* module, llvm::LLVMContext &context,
                           std::unordered_map<std::string, codegen::Function*>& functions,
                           std::unordered_map<std::string, llvm::Type*>& types) {
    codegen::Function* function = new codegen::Function("Generic.toDouble", "double");
    functions["Generic.toDouble"] = function;
    function->addArgument("value", "Generic");

    llvm::Type* doubleType = llvm::Type::getDoubleTy(context);
    llvm::FunctionType* funcType = llvm::FunctionType::get(doubleType, {getPtr(context)}, false);
    llvm::Function* func = llvm::Function::Create(funcType, llvm::Function::ExternalLinkage, "Generic.toDouble", module);
    func->getArg(0)->setName("value");

    llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", func);
    llvm::IRBuilder<> builder(entry);
    llvm::BasicBlock* readBox = llvm::BasicBlock::Create(context, "readBox", func);
    llvm::BasicBlock* notANumber = llvm::BasicBlock::Create(context, "notANumber", func);

    builder.CreateCondBr(builder.CreateIsNull(func->getArg(0)), notANumber, readBox);

    builder.SetInsertPoint(readBox);
    llvm::Value* hash = builder.CreateLoad(llvm::Type::getInt64Ty(context),
                                           builder.CreateStructGEP(types["Generic"], func->getArg(0), 0));
    llvm::Value* payload = builder.CreateLoad(getPtr(context),
                                             builder.CreateStructGEP(types["Generic"], func->getArg(0), 1));
    llvm::BasicBlock* typeBlock = llvm::BasicBlock::Create(context, "type", func);
    builder.CreateCondBr(builder.CreateIsNull(payload), notANumber, typeBlock);

    builder.SetInsertPoint(typeBlock);
    llvm::SwitchInst* dispatchInst = builder.CreateSwitch(hash, notANumber, 8);

    auto addNumberCase = [&](const std::string& typeName, unsigned long long typeId, llvm::Type* slotType,
                             bool isFloat, bool isSigned) {
        llvm::BasicBlock* caseBlock = llvm::BasicBlock::Create(context, typeName, func);
        dispatchInst->addCase(llvm::cast<llvm::ConstantInt>(llvm::ConstantInt::get(llvm::Type::getInt64Ty(context), typeId)),
                              caseBlock);
        llvm::IRBuilder<> caseBuilder(caseBlock);
        llvm::Value* raw = caseBuilder.CreateLoad(slotType, payload);
        llvm::Value* widened = raw;
        if(isFloat) {
            if(raw->getType() != doubleType) widened = caseBuilder.CreateFPExt(raw, doubleType);
        } else {
            widened = isSigned ? caseBuilder.CreateSIToFP(raw, doubleType)
                               : caseBuilder.CreateUIToFP(raw, doubleType);
        }
        caseBuilder.CreateRet(widened);
    };

    addNumberCase("double", CBG_TYPE_ID_DOUBLE, doubleType, true, true);
    addNumberCase("float", CBG_TYPE_ID_FLOAT, llvm::Type::getFloatTy(context), true, true);
    addNumberCase("int", CBG_TYPE_ID_INT, llvm::Type::getInt32Ty(context), false, true);
    addNumberCase("long", CBG_TYPE_ID_LONG, llvm::Type::getInt64Ty(context), false, true);
    addNumberCase("short", CBG_TYPE_ID_SHORT, llvm::Type::getInt16Ty(context), false, true);
    addNumberCase("char", CBG_TYPE_ID_CHAR, llvm::Type::getInt8Ty(context), false, true);
    addNumberCase("byte", CBG_TYPE_ID_BYTE, llvm::Type::getInt8Ty(context), false, false);
    addNumberCase("bool", CBG_TYPE_ID_BOOL, llvm::Type::getInt1Ty(context), false, false);

    builder.SetInsertPoint(notANumber);
    builder.CreateRet(llvm::ConstantFP::getNaN(doubleType));
}

void defineGenericTypeOf(llvm::Module* module, llvm::LLVMContext &context,
                         std::unordered_map<std::string, codegen::Function*>& functions,
                         std::unordered_map<std::string, llvm::Type*>& types) {
    codegen::Function* function = new codegen::Function("Generic.typeOf", "long");
    functions["Generic.typeOf"] = function;
    function->addArgument("value", "Generic");

    llvm::Type* longType = llvm::Type::getInt64Ty(context);
    llvm::FunctionType* funcType = llvm::FunctionType::get(longType, {getPtr(context)}, false);
    llvm::Function* func = llvm::Function::Create(funcType, llvm::Function::ExternalLinkage, "Generic.typeOf", module);
    func->getArg(0)->setName("value");

    llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", func);
    llvm::BasicBlock* readBox = llvm::BasicBlock::Create(context, "readBox", func);
    llvm::BasicBlock* noType = llvm::BasicBlock::Create(context, "noType", func);

    llvm::IRBuilder<> builder(entry);
    builder.CreateCondBr(builder.CreateIsNull(func->getArg(0)), noType, readBox);

    builder.SetInsertPoint(readBox);
    llvm::Value* hash = builder.CreateLoad(longType,
                                           builder.CreateStructGEP(types["Generic"], func->getArg(0), 0));
    llvm::Value* payload = builder.CreateLoad(getPtr(context),
                                             builder.CreateStructGEP(types["Generic"], func->getArg(0), 1));
    llvm::Value* zero = llvm::ConstantInt::get(longType, 0);

    builder.CreateRet(builder.CreateSelect(builder.CreateIsNull(payload), zero, hash));

    builder.SetInsertPoint(noType);
    builder.CreateRet(zero);
}

void defineGenericToLong(llvm::Module* module, llvm::LLVMContext &context,
                         std::unordered_map<std::string, codegen::Function*>& functions,
                         std::unordered_map<std::string, llvm::Type*>& types) {
    codegen::Function* function = new codegen::Function("Generic.toLong", "long");
    functions["Generic.toLong"] = function;
    function->addArgument("value", "Generic");

    llvm::Type* longType = llvm::Type::getInt64Ty(context);
    llvm::FunctionType* funcType = llvm::FunctionType::get(longType, {getPtr(context)}, false);
    llvm::Function* func = llvm::Function::Create(funcType, llvm::Function::ExternalLinkage, "Generic.toLong", module);
    func->getArg(0)->setName("value");

    llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", func);
    llvm::BasicBlock* readBox = llvm::BasicBlock::Create(context, "readBox", func);
    llvm::BasicBlock* notAnInteger = llvm::BasicBlock::Create(context, "notAnInteger", func);

    llvm::IRBuilder<> builder(entry);
    builder.CreateCondBr(builder.CreateIsNull(func->getArg(0)), notAnInteger, readBox);

    builder.SetInsertPoint(readBox);
    llvm::Value* hash = builder.CreateLoad(longType,
                                           builder.CreateStructGEP(types["Generic"], func->getArg(0), 0));
    llvm::Value* payload = builder.CreateLoad(getPtr(context),
                                             builder.CreateStructGEP(types["Generic"], func->getArg(0), 1));
    llvm::BasicBlock* integerBlock = llvm::BasicBlock::Create(context, "integer", func);
    builder.CreateCondBr(builder.CreateIsNull(payload), notAnInteger, integerBlock);

    builder.SetInsertPoint(integerBlock);
    llvm::SwitchInst* dispatchInst = builder.CreateSwitch(hash, notAnInteger, 6);

    auto addIntegerCase = [&](const std::string& typeName, unsigned long long typeId, llvm::Type* slotType,
                              bool isSigned) {
        llvm::BasicBlock* caseBlock = llvm::BasicBlock::Create(context, typeName, func);
        dispatchInst->addCase(llvm::cast<llvm::ConstantInt>(
                                  llvm::ConstantInt::get(llvm::Type::getInt64Ty(context), typeId)),
                              caseBlock);
        llvm::IRBuilder<> caseBuilder(caseBlock);
        llvm::Value* raw = caseBuilder.CreateLoad(slotType, payload);
        llvm::Value* widened = isSigned ? caseBuilder.CreateSExt(raw, longType)
                                        : caseBuilder.CreateZExt(raw, longType);
        caseBuilder.CreateRet(widened);
    };

    addIntegerCase("int", CBG_TYPE_ID_INT, llvm::Type::getInt32Ty(context), true);
    addIntegerCase("long", CBG_TYPE_ID_LONG, longType, true);
    addIntegerCase("short", CBG_TYPE_ID_SHORT, llvm::Type::getInt16Ty(context), true);
    addIntegerCase("char", CBG_TYPE_ID_CHAR, llvm::Type::getInt8Ty(context), true);
    addIntegerCase("byte", CBG_TYPE_ID_BYTE, llvm::Type::getInt8Ty(context), false);
    addIntegerCase("bool", CBG_TYPE_ID_BOOL, llvm::Type::getInt1Ty(context), false);

    builder.SetInsertPoint(notAnInteger);
    builder.CreateRet(llvm::ConstantInt::get(longType, 0));
}

void finalizeGenericDel(llvm::Module* module, llvm::LLVMContext &context,
                        const std::unordered_map<std::string, std::vector<codegen::ClassMem*>>& classMemMap,
                        std::unordered_map<std::string, codegen::Function*>& functions,
                        std::unordered_map<std::string, llvm::Type*>& types) {
    llvm::Function* func = module->getFunction("Generic.__del__");
    if (func) {
        func->dropAllReferences();
        while (!func->empty()) {
            llvm::BasicBlock* bb = &func->front();
            bb->removeFromParent();
            delete bb;
        }
    } else {
        llvm::FunctionType* funcType = llvm::FunctionType::get(llvm::Type::getVoidTy(context), {getPtr(context)}, false);
        func = llvm::Function::Create(funcType, llvm::Function::ExternalLinkage, "Generic.__del__", module);
        func->getArg(0)->setName("self");
        codegen::Function* function = new codegen::Function("Generic.__del__", "void");
        functions["Generic.__del__"] = function;
        function->addArgument("self", "Generic");
    }

    llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", func);
    llvm::IRBuilder<> builder(entry);

    builder.CreateRetVoid();
}

void defineGenericClass(llvm::Module* module, llvm::LLVMContext &context,
                        std::unordered_map<std::string, std::vector<codegen::ClassMem*>>& classMemMap,
                        std::unordered_map<std::string, codegen::Function*>& functions,
                        std::unordered_map<std::string, llvm::Type*>& types,
                        std::unordered_map<std::string, std::vector<std::string>>& inhers) {
    std::vector<llvm::Type*> elements;
    elements.push_back(llvm::Type::getInt64Ty(context));
    elements.push_back(llvm::Type::getInt64Ty(context));
    elements.push_back(getPtr(context));

    types["Generic"] = llvm::StructType::create(context, elements, "Generic");
    inhers["Generic"] = {};
    classMemMap["Generic"] = std::vector<codegen::ClassMem*>(0);

    codegen::ClassMem* actualFun = new codegen::ClassMem(codegen::FUNCTION, codegen::STATIC_PUBLIC, "actual", "long");
    classMemMap["Generic"].push_back(actualFun);

    codegen::ClassMem* toDoubleFun = new codegen::ClassMem(codegen::FUNCTION, codegen::STATIC_PUBLIC, "toDouble", "double");
    classMemMap["Generic"].push_back(toDoubleFun);

    codegen::ClassMem* typeOfFun = new codegen::ClassMem(codegen::FUNCTION, codegen::STATIC_PUBLIC, "typeOf", "long");
    classMemMap["Generic"].push_back(typeOfFun);
    codegen::ClassMem* toLongFun = new codegen::ClassMem(codegen::FUNCTION, codegen::STATIC_PUBLIC, "toLong", "long");
    classMemMap["Generic"].push_back(toLongFun);

    defineGenericMethods(module, context, functions, types);
    defineGenericToDouble(module, context, functions, types);
    defineGenericTypeOf(module, context, functions, types);
    defineGenericToLong(module, context, functions, types);
}

}
