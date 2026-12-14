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

#include <Cabbagelang/String.h>

namespace cabbagelang {

static llvm::Value* createStringDataCopy(llvm::IRBuilder<> &builder, llvm::Module* module, llvm::Value* srcData, llvm::Value* len) {
    llvm::Value* allocSize32 = builder.CreateAdd(len, builder.getInt32(1));
    llvm::Value* allocSize64 = builder.CreateZExt(allocSize32, builder.getInt64Ty());

    llvm::FunctionType* gcNewRawTy = llvm::FunctionType::get(getPtr(builder.getContext()), {builder.getInt64Ty()}, false);
    llvm::Function* gcNewRawFn = module->getFunction("__cabbagelang_gc_new_raw");
    if (!gcNewRawFn) {
        gcNewRawFn = llvm::Function::Create(gcNewRawTy, llvm::Function::ExternalLinkage, "__cabbagelang_gc_new_raw", module);
    }

    llvm::Value* newData = builder.CreateCall(gcNewRawFn, {allocSize64});
    builder.CreateMemCpy(newData, llvm::MaybeAlign(1), srcData, llvm::MaybeAlign(1), allocSize64);
    return newData;
}

static llvm::Value* createEmptyStringData(llvm::IRBuilder<> &builder, llvm::Module* module) {
    llvm::FunctionType* gcNewRawTy = llvm::FunctionType::get(getPtr(builder.getContext()), {builder.getInt64Ty()}, false);
    llvm::Function* gcNewRawFn = module->getFunction("__cabbagelang_gc_new_raw");
    if (!gcNewRawFn) {
        gcNewRawFn = llvm::Function::Create(gcNewRawTy, llvm::Function::ExternalLinkage, "__cabbagelang_gc_new_raw", module);
    }

    llvm::Value* data = builder.CreateCall(gcNewRawFn, {builder.getInt64(1)});
    builder.CreateStore(builder.getInt8(0), data);
    return data;
}

static llvm::Value* createStringData(llvm::IRBuilder<> &builder, llvm::Module* module, llvm::Value* size64) {
    llvm::FunctionType* gcNewRawTy = llvm::FunctionType::get(getPtr(builder.getContext()), {builder.getInt64Ty()}, false);
    llvm::Function* gcNewRawFn = module->getFunction("__cabbagelang_gc_new_raw");
    if (!gcNewRawFn) {
        gcNewRawFn = llvm::Function::Create(gcNewRawTy, llvm::Function::ExternalLinkage, "__cabbagelang_gc_new_raw", module);
    }
    return builder.CreateCall(gcNewRawFn, {size64});
}

static llvm::Value* grownCapacity(llvm::IRBuilder<> &builder, llvm::Value* need) {
    llvm::Value* doubled = builder.CreateMul(need, builder.getInt32(2));
    llvm::Value* floor = builder.getInt32(16);
    return builder.CreateSelect(builder.CreateICmpUGT(doubled, floor), doubled, floor);
}

static llvm::Value* createStringInstance(llvm::IRBuilder<> &builder, llvm::Module* module, llvm::Type* stringType, llvm::Value* data, llvm::Value* len, llvm::Value* cap) {
    llvm::FunctionType* gcNewRawTy = llvm::FunctionType::get(getPtr(builder.getContext()), {builder.getInt64Ty()}, false);
    llvm::Function* gcNewRawFn = module->getFunction("__cabbagelang_gc_new_raw");
    if (!gcNewRawFn) {
        gcNewRawFn = llvm::Function::Create(gcNewRawTy, llvm::Function::ExternalLinkage, "__cabbagelang_gc_new_raw", module);
    }

    llvm::Value* instance = builder.CreateCall(gcNewRawFn, {builder.getInt64(module->getDataLayout().getTypeAllocSize(stringType))});

    llvm::GlobalVariable* totVar = module->getGlobalVariable("__tot");
    if (!totVar) {
        totVar = new llvm::GlobalVariable(*module, builder.getInt64Ty(), false, llvm::GlobalValue::ExternalLinkage, builder.getInt64(0), "__tot");
    }
    llvm::Value* newTot = builder.CreateAdd(builder.CreateLoad(builder.getInt64Ty(), totVar), builder.getInt64(1));
    builder.CreateStore(newTot, totVar);
    builder.CreateStore(newTot, builder.CreateStructGEP(stringType, instance, 0));
    builder.CreateStore(data, builder.CreateStructGEP(stringType, instance, 1));
    builder.CreateStore(len, builder.CreateStructGEP(stringType, instance, 2));
    builder.CreateStore(cap, builder.CreateStructGEP(stringType, instance, 3));
    return instance;
}

static llvm::Value* normalizeString(llvm::IRBuilder<> &builder, llvm::Module* module, llvm::Type* stringType, llvm::Value* str) {
    llvm::GlobalVariable* emptyString = module->getGlobalVariable("__cabbagelang_empty_string");
    if (!emptyString) {
        llvm::LLVMContext &context = builder.getContext();
        llvm::ArrayType* dataType = llvm::ArrayType::get(llvm::Type::getInt8Ty(context), 1);
        llvm::GlobalVariable* emptyData = new llvm::GlobalVariable(
            *module, dataType, true, llvm::GlobalValue::InternalLinkage,
            llvm::ConstantDataArray::getString(context, "", true), "__cabbagelang_empty_string_data"
        );
        llvm::Constant* fields[] = {
            builder.getInt64(0),
            llvm::ConstantExpr::getBitCast(emptyData, getPtr(context)),
            builder.getInt32(0),
            builder.getInt32(0)
        };
        emptyString = new llvm::GlobalVariable(
            *module, stringType, true, llvm::GlobalValue::InternalLinkage,
            llvm::ConstantStruct::get(llvm::cast<llvm::StructType>(stringType), fields), "__cabbagelang_empty_string"
        );
    }
    return builder.CreateSelect(builder.CreateIsNull(str), emptyString, str);
}

void defineStringMethods(llvm::Module* module, llvm::LLVMContext &context,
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
        codegen::Function* function = new codegen::Function("String.__init__", "void");
        functions["String.__init__"] = function;
        function->addArgument("self", "String");
        function->addArgument("value", "String", llvm_nullptr);

        llvm::FunctionType* funcType = llvm::FunctionType::get(llvm::Type::getVoidTy(context), {getPtr(context), getPtr(context)}, false);
        llvm::Function* func = llvm::Function::Create(funcType, llvm::Function::ExternalLinkage, "String.__init__", module);
        func->getArg(0)->setName("self");
        func->getArg(1)->setName("value");

        llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", func);
        llvm::IRBuilder<> builder(entry);

        initTot(builder, func->getArg(0), types["String"]);

        llvm::Value* isNull = builder.CreateIsNull(func->getArg(1));
        llvm::BasicBlock* ifNull = llvm::BasicBlock::Create(context, "ifNull", func);
        llvm::BasicBlock* ifNotNull = llvm::BasicBlock::Create(context, "ifNotNull", func);
        builder.CreateCondBr(isNull, ifNull, ifNotNull);

        builder.SetInsertPoint(ifNotNull);
        llvm::Value* srcData = builder.CreateLoad(getPtr(context), builder.CreateStructGEP(types["String"], func->getArg(1), 1));
        llvm::Value* srcLen = builder.CreateLoad(builder.getInt32Ty(), builder.CreateStructGEP(types["String"], func->getArg(1), 2));
        llvm::Value* newData = createStringDataCopy(builder, module, srcData, srcLen);
        builder.CreateStore(newData, builder.CreateStructGEP(types["String"], func->getArg(0), 1));
        builder.CreateStore(srcLen, builder.CreateStructGEP(types["String"], func->getArg(0), 2));

        builder.CreateStore(builder.CreateAdd(srcLen, builder.getInt32(1)), builder.CreateStructGEP(types["String"], func->getArg(0), 3));
        builder.CreateRetVoid();

        builder.SetInsertPoint(ifNull);
        llvm::Value* emptyData = createEmptyStringData(builder, module);
        builder.CreateStore(emptyData, builder.CreateStructGEP(types["String"], func->getArg(0), 1));
        builder.CreateStore(builder.getInt32(0), builder.CreateStructGEP(types["String"], func->getArg(0), 2));
        builder.CreateStore(builder.getInt32(1), builder.CreateStructGEP(types["String"], func->getArg(0), 3));
        builder.CreateRetVoid();
    }

