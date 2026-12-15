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

#include <Cabbagelang/Array.h>

namespace cabbagelang {

void defineArrayMethods(llvm::Module* module, llvm::LLVMContext &context,
                        std::unordered_map<std::string, codegen::Function*>& functions,
                        std::unordered_map<std::string, llvm::Type*> types) {

    auto initTot = [&](llvm::IRBuilder<>& b, llvm::Value* selfPtr, llvm::Type* classType) {
        llvm::GlobalVariable* totVar = module->getGlobalVariable("__tot");
        if (!totVar) {
            totVar = new llvm::GlobalVariable(
                *module, b.getInt64Ty(), false,
                llvm::GlobalValue::ExternalLinkage,
                b.getInt64(0), "__tot"
            );
        }
        llvm::Value* oldTot = b.CreateLoad(b.getInt64Ty(), totVar);
        llvm::Value* newTot = b.CreateAdd(oldTot, b.getInt64(1));
        b.CreateStore(newTot, totVar);
        b.CreateStore(newTot, b.CreateStructGEP(classType, selfPtr, 0));
    };

    {
        codegen::Function* function = new codegen::Function("Array.__init__", "void");
        functions["Array.__init__"] = function;
        function->addArgument("self", "Array");
        function->addArgument("elemSize", "int");

        llvm::FunctionType* funcType = llvm::FunctionType::get(
            llvm::Type::getVoidTy(context),
            {getPtr(context), llvm::Type::getInt32Ty(context)}, false);
        llvm::Function* func = llvm::Function::Create(funcType, llvm::Function::ExternalLinkage,
                                                      "Array.__init__", module);
        func->getArg(0)->setName("self");
        func->getArg(1)->setName("elemSize");

        llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", func);
        llvm::IRBuilder<> builder(entry);

        initTot(builder, func->getArg(0), types["Array"]);

        builder.CreateStore(llvm_nullptr, builder.CreateStructGEP(types["Array"], func->getArg(0), 1));
        builder.CreateStore(llvm::ConstantInt::get(llvm::Type::getInt32Ty(context), 0), builder.CreateStructGEP(types["Array"], func->getArg(0), 2));
        builder.CreateStore(llvm::ConstantInt::get(llvm::Type::getInt32Ty(context), 0), builder.CreateStructGEP(types["Array"], func->getArg(0), 3));
        builder.CreateStore(func->getArg(1), builder.CreateStructGEP(types["Array"], func->getArg(0), 4));
        builder.CreateRetVoid();
    }

    {
        codegen::Function* function = new codegen::Function("Array.__del__", "void");
        functions["Array.__del__"] = function;
        function->addArgument("self", "Array");

        llvm::FunctionType* funcType = llvm::FunctionType::get(
            llvm::Type::getVoidTy(context), {getPtr(context)}, false);
        llvm::Function* func = llvm::Function::Create(funcType, llvm::Function::ExternalLinkage,
                                                      "Array.__del__", module);
        func->getArg(0)->setName("self");

        llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", func);
        llvm::IRBuilder<> builder(entry);

        builder.CreateRetVoid();
    }

    {
        llvm::FunctionType* funcType = llvm::FunctionType::get(
            llvm::Type::getInt32Ty(context),
            {getPtr(context), llvm::Type::getInt32Ty(context)}, false);
        llvm::Function* func = llvm::Function::Create(funcType, llvm::Function::InternalLinkage,
                                                      "Array.resize", module);
        func->getArg(0)->setName("self");
        func->getArg(1)->setName("newCapacity");

        llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", func);
        llvm::IRBuilder<> builder(entry);

        llvm::Value* newCap = func->getArg(1);
        llvm::Value* isZero = builder.CreateICmpEQ(newCap, llvm::ConstantInt::get(llvm::Type::getInt32Ty(context), 0));
        llvm::BasicBlock* ifZero = llvm::BasicBlock::Create(context, "ifZero", func);
        llvm::BasicBlock* elseBlock = llvm::BasicBlock::Create(context, "else", func);
        builder.CreateCondBr(isZero, ifZero, elseBlock);

        builder.SetInsertPoint(ifZero);

        builder.CreateStore(llvm_nullptr, builder.CreateStructGEP(types["Array"], func->getArg(0), 1));
        builder.CreateStore(llvm::ConstantInt::get(llvm::Type::getInt32Ty(context), 0), builder.CreateStructGEP(types["Array"], func->getArg(0), 3));
        builder.CreateRet(llvm::ConstantInt::get(llvm::Type::getInt32Ty(context), 0));

        builder.SetInsertPoint(elseBlock);
        llvm::Value* elemSize = builder.CreateLoad(llvm::Type::getInt32Ty(context), builder.CreateStructGEP(types["Array"], func->getArg(0), 4));

        llvm::Value* allocSize = builder.CreateMul(builder.CreateSExt(newCap, builder.getInt64Ty()),
                                                   builder.CreateSExt(elemSize, builder.getInt64Ty()));

        llvm::Value* oldData = builder.CreateLoad(getPtr(context), builder.CreateStructGEP(types["Array"], func->getArg(0), 1));

        llvm::FunctionType* gcNewRawTy = llvm::FunctionType::get(getPtr(context), {builder.getInt64Ty()}, false);
        llvm::Function* gcNewRawFn = module->getFunction("__cabbagelang_gc_new_raw");
        if (!gcNewRawFn) {
            gcNewRawFn = llvm::Function::Create(gcNewRawTy, llvm::Function::ExternalLinkage, "__cabbagelang_gc_new_raw", module);
        }
        llvm::Value* newData = builder.CreateCall(gcNewRawFn, {allocSize});

        llvm::Value* oldCap = builder.CreateLoad(llvm::Type::getInt32Ty(context), builder.CreateStructGEP(types["Array"], func->getArg(0), 3));
        llvm::Value* copyElems = builder.CreateSelect(builder.CreateICmpULT(oldCap, newCap), oldCap, newCap);
        llvm::Value* copySize = builder.CreateMul(builder.CreateSExt(copyElems, builder.getInt64Ty()),
                                                  builder.CreateSExt(elemSize, builder.getInt64Ty()));
        llvm::Value* isCopyNeeded = builder.CreateICmpUGT(copySize, builder.getInt64(0));

        llvm::BasicBlock* copyBB = llvm::BasicBlock::Create(context, "copy", func);
        llvm::BasicBlock* afterCopyBB = llvm::BasicBlock::Create(context, "afterCopy", func);
        builder.CreateCondBr(isCopyNeeded, copyBB, afterCopyBB);

        builder.SetInsertPoint(copyBB);
        builder.CreateMemCpy(newData, llvm::MaybeAlign(1), oldData, llvm::MaybeAlign(1), copySize);
        builder.CreateBr(afterCopyBB);

        builder.SetInsertPoint(afterCopyBB);
        builder.CreateStore(newData, builder.CreateStructGEP(types["Array"], func->getArg(0), 1));
        builder.CreateStore(newCap, builder.CreateStructGEP(types["Array"], func->getArg(0), 3));
        builder.CreateRet(llvm::ConstantInt::get(llvm::Type::getInt32Ty(context), 0));
    }

    {
        codegen::Function* function = new codegen::Function("Array.reserve", "int");
        functions["Array.reserve"] = function;
        function->addArgument("self", "Array");
        function->addArgument("newCap", "int");
        llvm::FunctionType* funcType = llvm::FunctionType::get(llvm::Type::getInt32Ty(context), {getPtr(context), llvm::Type::getInt32Ty(context)}, false);
        llvm::Function* func = llvm::Function::Create(funcType, llvm::Function::ExternalLinkage, "Array.reserve", module);
        func->getArg(0)->setName("self");
        func->getArg(1)->setName("newCap");
        llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", func);
        llvm::IRBuilder<> builder(entry);
        llvm::Value* curCap = builder.CreateLoad(llvm::Type::getInt32Ty(context), builder.CreateStructGEP(types["Array"], func->getArg(0), 3));
        llvm::Value* needResize = builder.CreateICmpULT(curCap, func->getArg(1));
        llvm::BasicBlock* ifResize = llvm::BasicBlock::Create(context, "ifResize", func);
        llvm::BasicBlock* elseNoResize = llvm::BasicBlock::Create(context, "elseNoResize", func);
        builder.CreateCondBr(needResize, ifResize, elseNoResize);
        builder.SetInsertPoint(elseNoResize);
        builder.CreateRet(llvm::ConstantInt::get(llvm::Type::getInt32Ty(context), 0));
        builder.SetInsertPoint(ifResize);
        llvm::Function* resizeFunc = llvm::cast<llvm::Function>(module->getFunction("Array.resize"));
        llvm::Value* ret = builder.CreateCall(resizeFunc, {func->getArg(0), func->getArg(1)});
        builder.CreateRet(ret);
    }

    {
        codegen::Function* function = new codegen::Function("Array.push_back", "int");
        functions["Array.push_back"] = function;
        function->addArgument("self", "Array");
        function->addArgument("element", "Generic");
        llvm::FunctionType* funcType = llvm::FunctionType::get(llvm::Type::getInt32Ty(context), {getPtr(context), getPtr(context)}, false);
        llvm::Function* func = llvm::Function::Create(funcType, llvm::Function::ExternalLinkage, "Array.push_back", module);
        func->getArg(0)->setName("self");
        func->getArg(1)->setName("element");
        llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", func);
        llvm::IRBuilder<> builder(entry);
        llvm::Value* selfIsNull = builder.CreateIsNull(func->getArg(0));
        llvm::BasicBlock* ifNull = llvm::BasicBlock::Create(context, "ifNull", func);
        llvm::BasicBlock* ifNonNull = llvm::BasicBlock::Create(context, "ifNonNull", func);
        builder.CreateCondBr(selfIsNull, ifNull, ifNonNull);
        builder.SetInsertPoint(ifNull);
        builder.CreateRet(llvm::ConstantInt::get(llvm::Type::getInt32Ty(context), -1));
        builder.SetInsertPoint(ifNonNull);
        llvm::Value* sizePtr = builder.CreateStructGEP(types["Array"], func->getArg(0), 2);
        llvm::Value* curSize = builder.CreateLoad(llvm::Type::getInt32Ty(context), sizePtr);
        llvm::Value* curCap = builder.CreateLoad(llvm::Type::getInt32Ty(context), builder.CreateStructGEP(types["Array"], func->getArg(0), 3));
        llvm::Value* needGrow = builder.CreateICmpEQ(curSize, curCap);
        llvm::BasicBlock* ifGrow = llvm::BasicBlock::Create(context, "ifGrow", func);
        llvm::BasicBlock* afterGrow = llvm::BasicBlock::Create(context, "afterGrow", func);
        builder.CreateCondBr(needGrow, ifGrow, afterGrow);
        builder.SetInsertPoint(ifGrow);
        llvm::Value* newCap = builder.CreateSelect(
            builder.CreateICmpEQ(curCap, llvm::ConstantInt::get(llvm::Type::getInt32Ty(context), 0)),
            llvm::ConstantInt::get(llvm::Type::getInt32Ty(context), 1),
            builder.CreateMul(curCap, llvm::ConstantInt::get(llvm::Type::getInt32Ty(context), 2))
        );
        llvm::Function* resizeFunc = llvm::cast<llvm::Function>(module->getFunction("Array.resize"));
        llvm::Value* resizeRet = builder.CreateCall(resizeFunc, {func->getArg(0), newCap});
        llvm::Value* resizeFailed = builder.CreateICmpNE(resizeRet, llvm::ConstantInt::get(llvm::Type::getInt32Ty(context), 0));
        llvm::BasicBlock* ifResizeFail = llvm::BasicBlock::Create(context, "ifResizeFail", func);
        llvm::BasicBlock* ifResizeOk = llvm::BasicBlock::Create(context, "ifResizeOk", func);
        builder.CreateCondBr(resizeFailed, ifResizeFail, ifResizeOk);
        builder.SetInsertPoint(ifResizeFail);
        builder.CreateRet(llvm::ConstantInt::get(llvm::Type::getInt32Ty(context), -1));
        builder.SetInsertPoint(ifResizeOk);
        builder.CreateBr(afterGrow);
        builder.SetInsertPoint(afterGrow);
        llvm::Value* dataPtr = builder.CreateLoad(getPtr(context), builder.CreateStructGEP(types["Array"], func->getArg(0), 1));
        llvm::Value* elemSize = builder.CreateLoad(llvm::Type::getInt32Ty(context), builder.CreateStructGEP(types["Array"], func->getArg(0), 4));

        llvm::Value* offset = builder.CreateMul(builder.CreateSExt(curSize, builder.getInt64Ty()),
                                                builder.CreateSExt(elemSize, builder.getInt64Ty()));
        llvm::Value* dest = builder.CreateGEP(llvm::Type::getInt8Ty(context), dataPtr, offset);
        builder.CreateMemCpy(dest, llvm::MaybeAlign(1), func->getArg(1), llvm::MaybeAlign(1), elemSize);
        llvm::Value* newSize = builder.CreateAdd(curSize, llvm::ConstantInt::get(llvm::Type::getInt32Ty(context), 1));
        builder.CreateStore(newSize, sizePtr);
        builder.CreateRet(llvm::ConstantInt::get(llvm::Type::getInt32Ty(context), 0));
    }

    {
        codegen::Function* function = new codegen::Function("Array.pop_back", "void");
        functions["Array.pop_back"] = function;
        function->addArgument("self", "Array");
        llvm::FunctionType* funcType = llvm::FunctionType::get(llvm::Type::getVoidTy(context), {getPtr(context)}, false);
        llvm::Function* func = llvm::Function::Create(funcType, llvm::Function::ExternalLinkage, "Array.pop_back", module);
        func->getArg(0)->setName("self");
        llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", func);
        llvm::IRBuilder<> builder(entry);
        llvm::Value* isNull = builder.CreateIsNull(func->getArg(0));
        llvm::BasicBlock* ifNull = llvm::BasicBlock::Create(context, "ifNull", func);
        llvm::BasicBlock* ifNonNull = llvm::BasicBlock::Create(context, "ifNonNull", func);
        builder.CreateCondBr(isNull, ifNull, ifNonNull);
        builder.SetInsertPoint(ifNull);
        builder.CreateRetVoid();
        builder.SetInsertPoint(ifNonNull);
        llvm::Value* sizePtr = builder.CreateStructGEP(types["Array"], func->getArg(0), 2);
        llvm::Value* curSize = builder.CreateLoad(llvm::Type::getInt32Ty(context), sizePtr);
        llvm::Value* hasElements = builder.CreateICmpUGT(curSize, llvm::ConstantInt::get(llvm::Type::getInt32Ty(context), 0));
        llvm::BasicBlock* ifPop = llvm::BasicBlock::Create(context, "ifPop", func);
        llvm::BasicBlock* afterPop = llvm::BasicBlock::Create(context, "afterPop", func);
        builder.CreateCondBr(hasElements, ifPop, afterPop);
        builder.SetInsertPoint(ifPop);
        llvm::Value* newSize = builder.CreateSub(curSize, llvm::ConstantInt::get(llvm::Type::getInt32Ty(context), 1));
        builder.CreateStore(newSize, sizePtr);
        builder.CreateBr(afterPop);
        builder.SetInsertPoint(afterPop);
        builder.CreateRetVoid();
    }

    {
        codegen::Function* function = new codegen::Function("Array.at", "Generic");
        functions["Array.at"] = function;
        function->addArgument("self", "Array");
        function->addArgument("index", "int");
        llvm::FunctionType* funcType = llvm::FunctionType::get(getPtr(context), {getPtr(context), llvm::Type::getInt32Ty(context)}, false);
        llvm::Function* func = llvm::Function::Create(funcType, llvm::Function::ExternalLinkage, "Array.at", module);
        func->getArg(0)->setName("self");
        func->getArg(1)->setName("index");
        llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", func);
        llvm::IRBuilder<> builder(entry);
        llvm::Value* isNull = builder.CreateIsNull(func->getArg(0));
        llvm::BasicBlock* ifNull = llvm::BasicBlock::Create(context, "ifNull", func);
        llvm::BasicBlock* ifNonNull = llvm::BasicBlock::Create(context, "ifNonNull", func);
        builder.CreateCondBr(isNull, ifNull, ifNonNull);
        builder.SetInsertPoint(ifNull);
        builder.CreateRet(llvm_nullptr);
        builder.SetInsertPoint(ifNonNull);
        llvm::Value* curSize = builder.CreateLoad(llvm::Type::getInt32Ty(context), builder.CreateStructGEP(types["Array"], func->getArg(0), 2));
        llvm::Value* indexValid = builder.CreateICmpULT(func->getArg(1), curSize);
        llvm::BasicBlock* ifValid = llvm::BasicBlock::Create(context, "ifValid", func);
        llvm::BasicBlock* ifInvalid = llvm::BasicBlock::Create(context, "ifInvalid", func);
        builder.CreateCondBr(indexValid, ifValid, ifInvalid);
        builder.SetInsertPoint(ifInvalid);
        llvm::FunctionCallee rangeRaise = module->getOrInsertFunction(
            "__cabbagelang_raise_array_range", llvm::FunctionType::get(builder.getVoidTy(), false));
        builder.CreateCall(rangeRaise, {});
        builder.CreateUnreachable();
        builder.SetInsertPoint(ifValid);
        llvm::Value* dataPtr = builder.CreateLoad(getPtr(context), builder.CreateStructGEP(types["Array"], func->getArg(0), 1));
        llvm::Value* elemSize = builder.CreateLoad(llvm::Type::getInt32Ty(context), builder.CreateStructGEP(types["Array"], func->getArg(0), 4));

        llvm::Value* offset = builder.CreateMul(builder.CreateSExt(func->getArg(1), builder.getInt64Ty()),
                                                builder.CreateSExt(elemSize, builder.getInt64Ty()));
        llvm::Value* elemPtr = builder.CreateGEP(llvm::Type::getInt8Ty(context), dataPtr, offset);
        builder.CreateRet(elemPtr);
    }

    {
        codegen::Function* function = new codegen::Function("Array.[int", "Generic");
        functions["Array.[int"] = function;
        function->addArgument("self", "Array");
        function->addArgument("index", "int");

        llvm::FunctionType* funcType = llvm::FunctionType::get(getPtr(context), {getPtr(context), llvm::Type::getInt32Ty(context)}, false);
        llvm::Function* func = llvm::Function::Create(funcType, llvm::Function::ExternalLinkage, "Array.[int", module);
        func->getArg(0)->setName("self");
        func->getArg(1)->setName("index");

        llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", func);
        llvm::IRBuilder<> builder(entry);

        llvm::BasicBlock* ifNull = llvm::BasicBlock::Create(context, "ifNull", func);
        llvm::BasicBlock* ifNonNull = llvm::BasicBlock::Create(context, "ifNonNull", func);
        builder.CreateCondBr(builder.CreateIsNull(func->getArg(0)), ifNull, ifNonNull);

        builder.SetInsertPoint(ifNull);
        builder.CreateRet(llvm_nullptr);

        builder.SetInsertPoint(ifNonNull);
        llvm::Value* curSize = builder.CreateLoad(llvm::Type::getInt32Ty(context), builder.CreateStructGEP(types["Array"], func->getArg(0), 2));
        llvm::BasicBlock* ifValid = llvm::BasicBlock::Create(context, "ifValid", func);
        llvm::BasicBlock* ifInvalid = llvm::BasicBlock::Create(context, "ifInvalid", func);
        builder.CreateCondBr(builder.CreateICmpULT(func->getArg(1), curSize), ifValid, ifInvalid);

        builder.SetInsertPoint(ifInvalid);
        builder.CreateRet(llvm_nullptr);

        builder.SetInsertPoint(ifValid);
        llvm::Value* dataPtr = builder.CreateLoad(getPtr(context), builder.CreateStructGEP(types["Array"], func->getArg(0), 1));
        llvm::Value* elemSize = builder.CreateLoad(llvm::Type::getInt32Ty(context), builder.CreateStructGEP(types["Array"], func->getArg(0), 4));
        llvm::Value* offset = builder.CreateMul(builder.CreateSExt(func->getArg(1), builder.getInt64Ty()),
                                                builder.CreateSExt(elemSize, builder.getInt64Ty()));
        builder.CreateRet(builder.CreateGEP(llvm::Type::getInt8Ty(context), dataPtr, offset));
    }

    {
        llvm::FunctionType* funcType = llvm::FunctionType::get(
            llvm::Type::getInt32Ty(context),
            {getPtr(context), llvm::Type::getInt32Ty(context), getPtr(context)}, false);
        llvm::Function* func = llvm::Function::Create(funcType, llvm::Function::InternalLinkage, "Array.store", module);
        func->getArg(0)->setName("self");
        func->getArg(1)->setName("index");
        func->getArg(2)->setName("element");

        llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", func);
        llvm::IRBuilder<> builder(entry);

        llvm::BasicBlock* ifNull = llvm::BasicBlock::Create(context, "ifNull", func);
        llvm::BasicBlock* ifNonNull = llvm::BasicBlock::Create(context, "ifNonNull", func);
        builder.CreateCondBr(builder.CreateIsNull(func->getArg(0)), ifNull, ifNonNull);

        builder.SetInsertPoint(ifNull);
        builder.CreateRet(llvm::ConstantInt::get(llvm::Type::getInt32Ty(context), -1));

        builder.SetInsertPoint(ifNonNull);
        llvm::Value* curSize = builder.CreateLoad(llvm::Type::getInt32Ty(context), builder.CreateStructGEP(types["Array"], func->getArg(0), 2));
        llvm::BasicBlock* ifValid = llvm::BasicBlock::Create(context, "ifValid", func);
        llvm::BasicBlock* ifInvalid = llvm::BasicBlock::Create(context, "ifInvalid", func);
        builder.CreateCondBr(builder.CreateICmpULT(func->getArg(1), curSize), ifValid, ifInvalid);

        builder.SetInsertPoint(ifInvalid);
        builder.CreateRet(llvm::ConstantInt::get(llvm::Type::getInt32Ty(context), -1));

        builder.SetInsertPoint(ifValid);
        llvm::Value* dataPtr = builder.CreateLoad(getPtr(context), builder.CreateStructGEP(types["Array"], func->getArg(0), 1));
        llvm::Value* elemSize = builder.CreateLoad(llvm::Type::getInt32Ty(context), builder.CreateStructGEP(types["Array"], func->getArg(0), 4));
        llvm::Value* offset = builder.CreateMul(builder.CreateSExt(func->getArg(1), builder.getInt64Ty()),
                                                builder.CreateSExt(elemSize, builder.getInt64Ty()));
        llvm::Value* dest = builder.CreateGEP(llvm::Type::getInt8Ty(context), dataPtr, offset);
        builder.CreateMemCpy(dest, llvm::MaybeAlign(1), func->getArg(2), llvm::MaybeAlign(1), elemSize);
        builder.CreateRet(llvm::ConstantInt::get(llvm::Type::getInt32Ty(context), 0));
    }

    {
        codegen::Function* function = new codegen::Function("Array.=Array", "Array");
        functions["Array.=Array"] = function;
        function->addArgument("self", "Array");
        function->addArgument("other", "Array");

        llvm::FunctionType* funcType = llvm::FunctionType::get(getPtr(context), {getPtr(context), getPtr(context)}, false);
        llvm::Function* func = llvm::Function::Create(funcType, llvm::Function::ExternalLinkage, "Array.=Array", module);
        func->getArg(0)->setName("self");
        func->getArg(1)->setName("other");

        llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", func);
        llvm::IRBuilder<> builder(entry);

        llvm::FunctionType* gcNewRawTy = llvm::FunctionType::get(getPtr(context), {builder.getInt64Ty()}, false);
        llvm::Function* gcNewRawFn = module->getFunction("__cabbagelang_gc_new_raw");
        if (!gcNewRawFn) {
            gcNewRawFn = llvm::Function::Create(gcNewRawTy, llvm::Function::ExternalLinkage, "__cabbagelang_gc_new_raw", module);
        }

        llvm::Value* selfSlot = builder.CreateAlloca(getPtr(context), nullptr, "selfSlot");
        builder.CreateStore(func->getArg(0), selfSlot);

        llvm::BasicBlock* ifNullSelf = llvm::BasicBlock::Create(context, "ifNullSelf", func);
        llvm::BasicBlock* ifNonNullSelf = llvm::BasicBlock::Create(context, "ifNonNullSelf", func);
        builder.CreateCondBr(builder.CreateIsNull(func->getArg(0)), ifNullSelf, ifNonNullSelf);

        builder.SetInsertPoint(ifNullSelf);
        llvm::Value* fresh = builder.CreateCall(gcNewRawFn, {builder.getInt64(module->getDataLayout().getTypeAllocSize(types["Array"]))});
        initTot(builder, fresh, types["Array"]);
        builder.CreateStore(llvm_nullptr, builder.CreateStructGEP(types["Array"], fresh, 1));
        builder.CreateStore(builder.getInt32(0), builder.CreateStructGEP(types["Array"], fresh, 2));
        builder.CreateStore(builder.getInt32(0), builder.CreateStructGEP(types["Array"], fresh, 3));

        builder.CreateStore(builder.getInt32(8), builder.CreateStructGEP(types["Array"], fresh, 4));
        builder.CreateStore(fresh, selfSlot);
        builder.CreateBr(ifNonNullSelf);

        builder.SetInsertPoint(ifNonNullSelf);
        llvm::Value* self = builder.CreateLoad(getPtr(context), selfSlot);

        llvm::BasicBlock* ifNullOther = llvm::BasicBlock::Create(context, "ifNullOther", func);
        llvm::BasicBlock* ifNonNullOther = llvm::BasicBlock::Create(context, "ifNonNullOther", func);
        builder.CreateCondBr(builder.CreateIsNull(func->getArg(1)), ifNullOther, ifNonNullOther);

        builder.SetInsertPoint(ifNullOther);
        builder.CreateStore(llvm_nullptr, builder.CreateStructGEP(types["Array"], self, 1));
        builder.CreateStore(builder.getInt32(0), builder.CreateStructGEP(types["Array"], self, 2));
        builder.CreateStore(builder.getInt32(0), builder.CreateStructGEP(types["Array"], self, 3));
        builder.CreateRet(self);

        builder.SetInsertPoint(ifNonNullOther);
        llvm::Value* otherSize = builder.CreateLoad(llvm::Type::getInt32Ty(context), builder.CreateStructGEP(types["Array"], func->getArg(1), 2));
        llvm::Value* otherElemSize = builder.CreateLoad(llvm::Type::getInt32Ty(context), builder.CreateStructGEP(types["Array"], func->getArg(1), 4));
        llvm::Value* otherData = builder.CreateLoad(getPtr(context), builder.CreateStructGEP(types["Array"], func->getArg(1), 1));

        llvm::Value* copySize = builder.CreateMul(builder.CreateSExt(otherSize, builder.getInt64Ty()),
                                                  builder.CreateSExt(otherElemSize, builder.getInt64Ty()));

        llvm::Value* allocSize = builder.CreateSelect(builder.CreateICmpEQ(copySize, builder.getInt64(0)), builder.getInt64(1), copySize);
        llvm::Value* newData = builder.CreateCall(gcNewRawFn, {allocSize});
        builder.CreateMemCpy(newData, llvm::MaybeAlign(1), otherData, llvm::MaybeAlign(1), copySize);
        builder.CreateStore(newData, builder.CreateStructGEP(types["Array"], self, 1));
        builder.CreateStore(otherSize, builder.CreateStructGEP(types["Array"], self, 2));
        builder.CreateStore(otherSize, builder.CreateStructGEP(types["Array"], self, 3));
        builder.CreateStore(otherElemSize, builder.CreateStructGEP(types["Array"], self, 4));
        builder.CreateRet(self);
    }

    {

        codegen::Function* f_size = new codegen::Function("Array.size", "int");
        functions["Array.size"] = f_size;
        f_size->addArgument("self", "Array");
        llvm::FunctionType* ft_size = llvm::FunctionType::get(llvm::Type::getInt32Ty(context), {getPtr(context)}, false);
        llvm::Function* fn_size = llvm::Function::Create(ft_size, llvm::Function::ExternalLinkage, "Array.size", module);
        fn_size->getArg(0)->setName("self");
        llvm::BasicBlock* e_size = llvm::BasicBlock::Create(context, "entry", fn_size);
        llvm::IRBuilder<> b_size(e_size);
        llvm::Value* isNull_size = b_size.CreateIsNull(fn_size->getArg(0));
        llvm::BasicBlock* ifN_size = llvm::BasicBlock::Create(context, "ifNull", fn_size);
        llvm::BasicBlock* ifNN_size = llvm::BasicBlock::Create(context, "ifNonNull", fn_size);
        b_size.CreateCondBr(isNull_size, ifN_size, ifNN_size);
        b_size.SetInsertPoint(ifN_size); b_size.CreateRet(llvm::ConstantInt::get(llvm::Type::getInt32Ty(context), 0));
        b_size.SetInsertPoint(ifNN_size); b_size.CreateRet(b_size.CreateLoad(llvm::Type::getInt32Ty(context), b_size.CreateStructGEP(types["Array"], fn_size->getArg(0), 2)));

        codegen::Function* f_cap = new codegen::Function("Array.capacity", "int");
        functions["Array.capacity"] = f_cap;
        f_cap->addArgument("self", "Array");
        llvm::FunctionType* ft_cap = llvm::FunctionType::get(llvm::Type::getInt32Ty(context), {getPtr(context)}, false);
        llvm::Function* fn_cap = llvm::Function::Create(ft_cap, llvm::Function::ExternalLinkage, "Array.capacity", module);
        fn_cap->getArg(0)->setName("self");
        llvm::BasicBlock* e_cap = llvm::BasicBlock::Create(context, "entry", fn_cap);
        llvm::IRBuilder<> b_cap(e_cap);
        llvm::Value* isNull_cap = b_cap.CreateIsNull(fn_cap->getArg(0));
        llvm::BasicBlock* ifN_cap = llvm::BasicBlock::Create(context, "ifNull", fn_cap);
        llvm::BasicBlock* ifNN_cap = llvm::BasicBlock::Create(context, "ifNonNull", fn_cap);
        b_cap.CreateCondBr(isNull_cap, ifN_cap, ifNN_cap);
        b_cap.SetInsertPoint(ifN_cap); b_cap.CreateRet(llvm::ConstantInt::get(llvm::Type::getInt32Ty(context), 0));
        b_cap.SetInsertPoint(ifNN_cap); b_cap.CreateRet(b_cap.CreateLoad(llvm::Type::getInt32Ty(context), b_cap.CreateStructGEP(types["Array"], fn_cap->getArg(0), 3)));

        codegen::Function* f_clear = new codegen::Function("Array.clear", "void");
        functions["Array.clear"] = f_clear;
        f_clear->addArgument("self", "Array");
        llvm::FunctionType* ft_clear = llvm::FunctionType::get(llvm::Type::getVoidTy(context), {getPtr(context)}, false);
        llvm::Function* fn_clear = llvm::Function::Create(ft_clear, llvm::Function::ExternalLinkage, "Array.clear", module);
        fn_clear->getArg(0)->setName("self");
        llvm::BasicBlock* e_clear = llvm::BasicBlock::Create(context, "entry", fn_clear);
        llvm::IRBuilder<> b_clear(e_clear);
        llvm::Value* isNull_clear = b_clear.CreateIsNull(fn_clear->getArg(0));
        llvm::BasicBlock* ifN_clear = llvm::BasicBlock::Create(context, "ifNull", fn_clear);
        llvm::BasicBlock* ifNN_clear = llvm::BasicBlock::Create(context, "ifNonNull", fn_clear);
        b_clear.CreateCondBr(isNull_clear, ifN_clear, ifNN_clear);
        b_clear.SetInsertPoint(ifN_clear); b_clear.CreateRetVoid();
        b_clear.SetInsertPoint(ifNN_clear); b_clear.CreateStore(llvm::ConstantInt::get(llvm::Type::getInt32Ty(context), 0), b_clear.CreateStructGEP(types["Array"], fn_clear->getArg(0), 2)); b_clear.CreateRetVoid();

        codegen::Function* f_shrink = new codegen::Function("Array.shrinkToFit", "int");
        functions["Array.shrinkToFit"] = f_shrink;
        f_shrink->addArgument("self", "Array");
        llvm::FunctionType* ft_shrink = llvm::FunctionType::get(llvm::Type::getInt32Ty(context), {getPtr(context)}, false);
        llvm::Function* fn_shrink = llvm::Function::Create(ft_shrink, llvm::Function::ExternalLinkage, "Array.shrinkToFit", module);
        fn_shrink->getArg(0)->setName("self");
        llvm::BasicBlock* e_shrink = llvm::BasicBlock::Create(context, "entry", fn_shrink);
        llvm::IRBuilder<> b_shrink(e_shrink);
        llvm::Value* isNull_shrink = b_shrink.CreateIsNull(fn_shrink->getArg(0));
        llvm::BasicBlock* ifN_shrink = llvm::BasicBlock::Create(context, "ifNull", fn_shrink);
        llvm::BasicBlock* ifNN_shrink = llvm::BasicBlock::Create(context, "ifNonNull", fn_shrink);
        b_shrink.CreateCondBr(isNull_shrink, ifN_shrink, ifNN_shrink);
        b_shrink.SetInsertPoint(ifN_shrink); b_shrink.CreateRet(llvm::ConstantInt::get(llvm::Type::getInt32Ty(context), -1));
        b_shrink.SetInsertPoint(ifNN_shrink);
        llvm::Value* curSize_shrink = b_shrink.CreateLoad(llvm::Type::getInt32Ty(context), b_shrink.CreateStructGEP(types["Array"], fn_shrink->getArg(0), 2));
        llvm::Value* curCap_shrink = b_shrink.CreateLoad(llvm::Type::getInt32Ty(context), b_shrink.CreateStructGEP(types["Array"], fn_shrink->getArg(0), 3));
        llvm::Value* alreadyFit = b_shrink.CreateICmpEQ(curSize_shrink, curCap_shrink);
        llvm::BasicBlock* ifFit = llvm::BasicBlock::Create(context, "ifFit", fn_shrink);
        llvm::BasicBlock* ifNotFit = llvm::BasicBlock::Create(context, "ifNotFit", fn_shrink);
        b_shrink.CreateCondBr(alreadyFit, ifFit, ifNotFit);
        b_shrink.SetInsertPoint(ifFit); b_shrink.CreateRet(llvm::ConstantInt::get(llvm::Type::getInt32Ty(context), 0));
        b_shrink.SetInsertPoint(ifNotFit);
        llvm::Value* isZeroSize = b_shrink.CreateICmpEQ(curSize_shrink, llvm::ConstantInt::get(llvm::Type::getInt32Ty(context), 0));
        llvm::BasicBlock* ifZero = llvm::BasicBlock::Create(context, "ifZero", fn_shrink);
        llvm::BasicBlock* ifNonZero = llvm::BasicBlock::Create(context, "ifNonZero", fn_shrink);
        b_shrink.CreateCondBr(isZeroSize, ifZero, ifNonZero);
        b_shrink.SetInsertPoint(ifZero);

        b_shrink.CreateStore(llvm_nullptr, b_shrink.CreateStructGEP(types["Array"], fn_shrink->getArg(0), 1));
        b_shrink.CreateStore(llvm::ConstantInt::get(llvm::Type::getInt32Ty(context), 0), b_shrink.CreateStructGEP(types["Array"], fn_shrink->getArg(0), 3));
        b_shrink.CreateRet(llvm::ConstantInt::get(llvm::Type::getInt32Ty(context), 0));
        b_shrink.SetInsertPoint(ifNonZero);
        llvm::Function* resizeFunc = llvm::cast<llvm::Function>(module->getFunction("Array.resize"));
        llvm::Value* ret = b_shrink.CreateCall(resizeFunc, {fn_shrink->getArg(0), curSize_shrink});
        b_shrink.CreateRet(ret);
    }

    {
        codegen::Function* function = new codegen::Function("Array.Array", "Array", true);
        functions["Array.Array"] = function;
        llvm::FunctionType* funcType = llvm::FunctionType::get(getPtr(context), {getPtr(context)}, false);
        llvm::Function* func = llvm::Function::Create(funcType, llvm::Function::ExternalLinkage, "Array.Array", module);

        func->getArg(0)->setName("__args__");
        llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", func);
        llvm::IRBuilder<> builder(entry);
        builder.CreateRet(func->getArg(0));
    }
}

void defineArrayClass(llvm::Module* module, llvm::LLVMContext &context,
                      std::unordered_map<std::string, std::vector<codegen::ClassMem*>>& classMemMap,
                      std::unordered_map<std::string, codegen::Function*>& functions,
                      std::unordered_map<std::string, llvm::Type*>& types,
                      std::unordered_map<std::string, std::vector<std::string>>& inhers) {
    std::vector<llvm::Type*> elements;
    elements.push_back(llvm::Type::getInt64Ty(context));
    elements.push_back(getPtr(context));
    elements.push_back(llvm::Type::getInt32Ty(context));
    elements.push_back(llvm::Type::getInt32Ty(context));
    elements.push_back(llvm::Type::getInt32Ty(context));

    types["Array"] = llvm::StructType::create(context, elements, "Array");
    inhers["Array"] = {};
    classMemMap["Array"] = std::vector<codegen::ClassMem*>();

    classMemMap["Array"].push_back(new codegen::ClassMem(codegen::FUNCTION, codegen::PUBLIC, "__init__", "void"));
    classMemMap["Array"].push_back(new codegen::ClassMem(codegen::FUNCTION, codegen::PUBLIC, "__del__", "void"));
    classMemMap["Array"].push_back(new codegen::ClassMem(codegen::FUNCTION, codegen::PUBLIC, "reserve", "int"));
    classMemMap["Array"].push_back(new codegen::ClassMem(codegen::FUNCTION, codegen::PUBLIC, "push_back", "int"));
    classMemMap["Array"].push_back(new codegen::ClassMem(codegen::FUNCTION, codegen::PUBLIC, "pop_back", "void"));
    classMemMap["Array"].push_back(new codegen::ClassMem(codegen::FUNCTION, codegen::PUBLIC, "at", "Generic"));
    classMemMap["Array"].push_back(new codegen::ClassMem(codegen::FUNCTION, codegen::PUBLIC, "[int", "Generic"));
    classMemMap["Array"].push_back(new codegen::ClassMem(codegen::FUNCTION, codegen::PUBLIC, "=Array", "Array"));
    classMemMap["Array"].push_back(new codegen::ClassMem(codegen::FUNCTION, codegen::PUBLIC, "size", "int"));
    classMemMap["Array"].push_back(new codegen::ClassMem(codegen::FUNCTION, codegen::PUBLIC, "capacity", "int"));
    classMemMap["Array"].push_back(new codegen::ClassMem(codegen::FUNCTION, codegen::PUBLIC, "clear", "void"));
    classMemMap["Array"].push_back(new codegen::ClassMem(codegen::FUNCTION, codegen::PUBLIC, "shrinkToFit", "int"));

    classMemMap["Array"].push_back(new codegen::ClassMem(codegen::FUNCTION, codegen::STATIC_PUBLIC, "Array", "Array"));

    for (auto* member : classMemMap["Array"]) {
        if (member->type == codegen::FUNCTION) member->selfMayBeNull = true;
    }

    defineArrayMethods(module, context, functions, types);
}

}
