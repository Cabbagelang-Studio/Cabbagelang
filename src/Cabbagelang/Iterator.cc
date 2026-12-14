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

#include <Cabbagelang/Iterator.h>
#include <Cabbagelang/Class.h>

namespace cabbagelang {

namespace {

llvm::Value* allocIteratorObject(llvm::IRBuilder<> &builder, llvm::Module* module, llvm::Type* type) {
    llvm::FunctionType* gcNewRawTy = llvm::FunctionType::get(getPtr(builder.getContext()), {builder.getInt64Ty()}, false);
    llvm::Function* gcNewRawFn = module->getFunction("__cabbagelang_gc_new_raw");
    if(!gcNewRawFn)
        gcNewRawFn = llvm::Function::Create(gcNewRawTy, llvm::Function::ExternalLinkage, "__cabbagelang_gc_new_raw", module);
    return builder.CreateCall(gcNewRawFn, {builder.getInt64(module->getDataLayout().getTypeAllocSize(type))});
}

void stampTot(llvm::IRBuilder<> &builder, llvm::Module* module, llvm::Type* type, llvm::Value* instance) {
    llvm::GlobalVariable* totVar = module->getGlobalVariable("__tot");
    if(!totVar)
        totVar = new llvm::GlobalVariable(*module, builder.getInt64Ty(), false,
                                          llvm::GlobalValue::ExternalLinkage, builder.getInt64(0), "__tot");
    llvm::Value* newTot = builder.CreateAdd(builder.CreateLoad(builder.getInt64Ty(), totVar), builder.getInt64(1));
    builder.CreateStore(newTot, totVar);
    builder.CreateStore(newTot, builder.CreateStructGEP(type, instance, 0));
}

llvm::Value* createIterator(llvm::IRBuilder<> &builder, llvm::Module* module, llvm::Type* iterType,
                            llvm::Value* owner, llvm::Value* index, llvm::Value* accessor,
                            llvm::Value* setter) {
    if(!setter)
        setter = llvm::ConstantPointerNull::get(llvm::cast<llvm::PointerType>(getPtr(builder.getContext())));
    llvm::Value* instance = allocIteratorObject(builder, module, iterType);
    stampTot(builder, module, iterType, instance);
    builder.CreateStore(owner, builder.CreateStructGEP(iterType, instance, 1));
    builder.CreateStore(index, builder.CreateStructGEP(iterType, instance, 2));
    builder.CreateStore(accessor, builder.CreateStructGEP(iterType, instance, 3));
    builder.CreateStore(setter, builder.CreateStructGEP(iterType, instance, 4));
    return instance;
}

void defineIteratorStep(llvm::Module* module, llvm::LLVMContext &context,
                        std::unordered_map<std::string, codegen::Function*>& functions,
                        llvm::Type* iterType, bool isNext) {
    std::string funcName = std::string("Iterator.") + (isNext ? "next" : "prev");
    codegen::Function* function = new codegen::Function(funcName, "Iterator");
    functions[funcName] = function;
    function->addArgument("self", "Iterator");

    llvm::FunctionType* funcType = llvm::FunctionType::get(getPtr(context), {getPtr(context)}, false);
    llvm::Function* func = llvm::Function::Create(funcType, llvm::Function::ExternalLinkage, funcName, module);
    func->getArg(0)->setName("self");

    llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", func);
    llvm::IRBuilder<> builder(entry);
    llvm::BasicBlock* moveBlock = llvm::BasicBlock::Create(context, "move", func);
    llvm::BasicBlock* nullBlock = llvm::BasicBlock::Create(context, "nullIter", func);
    llvm::BasicBlock* retBlock = llvm::BasicBlock::Create(context, "ret", func);

    builder.CreateCondBr(builder.CreateIsNull(func->getArg(0)), nullBlock, moveBlock);

    builder.SetInsertPoint(moveBlock);
    llvm::Value* owner = builder.CreateLoad(getPtr(context),
                                            builder.CreateStructGEP(iterType, func->getArg(0), 1));
    llvm::Value* index = builder.CreateLoad(llvm::Type::getInt32Ty(context),
                                            builder.CreateStructGEP(iterType, func->getArg(0), 2));
    llvm::Value* accessor = builder.CreateLoad(getPtr(context),
                                              builder.CreateStructGEP(iterType, func->getArg(0), 3));
    llvm::Value* setter = builder.CreateLoad(getPtr(context),
                                             builder.CreateStructGEP(iterType, func->getArg(0), 4));
    llvm::Value* moved = nullptr;
    if(isNext) {
        moved = builder.CreateAdd(index, builder.getInt32(1));
    } else {

        moved = builder.CreateSelect(builder.CreateICmpUGT(index, builder.getInt32(0)),
                                     builder.CreateSub(index, builder.getInt32(1)), index);
    }
    llvm::Value* stepped = createIterator(builder, module, iterType, owner, moved, accessor, setter);
    llvm::BasicBlock* moveEnd = builder.GetInsertBlock();
    builder.CreateBr(retBlock);

    builder.SetInsertPoint(nullBlock);
    llvm::Value* nullIter = llvm::ConstantPointerNull::get(llvm::cast<llvm::PointerType>(getPtr(context)));
    builder.CreateBr(retBlock);

    builder.SetInsertPoint(retBlock);
    llvm::PHINode* result = builder.CreatePHI(getPtr(context), 2);
    result->addIncoming(stepped, moveEnd);
    result->addIncoming(nullIter, nullBlock);
    builder.CreateRet(result);
}

void defineIteratorAdvance(llvm::Module* module, llvm::LLVMContext &context,
                           std::unordered_map<std::string, codegen::Function*>& functions,
                           llvm::Type* iterType) {
    llvm::FunctionType* funcType = llvm::FunctionType::get(llvm::Type::getVoidTy(context), {getPtr(context)}, false);
    llvm::Function* func = llvm::Function::Create(funcType, llvm::Function::InternalLinkage, "Iterator.__advance", module);
    func->getArg(0)->setName("self");

    llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", func);
    llvm::IRBuilder<> builder(entry);
    llvm::BasicBlock* moveBlock = llvm::BasicBlock::Create(context, "move", func);
    llvm::BasicBlock* retBlock = llvm::BasicBlock::Create(context, "ret", func);

    builder.CreateCondBr(builder.CreateIsNull(func->getArg(0)), retBlock, moveBlock);

    builder.SetInsertPoint(moveBlock);
    llvm::Value* indexPtr = builder.CreateStructGEP(iterType, func->getArg(0), 2);
    llvm::Value* index = builder.CreateLoad(llvm::Type::getInt32Ty(context), indexPtr);
    builder.CreateStore(builder.CreateAdd(index, builder.getInt32(1)), indexPtr);
    builder.CreateBr(retBlock);

    builder.SetInsertPoint(retBlock);
    builder.CreateRetVoid();
}

void defineIteratorGet(llvm::Module* module, llvm::LLVMContext &context,
                       std::unordered_map<std::string, codegen::Function*>& functions,
                       llvm::Type* iterType) {
    codegen::Function* function = new codegen::Function("Iterator.get", "Generic");
    functions["Iterator.get"] = function;
    function->addArgument("self", "Iterator");

    llvm::FunctionType* funcType = llvm::FunctionType::get(getPtr(context), {getPtr(context)}, false);
    llvm::Function* func = llvm::Function::Create(funcType, llvm::Function::ExternalLinkage, "Iterator.get", module);
    func->getArg(0)->setName("self");

    llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", func);
    llvm::IRBuilder<> builder(entry);
    llvm::BasicBlock* checkOwner = llvm::BasicBlock::Create(context, "checkOwner", func);
    llvm::BasicBlock* checkAccessor = llvm::BasicBlock::Create(context, "checkAccessor", func);
    llvm::BasicBlock* fetch = llvm::BasicBlock::Create(context, "fetch", func);
    llvm::BasicBlock* retNull = llvm::BasicBlock::Create(context, "retNull", func);

    builder.CreateCondBr(builder.CreateIsNull(func->getArg(0)), retNull, checkOwner);

    builder.SetInsertPoint(checkOwner);
    llvm::Value* owner = builder.CreateLoad(getPtr(context),
                                            builder.CreateStructGEP(iterType, func->getArg(0), 1));
    builder.CreateCondBr(builder.CreateIsNull(owner), retNull, checkAccessor);

    builder.SetInsertPoint(checkAccessor);
    llvm::Value* accessor = builder.CreateLoad(getPtr(context),
                                              builder.CreateStructGEP(iterType, func->getArg(0), 3));
    builder.CreateCondBr(builder.CreateIsNull(accessor), retNull, fetch);

    builder.SetInsertPoint(fetch);
    llvm::Value* index = builder.CreateLoad(llvm::Type::getInt32Ty(context),
                                            builder.CreateStructGEP(iterType, func->getArg(0), 2));
    llvm::FunctionType* accessorType = llvm::FunctionType::get(
        getPtr(context), {getPtr(context), llvm::Type::getInt32Ty(context)}, false);
    builder.CreateRet(builder.CreateCall(accessorType, accessor, {owner, index}));

    builder.SetInsertPoint(retNull);
    builder.CreateRet(llvm::ConstantPointerNull::get(llvm::cast<llvm::PointerType>(getPtr(context))));
}

void defineIteratorSet(llvm::Module* module, llvm::LLVMContext &context,
                       std::unordered_map<std::string, codegen::Function*>& functions,
                       llvm::Type* iterType) {
    codegen::Function* function = new codegen::Function("Iterator.set", "int");
    functions["Iterator.set"] = function;
    function->addArgument("self", "Iterator");
    function->addArgument("value", "Generic");

    llvm::FunctionType* funcType = llvm::FunctionType::get(
        llvm::Type::getInt32Ty(context), {getPtr(context), getPtr(context)}, false);
    llvm::Function* func = llvm::Function::Create(funcType, llvm::Function::ExternalLinkage, "Iterator.set", module);
    func->getArg(0)->setName("self");
    func->getArg(1)->setName("value");

    llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", func);
    llvm::IRBuilder<> builder(entry);
    llvm::BasicBlock* checkOwner = llvm::BasicBlock::Create(context, "checkOwner", func);
    llvm::BasicBlock* checkSetter = llvm::BasicBlock::Create(context, "checkSetter", func);
    llvm::BasicBlock* write = llvm::BasicBlock::Create(context, "write", func);
    llvm::BasicBlock* nothingToWrite = llvm::BasicBlock::Create(context, "nothingToWrite", func);

    builder.CreateCondBr(builder.CreateIsNull(func->getArg(0)), nothingToWrite, checkOwner);

    builder.SetInsertPoint(checkOwner);
    llvm::Value* owner = builder.CreateLoad(getPtr(context),
                                            builder.CreateStructGEP(iterType, func->getArg(0), 1));
    builder.CreateCondBr(builder.CreateIsNull(owner), nothingToWrite, checkSetter);

    builder.SetInsertPoint(checkSetter);
    llvm::Value* setter = builder.CreateLoad(getPtr(context),
                                             builder.CreateStructGEP(iterType, func->getArg(0), 4));
    builder.CreateCondBr(builder.CreateIsNull(setter), nothingToWrite, write);

    builder.SetInsertPoint(write);
    llvm::Value* index = builder.CreateLoad(llvm::Type::getInt32Ty(context),
                                            builder.CreateStructGEP(iterType, func->getArg(0), 2));
    llvm::FunctionType* setterType = llvm::FunctionType::get(
        llvm::Type::getInt32Ty(context), {getPtr(context), llvm::Type::getInt32Ty(context), getPtr(context)}, false);
    builder.CreateRet(builder.CreateCall(setterType, setter, {owner, index, func->getArg(1)}));

    builder.SetInsertPoint(nothingToWrite);
    builder.CreateRet(builder.getInt32(-1));
}

void defineIteratorEquality(llvm::Module* module, llvm::LLVMContext &context,
                            std::unordered_map<std::string, codegen::Function*>& functions,
                            llvm::Type* iterType, bool isEqual) {
    std::string funcName = std::string("Iterator.") + (isEqual ? "==Iterator" : "!=Iterator");
    codegen::Function* function = new codegen::Function(funcName, "bool");
    functions[funcName] = function;
    function->addArgument("self", "Iterator");
    function->addArgument("other", "Iterator");

    llvm::FunctionType* funcType = llvm::FunctionType::get(llvm::Type::getInt1Ty(context),
                                                           {getPtr(context), getPtr(context)}, false);
    llvm::Function* func = llvm::Function::Create(funcType, llvm::Function::ExternalLinkage, funcName, module);
    func->getArg(0)->setName("self");
    func->getArg(1)->setName("other");

    llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", func);
    llvm::IRBuilder<> builder(entry);
    llvm::BasicBlock* nullCase = llvm::BasicBlock::Create(context, "nullCase", func);
    llvm::BasicBlock* compare = llvm::BasicBlock::Create(context, "compare", func);
    llvm::BasicBlock* retBlock = llvm::BasicBlock::Create(context, "ret", func);

    llvm::Value* selfNull = builder.CreateIsNull(func->getArg(0));
    llvm::Value* otherNull = builder.CreateIsNull(func->getArg(1));
    builder.CreateCondBr(builder.CreateOr(selfNull, otherNull), nullCase, compare);

    builder.SetInsertPoint(nullCase);
    llvm::Value* bothNull = builder.CreateAnd(selfNull, otherNull);
    llvm::BasicBlock* nullEnd = builder.GetInsertBlock();
    builder.CreateBr(retBlock);

    builder.SetInsertPoint(compare);
    llvm::Value* selfOwner = builder.CreateLoad(getPtr(context),
                                                builder.CreateStructGEP(iterType, func->getArg(0), 1));
    llvm::Value* otherOwner = builder.CreateLoad(getPtr(context),
                                                builder.CreateStructGEP(iterType, func->getArg(1), 1));
    llvm::Value* selfIndex = builder.CreateLoad(llvm::Type::getInt32Ty(context),
                                                builder.CreateStructGEP(iterType, func->getArg(0), 2));
    llvm::Value* otherIndex = builder.CreateLoad(llvm::Type::getInt32Ty(context),
                                                 builder.CreateStructGEP(iterType, func->getArg(1), 2));
    llvm::Value* same = builder.CreateAnd(builder.CreateICmpEQ(selfOwner, otherOwner),
                                          builder.CreateICmpEQ(selfIndex, otherIndex));
    llvm::BasicBlock* compareEnd = builder.GetInsertBlock();
    builder.CreateBr(retBlock);

    builder.SetInsertPoint(retBlock);
    llvm::PHINode* result = builder.CreatePHI(llvm::Type::getInt1Ty(context), 2);
    result->addIncoming(bothNull, nullEnd);
    result->addIncoming(same, compareEnd);
    builder.CreateRet(isEqual ? result : builder.CreateXor(result, builder.getInt1(true)));
}

void defineStringIteratorAt(llvm::Module* module, llvm::LLVMContext &context,
                            std::unordered_map<std::string, codegen::Function*>& functions,
                            std::unordered_map<std::string, llvm::Type*>& types) {
    codegen::Function* function = new codegen::Function("String.__iterator_at", "Generic");
    functions["String.__iterator_at"] = function;
    function->addArgument("self", "String");
    function->addArgument("index", "int");

    llvm::FunctionType* funcType = llvm::FunctionType::get(
        getPtr(context), {getPtr(context), llvm::Type::getInt32Ty(context)}, false);
    llvm::Function* func = llvm::Function::Create(funcType, llvm::Function::ExternalLinkage,
                                                  "String.__iterator_at", module);
    func->getArg(0)->setName("self");
    func->getArg(1)->setName("index");

    llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", func);
    llvm::IRBuilder<> builder(entry);
    llvm::BasicBlock* checkBounds = llvm::BasicBlock::Create(context, "checkBounds", func);
    llvm::BasicBlock* boxChar = llvm::BasicBlock::Create(context, "boxChar", func);
    llvm::BasicBlock* retNull = llvm::BasicBlock::Create(context, "retNull", func);

    builder.CreateCondBr(builder.CreateIsNull(func->getArg(0)), retNull, checkBounds);

    builder.SetInsertPoint(checkBounds);
    llvm::Value* length = builder.CreateLoad(llvm::Type::getInt32Ty(context),
                                             builder.CreateStructGEP(types["String"], func->getArg(0), 2));
    llvm::Value* inside = builder.CreateAnd(builder.CreateICmpSGE(func->getArg(1), builder.getInt32(0)),
                                            builder.CreateICmpSLT(func->getArg(1), length));
    builder.CreateCondBr(inside, boxChar, retNull);

    builder.SetInsertPoint(boxChar);
    llvm::Value* data = builder.CreateLoad(getPtr(context),
                                           builder.CreateStructGEP(types["String"], func->getArg(0), 1));
    llvm::Value* charPtr = builder.CreateGEP(llvm::Type::getInt8Ty(context), data,
                                             builder.CreateZExt(func->getArg(1), builder.getInt64Ty()));
    llvm::Value* character = builder.CreateLoad(llvm::Type::getInt8Ty(context), charPtr);

    llvm::Value* box = allocIteratorObject(builder, module, types["Generic"]);
    llvm::Value* payload = allocIteratorObject(builder, module, llvm::Type::getInt8Ty(context));
    builder.CreateStore(character, payload);
    builder.CreateStore(module->getGlobalVariable("Types.char")->getInitializer(),
                        builder.CreateStructGEP(types["Generic"], box, 0));
    builder.CreateStore(payload, builder.CreateStructGEP(types["Generic"], box, 1));
    builder.CreateRet(box);

    builder.SetInsertPoint(retNull);
    builder.CreateRet(llvm::ConstantPointerNull::get(llvm::cast<llvm::PointerType>(getPtr(context))));
}

void defineStringIteratorSet(llvm::Module* module, llvm::LLVMContext &context,
                             std::unordered_map<std::string, codegen::Function*>& functions,
                             std::unordered_map<std::string, llvm::Type*>& types) {
    codegen::Function* function = new codegen::Function("String.__iterator_set", "int");
    functions["String.__iterator_set"] = function;
    function->addArgument("self", "String");
    function->addArgument("index", "int");
    function->addArgument("value", "Generic");

    llvm::FunctionType* funcType = llvm::FunctionType::get(
        llvm::Type::getInt32Ty(context), {getPtr(context), llvm::Type::getInt32Ty(context), getPtr(context)}, false);
    llvm::Function* func = llvm::Function::Create(funcType, llvm::Function::ExternalLinkage,
                                                  "String.__iterator_set", module);
    func->getArg(0)->setName("self");
    func->getArg(1)->setName("index");
    func->getArg(2)->setName("value");

    llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", func);
    llvm::IRBuilder<> builder(entry);
    llvm::BasicBlock* checkBox = llvm::BasicBlock::Create(context, "checkBox", func);
    llvm::BasicBlock* checkBounds = llvm::BasicBlock::Create(context, "checkBounds", func);
    llvm::BasicBlock* storeChar = llvm::BasicBlock::Create(context, "storeChar", func);
    llvm::BasicBlock* refuse = llvm::BasicBlock::Create(context, "refuse", func);

    builder.CreateCondBr(builder.CreateOr(builder.CreateIsNull(func->getArg(0)),
                                          builder.CreateIsNull(func->getArg(2))), refuse, checkBox);

    builder.SetInsertPoint(checkBox);
    llvm::Value* kind = builder.CreateLoad(llvm::Type::getInt64Ty(context),
                                           builder.CreateStructGEP(types["Generic"], func->getArg(2), 0));
    llvm::Value* isChar = builder.CreateICmpEQ(
        kind, module->getGlobalVariable("Types.char")->getInitializer());
    builder.CreateCondBr(isChar, checkBounds, refuse);

    builder.SetInsertPoint(checkBounds);
    llvm::Value* length = builder.CreateLoad(llvm::Type::getInt32Ty(context),
                                             builder.CreateStructGEP(types["String"], func->getArg(0), 2));
    builder.CreateCondBr(builder.CreateICmpULT(func->getArg(1), length), storeChar, refuse);

    builder.SetInsertPoint(storeChar);
    llvm::Value* data = builder.CreateLoad(getPtr(context),
                                           builder.CreateStructGEP(types["String"], func->getArg(0), 1));
    llvm::Value* element = builder.CreateGEP(llvm::Type::getInt8Ty(context), data,
                                             builder.CreateZExt(func->getArg(1), builder.getInt64Ty()));
    llvm::Value* payload = builder.CreateLoad(getPtr(context),
                                             builder.CreateStructGEP(types["Generic"], func->getArg(2), 1));
    builder.CreateStore(builder.CreateLoad(llvm::Type::getInt8Ty(context), payload), element);
    builder.CreateRet(builder.getInt32(0));

    builder.SetInsertPoint(refuse);
    builder.CreateRet(builder.getInt32(-1));
}

void defineArrayIteratorAt(llvm::Module* module, llvm::LLVMContext &context,
                           std::unordered_map<std::string, codegen::Function*>& functions) {
    codegen::Function* function = new codegen::Function("Array.__iterator_at", "Generic");
    functions["Array.__iterator_at"] = function;
    function->addArgument("self", "Array");
    function->addArgument("index", "int");

    llvm::FunctionType* funcType = llvm::FunctionType::get(
        getPtr(context), {getPtr(context), llvm::Type::getInt32Ty(context)}, false);
    llvm::Function* func = llvm::Function::Create(funcType, llvm::Function::ExternalLinkage,
                                                  "Array.__iterator_at", module);
    func->getArg(0)->setName("self");
    func->getArg(1)->setName("index");

    llvm::Function* atFunc = module->getFunction("Array.at");
    if(!atFunc)
        throw utils::InvalidExpressionException(326, {"Array.at"});

    llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", func);
    llvm::IRBuilder<> builder(entry);
    builder.CreateRet(builder.CreateCall(atFunc, {func->getArg(0), func->getArg(1)}));
}

void defineArrayIteratorSet(llvm::Module* module, llvm::LLVMContext &context,
                            std::unordered_map<std::string, codegen::Function*>& functions) {
    codegen::Function* function = new codegen::Function("Array.__iterator_set", "int");
    functions["Array.__iterator_set"] = function;
    function->addArgument("self", "Array");
    function->addArgument("index", "int");
    function->addArgument("value", "Generic");

    llvm::FunctionType* funcType = llvm::FunctionType::get(
        llvm::Type::getInt32Ty(context),
        {getPtr(context), llvm::Type::getInt32Ty(context), getPtr(context)}, false);
    llvm::Function* func = llvm::Function::Create(funcType, llvm::Function::ExternalLinkage,
                                                  "Array.__iterator_set", module);
    func->getArg(0)->setName("self");
    func->getArg(1)->setName("index");
    func->getArg(2)->setName("value");

    llvm::Function* storeFunc = module->getFunction("Array.store");
    if(!storeFunc)
        throw utils::InvalidExpressionException(326, {"Array.store"});

    llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", func);
    llvm::IRBuilder<> builder(entry);
    builder.CreateRet(builder.CreateCall(storeFunc, {func->getArg(0), func->getArg(1), func->getArg(2)}));
}

void defineIteratorClass(llvm::Module* module, llvm::LLVMContext &context,
                         std::unordered_map<std::string, std::vector<codegen::ClassMem*>>& classMemMap,
                         std::unordered_map<std::string, codegen::Function*>& functions,
                         std::unordered_map<std::string, llvm::Type*>& types,
                         std::unordered_map<std::string, std::vector<std::string>>& inhers) {
    std::vector<llvm::Type*> elements;
    elements.push_back(llvm::Type::getInt64Ty(context));
    elements.push_back(getPtr(context));
    elements.push_back(llvm::Type::getInt32Ty(context));
    elements.push_back(getPtr(context));
    elements.push_back(getPtr(context));

    types["Iterator"] = llvm::StructType::create(context, elements, "Iterator");
    inhers["Iterator"] = {};
    classMemMap["Iterator"] = std::vector<codegen::ClassMem*>();
    llvm::Type* iterType = types["Iterator"];

    classMemMap["Iterator"].push_back(new codegen::ClassMem(codegen::FUNCTION, codegen::PUBLIC, "next", "Iterator"));
    classMemMap["Iterator"].push_back(new codegen::ClassMem(codegen::FUNCTION, codegen::PUBLIC, "prev", "Iterator"));
    classMemMap["Iterator"].push_back(new codegen::ClassMem(codegen::FUNCTION, codegen::PUBLIC, "get", "Generic"));
    classMemMap["Iterator"].push_back(new codegen::ClassMem(codegen::FUNCTION, codegen::PUBLIC, "set", "int"));
    classMemMap["Iterator"].push_back(new codegen::ClassMem(codegen::FUNCTION, codegen::PUBLIC, "==Iterator", "bool"));
    classMemMap["Iterator"].push_back(new codegen::ClassMem(codegen::FUNCTION, codegen::PUBLIC, "!=Iterator", "bool"));

    defineIteratorStep(module, context, functions, iterType, true);
    defineIteratorStep(module, context, functions, iterType, false);
    defineIteratorAdvance(module, context, functions, iterType);
    defineIteratorGet(module, context, functions, iterType);
    defineIteratorSet(module, context, functions, iterType);
    defineIteratorEquality(module, context, functions, iterType, true);
    defineIteratorEquality(module, context, functions, iterType, false);

    for (auto* member : classMemMap["Iterator"]) member->selfMayBeNull = true;
}

void defineContainerBegin(llvm::Module* module, llvm::LLVMContext &context,
                          std::unordered_map<std::string, codegen::Function*>& functions,
                          llvm::Type* iterType, const std::string& ownerType, llvm::Value* accessor,
                          llvm::Value* setter) {
    std::string funcName = ownerType + ".begin";
    codegen::Function* function = new codegen::Function(funcName, "Iterator");
    functions[funcName] = function;
    function->addArgument("self", ownerType);

    llvm::FunctionType* funcType = llvm::FunctionType::get(getPtr(context), {getPtr(context)}, false);
    llvm::Function* func = llvm::Function::Create(funcType, llvm::Function::ExternalLinkage, funcName, module);
    func->getArg(0)->setName("self");

    llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", func);
    llvm::IRBuilder<> builder(entry);
    builder.CreateRet(createIterator(builder, module, iterType, func->getArg(0), builder.getInt32(0), accessor, setter));
}

void defineContainerEnd(llvm::Module* module, llvm::LLVMContext &context,
                        std::unordered_map<std::string, codegen::Function*>& functions,
                        llvm::Type* iterType, const std::string& ownerType,
                        llvm::Function* lengthFunc, llvm::Value* accessor, llvm::Value* setter) {
    std::string funcName = ownerType + ".end";
    codegen::Function* function = new codegen::Function(funcName, "Iterator");
    functions[funcName] = function;
    function->addArgument("self", ownerType);

    llvm::FunctionType* funcType = llvm::FunctionType::get(getPtr(context), {getPtr(context)}, false);
    llvm::Function* func = llvm::Function::Create(funcType, llvm::Function::ExternalLinkage, funcName, module);
    func->getArg(0)->setName("self");

    llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", func);
    llvm::IRBuilder<> builder(entry);
    llvm::BasicBlock* emptyBlock = llvm::BasicBlock::Create(context, "empty", func);
    llvm::BasicBlock* sizeBlock = llvm::BasicBlock::Create(context, "size", func);
    llvm::BasicBlock* mergeBlock = llvm::BasicBlock::Create(context, "merge", func);

    builder.CreateCondBr(builder.CreateIsNull(func->getArg(0)), emptyBlock, sizeBlock);

    builder.SetInsertPoint(sizeBlock);
    llvm::Value* size = builder.CreateCall(lengthFunc, {func->getArg(0)});
    llvm::Value* sized = createIterator(builder, module, iterType, func->getArg(0), size, accessor, setter);
    llvm::BasicBlock* sizeEnd = builder.GetInsertBlock();
    builder.CreateBr(mergeBlock);

    builder.SetInsertPoint(emptyBlock);
    llvm::Value* empty = createIterator(builder, module, iterType, func->getArg(0), builder.getInt32(0), accessor, setter);
    llvm::BasicBlock* emptyEnd = builder.GetInsertBlock();
    builder.CreateBr(mergeBlock);

    builder.SetInsertPoint(mergeBlock);
    llvm::PHINode* result = builder.CreatePHI(getPtr(context), 2);
    result->addIncoming(sized, sizeEnd);
    result->addIncoming(empty, emptyEnd);
    builder.CreateRet(result);
}

}

bool defineIteratorSupport(llvm::Module* module, llvm::LLVMContext &context,
                           std::unordered_map<std::string, codegen::Function*>& functions,
                           std::unordered_map<std::string, llvm::Type*>& types,
                           std::unordered_map<std::string, std::vector<codegen::ClassMem*>>& classMemMap,
                           const std::string& ownerType) {
    auto membersIt = classMemMap.find(ownerType);
    if(membersIt == classMemMap.end()) return false;

    bool accessorPublic = false, lengthPublic = false;
    for (auto* member : membersIt->second) {
        if(member->name == "__iterator_at" && member->access == codegen::PUBLIC) accessorPublic = true;
        if(member->name == "size" && member->access == codegen::PUBLIC) lengthPublic = true;
    }
    if(!accessorPublic || !lengthPublic) return false;

    auto accessorIt = functions.find(ownerType + ".__iterator_at");
    auto lengthIt = functions.find(ownerType + ".size");
    if(accessorIt == functions.end() || lengthIt == functions.end()) return false;
    codegen::Function* accessor = accessorIt->second;
    codegen::Function* length = lengthIt->second;
    if(accessor->returnType != "Generic" || accessor->arguments.size() != 2 || accessor->arguments[1]->type != "int") return false;
    if(length->returnType != "int" || length->arguments.size() != 1) return false;

    if(functions.count(ownerType + ".begin") != 0 || functions.count(ownerType + ".end") != 0) return false;

    llvm::Function* accessorFn = module->getFunction(ownerType + ".__iterator_at");
    llvm::Function* lengthFn = module->getFunction(ownerType + ".size");
    if(!accessorFn || !lengthFn) return false;

    llvm::Function* setterFn = nullptr;
    for (auto* member : membersIt->second) {
        if(member->name != "__iterator_set" || member->access != codegen::PUBLIC) continue;
        auto setterIt = functions.find(ownerType + ".__iterator_set");
        if(setterIt == functions.end()) break;
        codegen::Function* setter = setterIt->second;
        if(setter->returnType != "int" || setter->arguments.size() != 3) break;
        if(setter->arguments[1]->type != "int" || setter->arguments[2]->type != "Generic") break;
        setterFn = module->getFunction(ownerType + ".__iterator_set");
        break;
    }

    auto typesIt = types.find("Iterator");
    if(typesIt == types.end()) return false;
    llvm::Type* iterType = typesIt->second;

    defineContainerBegin(module, context, functions, iterType, ownerType, accessorFn, setterFn);
    defineContainerEnd(module, context, functions, iterType, ownerType, lengthFn, accessorFn, setterFn);

    classMemMap[ownerType].push_back(new codegen::ClassMem(codegen::FUNCTION, codegen::PUBLIC, "begin", "Iterator"));
    classMemMap[ownerType].push_back(new codegen::ClassMem(codegen::FUNCTION, codegen::PUBLIC, "end", "Iterator"));
    for (auto* member : classMemMap[ownerType]) {
        if(member->type == codegen::FUNCTION && (member->name == "begin" || member->name == "end"))
            member->selfMayBeNull = true;
    }
    return true;
}

void defineIteratorClasses(llvm::Module* module, llvm::LLVMContext &context,
                           std::unordered_map<std::string, std::vector<codegen::ClassMem*>>& classMemMap,
                           std::unordered_map<std::string, codegen::Function*>& functions,
                           std::unordered_map<std::string, llvm::Type*>& types,
                           std::unordered_map<std::string, std::vector<std::string>>& inhers) {
    defineIteratorClass(module, context, classMemMap, functions, types, inhers);

    defineStringIteratorAt(module, context, functions, types);
    defineArrayIteratorAt(module, context, functions);
    defineArrayIteratorSet(module, context, functions);
    defineStringIteratorSet(module, context, functions, types);
    for (const std::string ownerType : {"String", "Array"}) {
        classMemMap[ownerType].push_back(new codegen::ClassMem(codegen::FUNCTION, codegen::PUBLIC, "__iterator_at", "Generic"));
        for (auto* member : classMemMap[ownerType]) {
            if(member->type == codegen::FUNCTION && member->name == "__iterator_at") member->selfMayBeNull = true;
        }

        classMemMap[ownerType].push_back(new codegen::ClassMem(codegen::FUNCTION, codegen::PUBLIC, "__iterator_set", "int"));
        for (auto* member : classMemMap[ownerType]) {
            if(member->type == codegen::FUNCTION && member->name == "__iterator_set") member->selfMayBeNull = true;
        }
        defineIteratorSupport(module, context, functions, types, classMemMap, ownerType);
    }
}

}