    {
        codegen::Function* function = new codegen::Function("String.length", "int");
        functions["String.length"] = function;
        function->addArgument("self", "String");

        llvm::FunctionType* funcType = llvm::FunctionType::get(llvm::Type::getInt32Ty(context), {getPtr(context)}, false);
        llvm::Function* func = llvm::Function::Create(funcType, llvm::Function::ExternalLinkage, "String.length", module);
        func->getArg(0)->setName("self");

        llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", func);
        llvm::IRBuilder<> builder(entry);

        builder.CreateRet(builder.CreateLoad(builder.getInt32Ty(), builder.CreateStructGEP(types["String"], normalizeString(builder, module, types["String"], func->getArg(0)), 2)));
    }

    {
        codegen::Function* function = new codegen::Function("String.size", "int");
        functions["String.size"] = function;
        function->addArgument("self", "String");

        llvm::FunctionType* funcType = llvm::FunctionType::get(llvm::Type::getInt32Ty(context), {getPtr(context)}, false);
        llvm::Function* func = llvm::Function::Create(funcType, llvm::Function::ExternalLinkage, "String.size", module);
        func->getArg(0)->setName("self");

        llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", func);
        llvm::IRBuilder<> builder(entry);

        builder.CreateRet(builder.CreateLoad(builder.getInt32Ty(), builder.CreateStructGEP(types["String"], normalizeString(builder, module, types["String"], func->getArg(0)), 2)));
    }

    {
        llvm::FunctionType* funcType = llvm::FunctionType::get(
            llvm::Type::getInt32Ty(context), {getPtr(context), getPtr(context)}, false);
        llvm::Function* func = llvm::Function::Create(funcType, llvm::Function::InternalLinkage, "String.__compare__", module);
        func->getArg(0)->setName("self");
        func->getArg(1)->setName("other");

        llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", func);
        llvm::IRBuilder<> builder(entry);

        llvm::Value* self = normalizeString(builder, module, types["String"], func->getArg(0));
        llvm::Value* other = normalizeString(builder, module, types["String"], func->getArg(1));
        llvm::Value* selfData = builder.CreateLoad(getPtr(context), builder.CreateStructGEP(types["String"], self, 1));
        llvm::Value* selfLength = builder.CreateLoad(builder.getInt32Ty(), builder.CreateStructGEP(types["String"], self, 2));
        llvm::Value* otherData = builder.CreateLoad(getPtr(context), builder.CreateStructGEP(types["String"], other, 1));
        llvm::Value* otherLength = builder.CreateLoad(builder.getInt32Ty(), builder.CreateStructGEP(types["String"], other, 2));

        llvm::Value* sharedLength = builder.CreateSelect(builder.CreateICmpSLT(selfLength, otherLength), selfLength, otherLength);
        llvm::FunctionType* memcmpType = llvm::FunctionType::get(
            builder.getInt32Ty(), {getPtr(context), getPtr(context), builder.getInt64Ty()}, false);
        llvm::Function* memcmpFn = llvm::cast<llvm::Function>(module->getOrInsertFunction("memcmp", memcmpType).getCallee());
        llvm::Value* prefix = builder.CreateCall(memcmpFn, {selfData, otherData, builder.CreateSExt(sharedLength, builder.getInt64Ty())});

        llvm::Value* lengthDiff = builder.CreateSub(selfLength, otherLength);
        builder.CreateRet(builder.CreateSelect(builder.CreateICmpNE(prefix, builder.getInt32(0)), prefix, lengthDiff));
    }

    {
        codegen::Function* function = new codegen::Function("String.[int", "char");
        functions["String.[int"] = function;
        function->addArgument("self", "String");
        function->addArgument("index", "int");

        llvm::FunctionType* funcType = llvm::FunctionType::get(llvm::Type::getInt8Ty(context), {getPtr(context), llvm::Type::getInt32Ty(context)}, false);
        llvm::Function* func = llvm::Function::Create(funcType, llvm::Function::ExternalLinkage, "String.[int", module);
        func->getArg(0)->setName("self");
        func->getArg(1)->setName("index");

        llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", func);
        llvm::IRBuilder<> builder(entry);

        llvm::Value* self = normalizeString(builder, module, types["String"], func->getArg(0));
        llvm::Value* length = builder.CreateLoad(builder.getInt32Ty(), builder.CreateStructGEP(types["String"], self, 2));
        llvm::BasicBlock* ifInRange = llvm::BasicBlock::Create(context, "ifInRange", func);
        llvm::BasicBlock* ifOutOfRange = llvm::BasicBlock::Create(context, "ifOutOfRange", func);
        builder.CreateCondBr(builder.CreateICmpULT(func->getArg(1), length), ifInRange, ifOutOfRange);

        builder.SetInsertPoint(ifOutOfRange);
        builder.CreateRet(builder.getInt8(0));

        builder.SetInsertPoint(ifInRange);
        llvm::Value* data = builder.CreateLoad(getPtr(context), builder.CreateStructGEP(types["String"], self, 1));
        llvm::Value* element = builder.CreateGEP(llvm::Type::getInt8Ty(context), data, builder.CreateSExt(func->getArg(1), builder.getInt64Ty()));
        builder.CreateRet(builder.CreateLoad(builder.getInt8Ty(), element));
    }

    {
        llvm::FunctionType* funcType = llvm::FunctionType::get(
            llvm::Type::getInt32Ty(context),
            {getPtr(context), llvm::Type::getInt32Ty(context), llvm::Type::getInt8Ty(context)}, false);
        llvm::Function* func = llvm::Function::Create(funcType, llvm::Function::InternalLinkage, "String.store", module);
        func->getArg(0)->setName("self");
        func->getArg(1)->setName("index");
        func->getArg(2)->setName("value");

        llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", func);
        llvm::IRBuilder<> builder(entry);
        llvm::BasicBlock* ifNull = llvm::BasicBlock::Create(context, "ifNull", func);
        llvm::BasicBlock* ifNonNull = llvm::BasicBlock::Create(context, "ifNonNull", func);
        builder.CreateCondBr(builder.CreateIsNull(func->getArg(0)), ifNull, ifNonNull);

        builder.SetInsertPoint(ifNull);
        builder.CreateRet(builder.getInt32(-1));

        builder.SetInsertPoint(ifNonNull);
        llvm::Value* length = builder.CreateLoad(llvm::Type::getInt32Ty(context),
                                                 builder.CreateStructGEP(types["String"], func->getArg(0), 2));
        llvm::BasicBlock* ifValid = llvm::BasicBlock::Create(context, "ifValid", func);
        llvm::BasicBlock* ifInvalid = llvm::BasicBlock::Create(context, "ifInvalid", func);

        builder.CreateCondBr(builder.CreateICmpULT(func->getArg(1), length), ifValid, ifInvalid);

        builder.SetInsertPoint(ifInvalid);
        builder.CreateRet(builder.getInt32(-1));

        builder.SetInsertPoint(ifValid);
        llvm::Value* data = builder.CreateLoad(getPtr(context), builder.CreateStructGEP(types["String"], func->getArg(0), 1));
        llvm::Value* element = builder.CreateGEP(llvm::Type::getInt8Ty(context), data,
                                                 builder.CreateSExt(func->getArg(1), builder.getInt64Ty()));
        builder.CreateStore(func->getArg(2), element);
        builder.CreateRet(builder.getInt32(0));
    }

    {
        codegen::Function* function = new codegen::Function("String.=String", "String");
        functions["String.=String"] = function;
        function->addArgument("self", "String");
        function->addArgument("other", "String");

        llvm::FunctionType* funcType = llvm::FunctionType::get(getPtr(context), {getPtr(context), getPtr(context)}, false);
        llvm::Function* func = llvm::Function::Create(funcType, llvm::Function::ExternalLinkage, "String.=String", module);
        func->getArg(0)->setName("self");
        func->getArg(1)->setName("other");

        llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", func);
        llvm::IRBuilder<> builder(entry);

        llvm::Value* selfSlot = builder.CreateAlloca(getPtr(context), nullptr, "selfSlot");
        builder.CreateStore(func->getArg(0), selfSlot);
        llvm::BasicBlock* ifNull = llvm::BasicBlock::Create(context, "ifNull", func);
        llvm::BasicBlock* ifNotNull = llvm::BasicBlock::Create(context, "ifNotNull", func);
        builder.CreateCondBr(builder.CreateIsNull(func->getArg(0)), ifNull, ifNotNull);

        builder.SetInsertPoint(ifNull);
        llvm::Value* fresh = createStringInstance(builder, module, types["String"], createEmptyStringData(builder, module), builder.getInt32(0), builder.getInt32(1));
        builder.CreateStore(fresh, selfSlot);
        builder.CreateBr(ifNotNull);

        builder.SetInsertPoint(ifNotNull);
        llvm::Value* self = builder.CreateLoad(getPtr(context), selfSlot);
        llvm::Value* other = normalizeString(builder, module, types["String"], func->getArg(1));
        llvm::Value* otherLength = builder.CreateLoad(builder.getInt32Ty(), builder.CreateStructGEP(types["String"], other, 2));
        llvm::Value* otherData = builder.CreateLoad(getPtr(context), builder.CreateStructGEP(types["String"], other, 1));
        llvm::Value* newData = createStringDataCopy(builder, module, otherData, otherLength);
        builder.CreateStore(newData, builder.CreateStructGEP(types["String"], self, 1));
        builder.CreateStore(otherLength, builder.CreateStructGEP(types["String"], self, 2));
        builder.CreateStore(builder.CreateAdd(otherLength, builder.getInt32(1)), builder.CreateStructGEP(types["String"], self, 3));
        builder.CreateRet(self);
    }

    {
        codegen::Function* function = new codegen::Function("String.+=String", "String");
        functions["String.+=String"] = function;
        function->addArgument("self", "String");
        function->addArgument("other", "String");

        llvm::FunctionType* funcType = llvm::FunctionType::get(getPtr(context), {getPtr(context), getPtr(context)}, false);
        llvm::Function* func = llvm::Function::Create(funcType, llvm::Function::ExternalLinkage, "String.+=String", module);
        func->getArg(0)->setName("self");
        func->getArg(1)->setName("other");

        llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", func);
        llvm::IRBuilder<> builder(entry);

        llvm::Value* selfSlot = builder.CreateAlloca(getPtr(context), nullptr, "selfSlot");
        builder.CreateStore(func->getArg(0), selfSlot);
        llvm::BasicBlock* ifNull = llvm::BasicBlock::Create(context, "ifNull", func);
        llvm::BasicBlock* ifNotNull = llvm::BasicBlock::Create(context, "ifNotNull", func);
        builder.CreateCondBr(builder.CreateIsNull(func->getArg(0)), ifNull, ifNotNull);

        builder.SetInsertPoint(ifNull);
        builder.CreateStore(createStringInstance(builder, module, types["String"], createEmptyStringData(builder, module), builder.getInt32(0), builder.getInt32(1)), selfSlot);
        builder.CreateBr(ifNotNull);

        builder.SetInsertPoint(ifNotNull);
        llvm::Value* self = builder.CreateLoad(getPtr(context), selfSlot);
        llvm::Value* other = normalizeString(builder, module, types["String"], func->getArg(1));
        llvm::Value* selfLength = builder.CreateLoad(builder.getInt32Ty(), builder.CreateStructGEP(types["String"], self, 2));
        llvm::Value* otherLength = builder.CreateLoad(builder.getInt32Ty(), builder.CreateStructGEP(types["String"], other, 2));
        llvm::Value* newLength = builder.CreateAdd(selfLength, otherLength);

        llvm::Value* needed = builder.CreateAdd(newLength, builder.getInt32(1));
        llvm::Value* capacity = builder.CreateLoad(builder.getInt32Ty(), builder.CreateStructGEP(types["String"], self, 3));

        llvm::BasicBlock* appendInPlace = llvm::BasicBlock::Create(context, "appendInPlace", func);
        llvm::BasicBlock* appendGrow = llvm::BasicBlock::Create(context, "appendGrow", func);
        llvm::BasicBlock* appendEnd = llvm::BasicBlock::Create(context, "appendEnd", func);
        builder.CreateCondBr(builder.CreateICmpUGE(capacity, needed), appendInPlace, appendGrow);

        builder.SetInsertPoint(appendInPlace);
        llvm::Value* selfDataInPlace = builder.CreateLoad(getPtr(context), builder.CreateStructGEP(types["String"], self, 1));
        llvm::Value* dest = builder.CreateGEP(llvm::Type::getInt8Ty(context), selfDataInPlace, builder.CreateZExt(selfLength, builder.getInt64Ty()));
        llvm::FunctionType* memmoveType = llvm::FunctionType::get(getPtr(context), {getPtr(context), getPtr(context), builder.getInt64Ty()}, false);
        llvm::Function* memmoveFn = llvm::cast<llvm::Function>(module->getOrInsertFunction("memmove", memmoveType).getCallee());
        builder.CreateCall(memmoveFn, {dest,
            builder.CreateLoad(getPtr(context), builder.CreateStructGEP(types["String"], other, 1)),
            builder.CreateZExt(builder.CreateAdd(otherLength, builder.getInt32(1)), builder.getInt64Ty())});
        builder.CreateStore(newLength, builder.CreateStructGEP(types["String"], self, 2));
        builder.CreateBr(appendEnd);

        builder.SetInsertPoint(appendGrow);
        llvm::Value* newCapacity = grownCapacity(builder, needed);
        llvm::Value* selfDataGrow = builder.CreateLoad(getPtr(context), builder.CreateStructGEP(types["String"], self, 1));
        llvm::Value* newData = createStringData(builder, module, builder.CreateZExt(newCapacity, builder.getInt64Ty()));
        builder.CreateMemCpy(newData, llvm::MaybeAlign(1), selfDataGrow, llvm::MaybeAlign(1),
            builder.CreateZExt(selfLength, builder.getInt64Ty()));

        builder.CreateMemCpy(
            builder.CreateGEP(llvm::Type::getInt8Ty(context), newData, builder.CreateZExt(selfLength, builder.getInt64Ty())),
            llvm::MaybeAlign(1),
            builder.CreateLoad(getPtr(context), builder.CreateStructGEP(types["String"], other, 1)),
            llvm::MaybeAlign(1), builder.CreateZExt(builder.CreateAdd(otherLength, builder.getInt32(1)), builder.getInt64Ty()));
        builder.CreateStore(newData, builder.CreateStructGEP(types["String"], self, 1));
        builder.CreateStore(newLength, builder.CreateStructGEP(types["String"], self, 2));
        builder.CreateStore(newCapacity, builder.CreateStructGEP(types["String"], self, 3));
        builder.CreateBr(appendEnd);

        builder.SetInsertPoint(appendEnd);
        builder.CreateRet(self);
    }

    {
        codegen::Function* function = new codegen::Function("String.+=char", "String");
        functions["String.+=char"] = function;
        function->addArgument("self", "String");
        function->addArgument("character", "char");

        llvm::FunctionType* funcType = llvm::FunctionType::get(getPtr(context), {getPtr(context), llvm::Type::getInt8Ty(context)}, false);
        llvm::Function* func = llvm::Function::Create(funcType, llvm::Function::ExternalLinkage, "String.+=char", module);
        func->getArg(0)->setName("self");
        func->getArg(1)->setName("character");

        llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", func);
        llvm::IRBuilder<> builder(entry);

        llvm::Value* selfSlot = builder.CreateAlloca(getPtr(context), nullptr, "selfSlot");
        builder.CreateStore(func->getArg(0), selfSlot);
        llvm::BasicBlock* ifNull = llvm::BasicBlock::Create(context, "ifNull", func);
        llvm::BasicBlock* ifNotNull = llvm::BasicBlock::Create(context, "ifNotNull", func);
        builder.CreateCondBr(builder.CreateIsNull(func->getArg(0)), ifNull, ifNotNull);

        builder.SetInsertPoint(ifNull);
        builder.CreateStore(createStringInstance(builder, module, types["String"], createEmptyStringData(builder, module), builder.getInt32(0), builder.getInt32(1)), selfSlot);
        builder.CreateBr(ifNotNull);

        builder.SetInsertPoint(ifNotNull);
        llvm::Value* self = builder.CreateLoad(getPtr(context), selfSlot);
        llvm::Value* selfLength = builder.CreateLoad(builder.getInt32Ty(), builder.CreateStructGEP(types["String"], self, 2));
        llvm::Value* newLength = builder.CreateAdd(selfLength, builder.getInt32(1));

        llvm::Value* needed = builder.CreateAdd(newLength, builder.getInt32(1));
        llvm::Value* capacity = builder.CreateLoad(builder.getInt32Ty(), builder.CreateStructGEP(types["String"], self, 3));

        llvm::BasicBlock* appendInPlace = llvm::BasicBlock::Create(context, "appendInPlace", func);
        llvm::BasicBlock* appendGrow = llvm::BasicBlock::Create(context, "appendGrow", func);
        llvm::BasicBlock* appendEnd = llvm::BasicBlock::Create(context, "appendEnd", func);
        builder.CreateCondBr(builder.CreateICmpUGE(capacity, needed), appendInPlace, appendGrow);

        builder.SetInsertPoint(appendInPlace);
        llvm::Value* dataInPlace = builder.CreateLoad(getPtr(context), builder.CreateStructGEP(types["String"], self, 1));
        builder.CreateStore(func->getArg(1),
            builder.CreateGEP(llvm::Type::getInt8Ty(context), dataInPlace, builder.CreateZExt(selfLength, builder.getInt64Ty())));
        builder.CreateStore(builder.getInt8(0),
            builder.CreateGEP(llvm::Type::getInt8Ty(context), dataInPlace, builder.CreateZExt(newLength, builder.getInt64Ty())));
        builder.CreateStore(newLength, builder.CreateStructGEP(types["String"], self, 2));
        builder.CreateBr(appendEnd);

        builder.SetInsertPoint(appendGrow);
        llvm::Value* newCapacity = grownCapacity(builder, needed);
        llvm::Value* dataGrow = builder.CreateLoad(getPtr(context), builder.CreateStructGEP(types["String"], self, 1));
        llvm::Value* newData = createStringData(builder, module, builder.CreateZExt(newCapacity, builder.getInt64Ty()));
        builder.CreateMemCpy(newData, llvm::MaybeAlign(1), dataGrow, llvm::MaybeAlign(1),
            builder.CreateZExt(selfLength, builder.getInt64Ty()));
        builder.CreateStore(func->getArg(1),
            builder.CreateGEP(llvm::Type::getInt8Ty(context), newData, builder.CreateZExt(selfLength, builder.getInt64Ty())));
        builder.CreateStore(builder.getInt8(0),
            builder.CreateGEP(llvm::Type::getInt8Ty(context), newData, builder.CreateZExt(newLength, builder.getInt64Ty())));
        builder.CreateStore(newData, builder.CreateStructGEP(types["String"], self, 1));
        builder.CreateStore(newLength, builder.CreateStructGEP(types["String"], self, 2));
        builder.CreateStore(newCapacity, builder.CreateStructGEP(types["String"], self, 3));
        builder.CreateBr(appendEnd);

        builder.SetInsertPoint(appendEnd);
        builder.CreateRet(self);
    }

    {
        codegen::Function* function = new codegen::Function("String.+String", "String");
        functions["String.+String"] = function;
        function->addArgument("self", "String");
        function->addArgument("other", "String");

        llvm::FunctionType* funcType = llvm::FunctionType::get(getPtr(context), {getPtr(context), getPtr(context)}, false);
        llvm::Function* func = llvm::Function::Create(funcType, llvm::Function::ExternalLinkage, "String.+String", module);
        func->getArg(0)->setName("self");
        func->getArg(1)->setName("other");

        llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", func);
        llvm::IRBuilder<> builder(entry);

        llvm::Value* self = normalizeString(builder, module, types["String"], func->getArg(0));
        llvm::Value* other = normalizeString(builder, module, types["String"], func->getArg(1));
        llvm::Value* selfLength = builder.CreateLoad(builder.getInt32Ty(), builder.CreateStructGEP(types["String"], self, 2));
        llvm::Value* otherLength = builder.CreateLoad(builder.getInt32Ty(), builder.CreateStructGEP(types["String"], other, 2));
        llvm::Value* newLength = builder.CreateAdd(selfLength, otherLength);
        llvm::Value* newData = createStringData(builder, module, builder.CreateZExt(builder.CreateAdd(newLength, builder.getInt32(1)), builder.getInt64Ty()));
        builder.CreateMemCpy(newData, llvm::MaybeAlign(1),
            builder.CreateLoad(getPtr(context), builder.CreateStructGEP(types["String"], self, 1)),
            llvm::MaybeAlign(1), builder.CreateZExt(selfLength, builder.getInt64Ty()));
        builder.CreateMemCpy(
            builder.CreateGEP(llvm::Type::getInt8Ty(context), newData, builder.CreateZExt(selfLength, builder.getInt64Ty())),
            llvm::MaybeAlign(1),
            builder.CreateLoad(getPtr(context), builder.CreateStructGEP(types["String"], other, 1)),
            llvm::MaybeAlign(1), builder.CreateZExt(builder.CreateAdd(otherLength, builder.getInt32(1)), builder.getInt64Ty()));
        builder.CreateRet(createStringInstance(builder, module, types["String"], newData, newLength,
            builder.CreateAdd(newLength, builder.getInt32(1))));
    }

    {
        const std::vector<std::pair<std::string, bool>> equalityOps = {{"==String", true}, {"!=String", false}};
        for (const auto& [suffix, equal] : equalityOps) {
            std::string funcName = "String." + suffix;
            codegen::Function* function = new codegen::Function(funcName, "bool");
            functions[funcName] = function;
            function->addArgument("self", "String");
            function->addArgument("other", "String");

            llvm::FunctionType* funcType = llvm::FunctionType::get(llvm::Type::getInt1Ty(context), {getPtr(context), getPtr(context)}, false);
            llvm::Function* func = llvm::Function::Create(funcType, llvm::Function::ExternalLinkage, funcName, module);
            func->getArg(0)->setName("self");
            func->getArg(1)->setName("other");

            llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", func);
            llvm::IRBuilder<> builder(entry);

            llvm::Value* comparison = builder.CreateCall(
                module->getFunction("String.__compare__"), {func->getArg(0), func->getArg(1)});
            builder.CreateRet(equal? builder.CreateICmpEQ(comparison, builder.getInt32(0)) : builder.CreateICmpNE(comparison, builder.getInt32(0)));
        }
    }

    {
        struct RelationalOperator { const char* symbol; llvm::CmpInst::Predicate predicate; };
        const std::vector<RelationalOperator> relationalOps = {
            {"<", llvm::CmpInst::ICMP_SLT},
            {"<=", llvm::CmpInst::ICMP_SLE},
            {">", llvm::CmpInst::ICMP_SGT},
            {">=", llvm::CmpInst::ICMP_SGE}
        };
        for (const auto& relationalOp : relationalOps) {
            std::string funcName = std::string("String.") + relationalOp.symbol + "String";
            codegen::Function* function = new codegen::Function(funcName, "bool");
            functions[funcName] = function;
            function->addArgument("self", "String");
            function->addArgument("other", "String");
            function->addArgument("flag", "int");

            llvm::FunctionType* funcType = llvm::FunctionType::get(
                llvm::Type::getInt1Ty(context), {getPtr(context), getPtr(context), llvm::Type::getInt32Ty(context)}, false);
            llvm::Function* func = llvm::Function::Create(funcType, llvm::Function::ExternalLinkage, funcName, module);
            func->getArg(0)->setName("self");
            func->getArg(1)->setName("other");
            func->getArg(2)->setName("flag");

            llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", func);
            llvm::IRBuilder<> builder(entry);

            llvm::Value* comparison = builder.CreateCall(
                module->getFunction("String.__compare__"), {func->getArg(0), func->getArg(1)});
            llvm::Value* ordered = builder.CreateSelect(
                builder.CreateICmpNE(func->getArg(2), builder.getInt32(0)),
                builder.CreateNeg(comparison), comparison);
            builder.CreateRet(builder.CreateICmp(relationalOp.predicate, ordered, builder.getInt32(0)));
        }
    }

    {
        codegen::Function* function = new codegen::Function("String.fromCString", "String");
        functions["String.fromCString"] = function;
        function->addArgument("address", "long");

        llvm::FunctionType* funcType = llvm::FunctionType::get(getPtr(context), {llvm::Type::getInt64Ty(context)}, false);
        llvm::Function* func = llvm::Function::Create(funcType, llvm::Function::ExternalLinkage, "String.fromCString", module);
        func->getArg(0)->setName("address");

        llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", func);
        llvm::IRBuilder<> builder(entry);

        llvm::Value* cstr = builder.CreateIntToPtr(func->getArg(0), getPtr(context));
        llvm::BasicBlock* ifNull = llvm::BasicBlock::Create(context, "ifNull", func);
        llvm::BasicBlock* ifNotNull = llvm::BasicBlock::Create(context, "ifNotNull", func);
        builder.CreateCondBr(builder.CreateIsNull(cstr), ifNull, ifNotNull);

        builder.SetInsertPoint(ifNull);
        builder.CreateRet(createStringInstance(builder, module, types["String"],
            createEmptyStringData(builder, module), builder.getInt32(0), builder.getInt32(1)));

        builder.SetInsertPoint(ifNotNull);
        llvm::FunctionType* strlenType = llvm::FunctionType::get(builder.getInt64Ty(), {getPtr(context)}, false);
        llvm::Function* strlenFn = llvm::cast<llvm::Function>(module->getOrInsertFunction("strlen", strlenType).getCallee());
        llvm::Value* length = builder.CreateCall(strlenFn, {cstr});
        llvm::Value* size = builder.CreateAdd(length, builder.getInt64(1));
        llvm::Value* data = createStringData(builder, module, size);
        builder.CreateMemCpy(data, llvm::MaybeAlign(1), cstr, llvm::MaybeAlign(1), size);
        builder.CreateRet(createStringInstance(builder, module, types["String"], data,
            builder.CreateTrunc(length, builder.getInt32Ty()), builder.CreateTrunc(size, builder.getInt32Ty())));
    }

    {
        codegen::Function* function = new codegen::Function("String.__del__", "void");
        functions["String.__del__"] = function;
        function->addArgument("self", "String");

        llvm::FunctionType* funcType = llvm::FunctionType::get(llvm::Type::getVoidTy(context), {getPtr(context)}, false);
        llvm::Function* func = llvm::Function::Create(funcType, llvm::Function::ExternalLinkage, "String.__del__", module);
        func->getArg(0)->setName("self");

        llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", func);
        llvm::IRBuilder<> builder(entry);

        builder.CreateRetVoid();
    }
}

void defineStringClass(llvm::Module* module, llvm::LLVMContext &context,
                       std::unordered_map<std::string, std::vector<codegen::ClassMem*>>& classMemMap,
                       std::unordered_map<std::string, codegen::Function*>& functions,
                       std::unordered_map<std::string, llvm::Type*>& types,
                       std::unordered_map<std::string, std::vector<std::string>>& inhers) {
    std::vector<llvm::Type*> elements;
    elements.push_back(llvm::Type::getInt64Ty(context));
    elements.push_back(getPtr(context));
    elements.push_back(llvm::Type::getInt32Ty(context));

    elements.push_back(llvm::Type::getInt32Ty(context));

    types["String"] = llvm::StructType::create(context, elements, "String");
    inhers["String"] = {};
    classMemMap["String"] = std::vector<codegen::ClassMem*>();

    codegen::ClassMem* strLengthFun = new codegen::ClassMem(codegen::FUNCTION, codegen::PUBLIC, "length", "int");
    classMemMap["String"].push_back(strLengthFun);

    codegen::ClassMem* strSizeFun = new codegen::ClassMem(codegen::FUNCTION, codegen::PUBLIC, "size", "int");
    classMemMap["String"].push_back(strSizeFun);

    codegen::ClassMem* strIndexFun = new codegen::ClassMem(codegen::FUNCTION, codegen::PUBLIC, "[int", "char");
    classMemMap["String"].push_back(strIndexFun);

    codegen::ClassMem* strAssignFun = new codegen::ClassMem(codegen::FUNCTION, codegen::PUBLIC, "=String", "String");
    classMemMap["String"].push_back(strAssignFun);

    codegen::ClassMem* strAppendFun = new codegen::ClassMem(codegen::FUNCTION, codegen::PUBLIC, "+=String", "String");
    classMemMap["String"].push_back(strAppendFun);

    codegen::ClassMem* strAppendCharFun = new codegen::ClassMem(codegen::FUNCTION, codegen::PUBLIC, "+=char", "String");
    classMemMap["String"].push_back(strAppendCharFun);

    codegen::ClassMem* strConcatFun = new codegen::ClassMem(codegen::FUNCTION, codegen::PUBLIC, "+String", "String");
    classMemMap["String"].push_back(strConcatFun);

    codegen::ClassMem* strFromCStringFun = new codegen::ClassMem(codegen::FUNCTION, codegen::STATIC_PUBLIC, "fromCString", "String");
    classMemMap["String"].push_back(strFromCStringFun);

    for (const char* symbol : {"==", "!=", "<", "<=", ">", ">="}) {
        classMemMap["String"].push_back(new codegen::ClassMem(codegen::FUNCTION, codegen::PUBLIC, std::string(symbol) + "String", "bool"));
    }

    for (auto* member : classMemMap["String"]) {
        if (member->type == codegen::FUNCTION && member->access == codegen::PUBLIC) member->selfMayBeNull = true;
    }

    defineStringMethods(module, context, functions, types);
}

}
