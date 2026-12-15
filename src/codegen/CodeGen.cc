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

#include <codegen/CodeGen.h>
#include <codegen/WriteBarrier.h>
#include <Cabbagelang/UnsafeABI.h>
#include <llvm/IR/Intrinsics.h>
#include <llvm/TargetParser/Triple.h>
#include <functional>
#include <map>
#include <set>
#include <cerrno>
#include <cstdlib>
#include <climits>

namespace {

    void branchTo(llvm::IRBuilder<>& builder, llvm::BasicBlock* target) {
        if(!builder.GetInsertBlock()->getTerminator()) builder.CreateBr(target);
    }

    bool parseIntegerLiteral(const std::string& text, long long& value, bool& isLong) {
        size_t i = 0;
        int base = 10;
        isLong = false;
        if(text.size() > 2 && text[0] == '0' && (text[1] == 'x' || text[1] == 'X')) { base = 16; i = 2; }
        else if(text.size() > 2 && text[0] == '0' && (text[1] == 'b' || text[1] == 'B')) { base = 2; i = 2; }
        std::string digits;
        for(; i < text.size(); i++) {
            char c = text[i];
            if(c == 'u' || c == 'U') continue;
            if(c == 'l' || c == 'L') { isLong = true; continue; }
            digits.push_back(c);
        }
        if(digits.empty()) return false;
        errno = 0;
        char* end = nullptr;
        long long parsed = std::strtoll(digits.c_str(), &end, base);
        if(end == digits.c_str() || *end != '\0' || errno == ERANGE) return false;
        value = parsed;
        return true;
    }

    bool parseFloatLiteral(const std::string& text, double& value, bool& isFloat) {
        std::string digits;
        isFloat = false;
        for(char c : text) {
            if(c == 'f' || c == 'F') { isFloat = true; continue; }
            if(c == 'l' || c == 'L') continue;
            digits.push_back(c);
        }
        if(digits.empty()) return false;
        errno = 0;
        char* end = nullptr;
        double parsed = std::strtod(digits.c_str(), &end);
        if(end == digits.c_str() || *end != '\0') return false;
        value = parsed;
        return true;
    }

    llvm::Constant* foldAstConstant(llvm::LLVMContext& context, const parser::aNode& node, std::string& typeName) {
        if(!node) return nullptr;

        if((node->kind == parser::AstKind::AST_POSTFIX_EXPRESSION || node->kind == parser::AstKind::AST_EXPRESSION)
            && node->children.size() == 1)
            return foldAstConstant(context, node->children[0], typeName);
        if(node->kind == parser::AstKind::AST_PRIMARY_EXPRESSION) {
            switch(node->token_kind) {
                case lexer::TokenKind::TOKEN_INT_LITERAL: {
                    long long value = 0; bool isLong = false;
                    if(!parseIntegerLiteral(node->value, value, isLong)) return nullptr;
                    if(value >= INT_MIN && value <= INT_MAX && !isLong) { typeName = "int"; return llvm::ConstantInt::get(llvm::Type::getInt32Ty(context), value, true); }
                    typeName = "long"; return llvm::ConstantInt::get(llvm::Type::getInt64Ty(context), value, true);
                }
                case lexer::TokenKind::TOKEN_FLOAT_LITERAL: {
                    double value = 0; bool isFloat = false;
                    if(!parseFloatLiteral(node->value, value, isFloat)) return nullptr;
                    if(isFloat) { typeName = "float"; return llvm::ConstantFP::get(llvm::Type::getFloatTy(context), value); }
                    typeName = "double"; return llvm::ConstantFP::get(llvm::Type::getDoubleTy(context), value);
                }
                case lexer::TokenKind::TOKEN_CHAR_LITERAL:
                    typeName = "char";
                    return llvm::ConstantInt::get(llvm::Type::getInt8Ty(context), (unsigned char)node->value[1], true);
                case lexer::TokenKind::TOKEN_TRUE:
                    typeName = "bool"; return llvm::ConstantInt::get(llvm::Type::getInt1Ty(context), 1, true);
                case lexer::TokenKind::TOKEN_FALSE:
                    typeName = "bool"; return llvm::ConstantInt::get(llvm::Type::getInt1Ty(context), 0, true);

                case lexer::TokenKind::TOKEN_NULL:
                    typeName = "null";
                    return llvm::ConstantPointerNull::get(llvm::cast<llvm::PointerType>(cabbagelang::getPtr(context)));
                case lexer::TokenKind::TOKEN_LPAREN:
                    return node->children.empty()? nullptr : foldAstConstant(context, node->children[0], typeName);
                default: return nullptr;
            }
        }
        if(node->kind == parser::AstKind::AST_UNARY_EXPRESSION && node->children.size() >= 2) {
            std::string op = node->children[0]->value;
            if(op != "+" && op != "-") return nullptr;
            llvm::Constant* inner = foldAstConstant(context, node->children[1], typeName);
            if(!inner) return nullptr;
            if(typeName == "int" || typeName == "long" || typeName == "char") {
                llvm::APInt value = inner->getUniqueInteger();
                if(op == "-") value = -value;
                llvm::Type* ty = inner->getType();
                if(!ty->isIntegerTy()) return nullptr;
                return llvm::ConstantInt::get(llvm::cast<llvm::IntegerType>(ty), value);
            }
            if(typeName == "float" || typeName == "double") {
                llvm::ConstantFP* fp = llvm::dyn_cast<llvm::ConstantFP>(inner);
                if(!fp) return nullptr;
                double value = fp->getValueAPF().convertToDouble();
                if(op == "-") value = -value;
                return llvm::ConstantFP::get(inner->getType(), value);
            }
            return nullptr;
        }
        if((node->kind == parser::AstKind::AST_ADDITIVE_EXPRESSION || node->kind == parser::AstKind::AST_MULTIPLICATIVE_EXPRESSION)
            && node->children.size() >= 3) {
            std::string leftType, rightType;
            llvm::Constant* left = foldAstConstant(context, node->children[0], leftType);
            llvm::Constant* right = foldAstConstant(context, node->children[2], rightType);
            if(!left || !right) return nullptr;
            std::string op = node->children[1]->value;
            bool isFloatOp = left->getType()->isFloatingPointTy() || right->getType()->isFloatingPointTy();
            if(isFloatOp) {
                double l = left->getType()->isFloatingPointTy()? llvm::cast<llvm::ConstantFP>(left)->getValueAPF().convertToDouble() : (double)left->getUniqueInteger().getSExtValue();
                double r = right->getType()->isFloatingPointTy()? llvm::cast<llvm::ConstantFP>(right)->getValueAPF().convertToDouble() : (double)right->getUniqueInteger().getSExtValue();
                double v = 0;
                if(op == "+") v = l + r;
                else if(op == "-") v = l - r;
                else if(op == "*") v = l * r;
                else if(op == "/") { if(r == 0) return nullptr; v = l / r; }
                else return nullptr;
                typeName = "double";
                return llvm::ConstantFP::get(llvm::Type::getDoubleTy(context), v);
            }
            long long l = left->getUniqueInteger().getSExtValue();
            long long r = right->getUniqueInteger().getSExtValue();
            long long v = 0;
            if(op == "+") v = l + r;
            else if(op == "-") v = l - r;
            else if(op == "*") v = l * r;
            else if(op == "/") { if(r == 0) return nullptr; v = l / r; }
            else if(op == "%") { if(r == 0) return nullptr; v = l % r; }
            else return nullptr;
            typeName = "long";
            return llvm::ConstantInt::get(llvm::Type::getInt64Ty(context), v, true);
        }
        return nullptr;
    }

    llvm::Constant* convertConstant(llvm::Constant* value, llvm::Type* target, const std::string& fromType, const std::string& toType) {
        (void)fromType; (void)toType;
        if(!value || !target) return nullptr;

        if(value->getType()->isPointerTy()) {
            if(!target->isPointerTy()) return nullptr;
            return llvm::ConstantPointerNull::get(llvm::cast<llvm::PointerType>(target));
        }
        if(value->getType() == target) return value;
        if(value->getType()->isIntegerTy() && target->isIntegerTy()) {
            llvm::APInt bits = value->getUniqueInteger();
            unsigned toBits = target->getIntegerBitWidth();
            if(toBits == 1) return llvm::ConstantInt::get(target, bits.getBoolValue()? 1 : 0);
            return llvm::ConstantInt::get(llvm::cast<llvm::IntegerType>(target), bits.sextOrTrunc(toBits));
        }
        if(value->getType()->isIntegerTy() && target->isFloatingPointTy())
            return llvm::ConstantFP::get(target, (double)value->getUniqueInteger().getSExtValue());
        if(value->getType()->isFloatingPointTy() && target->isIntegerTy()) {
            double d = llvm::cast<llvm::ConstantFP>(value)->getValueAPF().convertToDouble();
            if(target->getIntegerBitWidth() == 1) return llvm::ConstantInt::get(target, d != 0.0? 1 : 0);
            return llvm::ConstantInt::get(llvm::cast<llvm::IntegerType>(target), (long long)d);
        }
        if(value->getType()->isFloatingPointTy() && target->isFloatingPointTy())
            return llvm::ConstantFP::get(target, llvm::cast<llvm::ConstantFP>(value)->getValueAPF().convertToDouble());
        return nullptr;
    }

    llvm::Value* allocGcObject(llvm::IRBuilder<>& builder, llvm::Module* module, llvm::Type* type, llvm::Type* ptrTy, const llvm::DataLayout& DL, bool incrementTot = true) {
        llvm::FunctionType* gcNewRawTy = llvm::FunctionType::get(ptrTy, {builder.getInt64Ty()}, false);
        llvm::Function* gcNewRawFn = llvm::cast<llvm::Function>(module->getOrInsertFunction("__cabbagelang_gc_new_raw", gcNewRawTy).getCallee());
        llvm::Value* size = llvm::ConstantInt::get(builder.getInt64Ty(), DL.getTypeAllocSize(type));
        llvm::Value* instance = builder.CreateCall(gcNewRawFn, {size});

        if (incrementTot) {
            llvm::GlobalVariable* totVar = module->getGlobalVariable("__tot");
            if (!totVar) {
                totVar = new llvm::GlobalVariable(*module, builder.getInt64Ty(), false, llvm::GlobalValue::ExternalLinkage, builder.getInt64(0), "__tot");
            }
            llvm::Value* oldTot = builder.CreateLoad(builder.getInt64Ty(), totVar);
            llvm::Value* newTot = builder.CreateAdd(oldTot, llvm::ConstantInt::get(builder.getInt64Ty(), 1));
            builder.CreateStore(newTot, totVar);
        }
        return instance;
    }

    bool isIntegerTypeName(const std::string& type) {
        return type == "int" || type == "long" || type == "short" ||
               type == "char" || type == "byte" || type == "bool";
    }

    bool isNumericTypeName(const std::string& type) {
        return isIntegerTypeName(type) || type == "float" || type == "double";
    }
}

namespace codegen {
bool isLittleEndian() {
    uint16_t value = 0x0001;
    uint8_t* bytePtr = reinterpret_cast<uint8_t*>(&value);
    return bytePtr[0] == 0x01;
}

uint64_t getABIDescriptor(const std::string& type) {
    if (type == "int") return CBG_TYPE_ID_INT;
    if (type == "short") return CBG_TYPE_ID_SHORT;
    if (type == "long") return CBG_TYPE_ID_LONG;
    if (type == "float") return CBG_TYPE_ID_FLOAT;
    if (type == "double") return CBG_TYPE_ID_DOUBLE;
    if (type == "char") return CBG_TYPE_ID_CHAR;
    if (type == "byte") return CBG_TYPE_ID_BYTE;
    if (type == "bool") return CBG_TYPE_ID_BOOL;
    if (type == "void") return CBG_TYPE_ID_VOID;
    if (type == "Generic") return CBG_TYPE_ID_GENERIC;
    return CBG_CTYPE_POINTER;
}

uint64_t getClassTypeId(llvm::Module* module, const std::string& type) {
    if (type == "Generic" || type == "void" || type == "int" || type == "short" || type == "long" ||
        type == "float" || type == "double" || type == "char" || type == "byte" || type == "bool")
        return 0;
    llvm::GlobalVariable* global = module->getGlobalVariable("Types." + type);
    if (!global) return 0;
    auto* value = llvm::dyn_cast<llvm::ConstantInt>(global->getInitializer());
    return value ? value->getZExtValue() : 0;
}

std::string getDataLayoutString() {
    std::string dataLayout;
    if (isLittleEndian()) {
        dataLayout += "e-";
    } else {
        dataLayout += "E-";
    }
    if (utils::bit_size == utils::BIT_32) {
        dataLayout += "p:32:32:32";
    } else if (utils::bit_size == utils::BIT_64) {
        dataLayout += "p:64:64:64";
    }
    dataLayout += "-i64:64:64";
    dataLayout += "-f32:32:32";
    dataLayout += "-f64:64:64";
    dataLayout += "-S128";
    return dataLayout;
}

CodeGen::CodeGen(compiler::Compiler& compiler) : mainCompiler(compiler), builder(context), initBuilder(context), DL(getDataLayoutString()) {
    module = std::make_unique<llvm::Module>("ir", context);
    module->setDataLayout(DL);
    functions = {};
    classes = {};
    types = {
        {"bool", builder.getInt1Ty()},
        {"byte", builder.getInt8Ty()},
        {"char", builder.getInt8Ty()},
        {"short", builder.getInt16Ty()},
        {"int", builder.getInt32Ty()},
        {"long", builder.getInt64Ty()},
        {"float", builder.getFloatTy()},
        {"double", builder.getDoubleTy()},
        {"void", builder.getVoidTy()},
    };
    values = {};
    inhers = {};
    labels = {};
    breakStack = {};
    continueStack = {};
    exceptionHandlerSaves = {};
    exceptionFrames = {};
    breakExceptionDepth = {};
    continueExceptionDepth = {};
    finallyStack = {};
    templateObjects = {};
    cabbagelang::defineBuiltinClasses(module.get(), context, classes, functions, types, inhers);
}

CodeGen::~CodeGen() {
    for(const auto& [name, func] : functions) {
        delete func;
    }
    for(const auto& [name, cls] : classes) {
        for(const auto& mem : cls)
            delete mem;
    }
    module.reset();
}

llvm::Module* CodeGen::generate(const parser::aNode& ast) {
    initMainFunction();
    emit(ast);
    try {
        generateMainFunction();
    } catch (utils::CompilationException& e) {
        compilation_error(errorFile(nullptr), 0, 0, e.getID(), e.getFormat());
    }
    warning_error_summary();

    instrumentHeapWrites(*module);
    return module.get();
}

const char* CodeGen::errorFile(const parser::AstNode* node) {
    if (node && !node->filename.empty()) return node->filename.c_str();
    return mainCompiler.current_filename.c_str();
}

void CodeGen::initMainFunction() {

    llvm::FunctionType* mainFuncType = llvm::FunctionType::get(llvm::Type::getInt32Ty(context), {llvm::Type::getInt32Ty(context), getPtr()}, false);
    mainFunc = llvm::Function::Create(mainFuncType, llvm::Function::ExternalLinkage, "main", module.get());
    mainFunc->getArg(0)->setName("argc");
    mainFunc->getArg(1)->setName("argv");
    llvm::BasicBlock* initBlock = llvm::BasicBlock::Create(context, "init", mainFunc);
    llvm::BasicBlock* handleBlock = llvm::BasicBlock::Create(context, "handle", mainFunc);
    ENTRY_BLOCK_PLACEHOLDER = llvm::BasicBlock::Create(context, "entry", mainFunc);
    llvm::BasicBlock* panicBB = llvm::BasicBlock::Create(context, "panic", mainFunc);
    initBuilder.SetInsertPoint(initBlock);

    llvm::GlobalVariable* systemArgc = new llvm::GlobalVariable(
        *module, llvm::Type::getInt32Ty(context), false, llvm::GlobalValue::ExternalLinkage,
        llvm::ConstantInt::get(llvm::Type::getInt32Ty(context), 0), "__system_argc"
    );
    llvm::GlobalVariable* systemArgv = new llvm::GlobalVariable(
        *module, getPtr(), false, llvm::GlobalValue::ExternalLinkage, llvm_nullptr, "__system_argv"
    );
    initBuilder.CreateStore(mainFunc->getArg(0), systemArgc);
    initBuilder.CreateStore(mainFunc->getArg(1), systemArgv);

    llvm::FunctionType* gcInitTy = llvm::FunctionType::get(initBuilder.getInt32Ty(), {getPtr()}, false);
    llvm::Function* gcInitFn = llvm::cast<llvm::Function>(module->getOrInsertFunction("__cabbagelang_gc_init", gcInitTy).getCallee());
    initBuilder.CreateCall(gcInitFn, {llvm::ConstantPointerNull::get((llvm::PointerType*)getPtr())});

    llvm::FunctionType* gcRegTy = llvm::FunctionType::get(initBuilder.getInt32Ty(), false);
    llvm::Function* gcRegFn = llvm::cast<llvm::Function>(module->getOrInsertFunction("__cabbagelang_gc_register_thread", gcRegTy).getCallee());
    initBuilder.CreateCall(gcRegFn, {});

    llvm::FunctionType* consoleInitTy = llvm::FunctionType::get(initBuilder.getVoidTy(), false);
    llvm::Function* consoleInitFn = llvm::cast<llvm::Function>(module->getOrInsertFunction("__cabbagelang_system_console_init", consoleInitTy).getCallee());
    initBuilder.CreateCall(consoleInitFn, {});

    new llvm::GlobalVariable(
        *module, initBuilder.getInt64Ty(), false,
        llvm::GlobalValue::ExternalLinkage,
        initBuilder.getInt64(0),
        "__tot"
    );

    __exception_hanging = new llvm::GlobalVariable(
        *module, getPtr(), false, llvm::GlobalValue::ExternalLinkage, llvm_nullptr, ".__exception_hanging"
    );
    __exception_hanging_type = new llvm::GlobalVariable(
        *module, llvm::Type::getInt64Ty(context), false, llvm::GlobalValue::ExternalLinkage,
        llvm::ConstantInt::get(llvm::Type::getInt64Ty(context), 0), ".__exception_hanging_type"
    );
    LABEL_PLACEHOLDER = initBlock;
    EXC_HANDLE_BLOCK_PLACEHOLDER = handleBlock;

    auto innerArrayTy = llvm::ArrayType::get(llvm::Type::getInt64Ty(context), 2);
    auto outerArrayTy = llvm::ArrayType::get(innerArrayTy, 32);
    exceptionFrameType = llvm::StructType::create(context, {outerArrayTy, getPtr()}, "__cbg_handler_frame");
    exceptionHandler = new llvm::GlobalVariable(
        *module, getPtr(), false, llvm::GlobalValue::ExternalLinkage, llvm_nullptr, ".__exception_handler"
    );
    llvm::AllocaInst* mainFrame = initBuilder.CreateAlloca(exceptionFrameType, nullptr, "handler");
    mainFrame->setAlignment(llvm::Align(16));
    initBuilder.CreateStore(llvm_nullptr, initBuilder.CreateStructGEP(exceptionFrameType, mainFrame, 1));
    initBuilder.CreateStore(mainFrame, exceptionHandler);
    initBuilder.SetInsertPoint(handleBlock);
    llvm::Value* jmp = createSetjmp(initBuilder, initBuilder.CreateStructGEP(exceptionFrameType, mainFrame, 0));
    initBuilder.CreateCondBr(
        initBuilder.CreateICmpEQ(jmp, llvm::ConstantInt::get(llvm::Type::getInt32Ty(context), 0)),
        ENTRY_BLOCK_PLACEHOLDER, panicBB
    );
    initBuilder.SetInsertPoint(panicBB);

    llvm::FunctionType* reportTy = llvm::FunctionType::get(initBuilder.getVoidTy(), {getPtr(), initBuilder.getInt32Ty()}, false);
    llvm::Function* reportFn = llvm::cast<llvm::Function>(
        module->getOrInsertFunction("__cabbagelang_report_uncaught", reportTy).getCallee()
    );
    llvm::Value* noMessage = llvm::ConstantPointerNull::get((llvm::PointerType*)getPtr());
    llvm::Value* noLength = initBuilder.getInt32(0);
    llvm::Function* whatFn = module->getFunction("Exception.what");
    llvm::Value* hanging = initBuilder.CreateLoad(getPtr(), __exception_hanging);
    llvm::Function* function = panicBB->getParent();
    if (whatFn != nullptr && types.count("String") != 0) {
        llvm::BasicBlock* detailBB = llvm::BasicBlock::Create(context, getLabel(), function);
        llvm::BasicBlock* messageBB = llvm::BasicBlock::Create(context, getLabel(), function);
        llvm::BasicBlock* plainBB = llvm::BasicBlock::Create(context, getLabel(), function);
        llvm::BasicBlock* endBB = llvm::BasicBlock::Create(context, getLabel(), function);

        initBuilder.CreateCondBr(initBuilder.CreateIsNotNull(hanging), detailBB, plainBB);

        initBuilder.SetInsertPoint(detailBB);

        llvm::Value* message = initBuilder.CreateCall(whatFn, {hanging});
        initBuilder.CreateCondBr(initBuilder.CreateIsNotNull(message), messageBB, plainBB);

        initBuilder.SetInsertPoint(messageBB);

        llvm::Value* data = initBuilder.CreateLoad(getPtr(), initBuilder.CreateStructGEP(types["String"], message, 1));
        llvm::Value* length = initBuilder.CreateLoad(initBuilder.getInt32Ty(), initBuilder.CreateStructGEP(types["String"], message, 2));
        initBuilder.CreateCall(reportFn, {data, length});
        initBuilder.CreateBr(endBB);

        initBuilder.SetInsertPoint(plainBB);
        initBuilder.CreateCall(reportFn, {noMessage, noLength});
        initBuilder.CreateBr(endBB);

        initBuilder.SetInsertPoint(endBB);
    } else {
        initBuilder.CreateCall(reportFn, {noMessage, noLength});
    }
    initBuilder.CreateRet(llvm::ConstantInt::get(llvm::Type::getInt32Ty(context), -1));
    initBuilder.SetInsertPoint(initBlock);
}

void CodeGen::emitClassTree() {
    std::vector<llvm::Constant*> rows;
    uint64_t links = 0;
    for (const auto& [child, parents] : inhers) {
        llvm::GlobalVariable* childGlobal = module->getGlobalVariable("Types." + child);
        if (!childGlobal) continue;
        auto* childId = llvm::dyn_cast<llvm::ConstantInt>(childGlobal->getInitializer());
        if (!childId) continue;
        for (size_t index = 0; index < parents.size(); index++) {
            llvm::GlobalVariable* parentGlobal = module->getGlobalVariable("Types." + parents[index]);
            if (!parentGlobal) continue;
            auto* parentId = llvm::dyn_cast<llvm::ConstantInt>(parentGlobal->getInitializer());
            if (!parentId || parentId->getZExtValue() == childId->getZExtValue()) continue;
            bool sameLayout = types.count(child) && types.count(parents[index]) &&
                              types[child] == types[parents[index]];
            rows.push_back(builder.getInt64(childId->getZExtValue()));
            rows.push_back(builder.getInt64(parentId->getZExtValue()));
            rows.push_back(builder.getInt64(sameLayout ? -1 : (int64_t)index));
            links++;
        }
    }

    if (rows.empty()) rows.assign({builder.getInt64(0), builder.getInt64(0), builder.getInt64(0)});
    llvm::ArrayType* arrayType = llvm::ArrayType::get(builder.getInt64Ty(), rows.size());
    new llvm::GlobalVariable(*module, arrayType, true, llvm::GlobalValue::ExternalLinkage,
                             llvm::ConstantArray::get(arrayType, rows), "__cbg_class_parents");
    new llvm::GlobalVariable(*module, llvm::Type::getInt64Ty(context), true, llvm::GlobalValue::ExternalLinkage,
                             llvm::ConstantInt::get(llvm::Type::getInt64Ty(context), links),
                             "__cbg_class_parent_count");
}

void CodeGen::emitFunctionArgumentRaise() {
    llvm::FunctionType* funcType = llvm::FunctionType::get(
        llvm::Type::getVoidTy(context), {llvm::Type::getInt32Ty(context)}, false);
    llvm::Function* func = llvm::cast<llvm::Function>(
        module->getOrInsertFunction("__cabbagelang_raise_argument", funcType).getCallee());
    if (!func->empty()) return;
    llvm::Function* initFn = module->getFunction("ArgumentException.__init__");
    if (!initFn) return;
    llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", func);
    builder.SetInsertPoint(entry);

    llvm::FunctionType* messageType = llvm::FunctionType::get(
        getPtr(), {llvm::Type::getInt32Ty(context)}, false);
    llvm::Function* messageFn = llvm::cast<llvm::Function>(
        module->getOrInsertFunction("__cabbagelang_function_error_message", messageType).getCallee());
    llvm::Value* message = getStringFromCStr(builder.CreateCall(messageFn, {func->getArg(0)}))->getValue();

    llvm::Value* exception = allocGcObject(builder, module.get(), types["ArgumentException"], getPtr(), DL, false);
    builder.CreateCall(initFn, {exception, message});
    builder.CreateStore(exception, __exception_hanging);

    llvm::GlobalVariable* global = module->getGlobalVariable("Types.ArgumentException");
    if(!global) return;
    builder.CreateStore(global->getInitializer(), __exception_hanging_type);
    llvm::Value* frame = builder.CreateLoad(getPtr(), exceptionHandler);
    builder.CreateCall(getExceptionalFunction(LONGJMP_FN), {exceptionFrameEnv(frame), builder.getInt32(1)});
    builder.CreateUnreachable();
}

void CodeGen::emitArrayRangeRaise() {
    llvm::FunctionType* funcType = llvm::FunctionType::get(
        llvm::Type::getVoidTy(context), {}, false);
    llvm::Function* func = llvm::cast<llvm::Function>(
        module->getOrInsertFunction("__cabbagelang_raise_array_range", funcType).getCallee());
    if (!func->empty()) return;
    llvm::Function* initFn = module->getFunction("RangeException.__init__");
    if (!initFn) return;
    llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", func);
    builder.SetInsertPoint(entry);

    llvm::Value* message = getString("Array index out of range")->getValue();
    llvm::Value* exception = allocGcObject(builder, module.get(), types["RangeException"], getPtr(), DL, false);
    builder.CreateCall(initFn, {exception, message});
    builder.CreateStore(exception, __exception_hanging);

    llvm::GlobalVariable* global = module->getGlobalVariable("Types.RangeException");
    if (!global) return;
    builder.CreateStore(global->getInitializer(), __exception_hanging_type);
    llvm::Value* frame = builder.CreateLoad(getPtr(), exceptionHandler);
    builder.CreateCall(getExceptionalFunction(LONGJMP_FN), {exceptionFrameEnv(frame), builder.getInt32(1)});
    builder.CreateUnreachable();
}

void CodeGen::generateMainFunction() {
    emitClassTree();
    emitFunctionArgumentRaise();
    emitArrayRangeRaise();
    builder.SetInsertPoint(ENTRY_BLOCK_PLACEHOLDER);
    llvm::Function* mainMainFunc = module->getFunction("Main.main");
    if (!mainMainFunc) throw utils::SyntaxErrorException(302, {});
    llvm::FunctionType* mainMainFuncType = mainMainFunc->getFunctionType();
    if (!mainMainFuncType) throw utils::SyntaxErrorException(302, {});
    if (mainMainFuncType->getNumParams() != 0) throw utils::SyntaxErrorException(333, {});
    llvm::Value* mainMainRet = builder.CreateCall(mainMainFunc, {});
    llvm::Type* mainMainRetType = mainMainFuncType->getReturnType();

    llvm::FunctionType* gcShutdownTy = llvm::FunctionType::get(builder.getVoidTy(), {builder.getInt32Ty()}, false);
    llvm::Function* gcShutdownFn = llvm::cast<llvm::Function>(module->getOrInsertFunction("__cabbagelang_gc_shutdown", gcShutdownTy).getCallee());
    builder.CreateCall(gcShutdownFn, {llvm::ConstantInt::get(builder.getInt32Ty(), 1)});

    if (mainMainRetType->isVoidTy()) {
        builder.CreateRet(llvm::ConstantInt::get(llvm::Type::getInt32Ty(context), 0));
    } else if (mainMainRetType == llvm::Type::getInt32Ty(context)) {
        builder.CreateRet(mainMainRet);
    } else {
        throw utils::SyntaxErrorException(334, {});
    }
    initBuilder.CreateBr(EXC_HANDLE_BLOCK_PLACEHOLDER);
}

void CodeGen::emit(const parser::aNode& node) {
    try {
        if (!node) return;
        switch (node->kind) {
            case parser::AST_PACKAGE: emitPackage(node); break;
            case parser::AST_EXPRESSION: { emitExpression(node); break; }
            case parser::AST_COMPOUND_STATEMENT: {
                std::unordered_map<std::string, aValue> oldValues = values;
                std::unordered_map<std::string, bool> stat;
                for(const auto& [name, value] : values) {
                    stat[name] = value->currentScope;
                    value->currentScope = false;
                }
                for(const auto& child : node->children) emit(child);
                values = oldValues;
                for (const auto& [name, value] : values) {
                    value->currentScope = stat[name];
                }
                break;
            }
            case parser::AST_VARIABLE_DECLARATION: emitVariableDeclaration(node); break;

            case parser::AST_EMPTY_STATEMENT: break;
            case parser::AST_RETURN_STATEMENT: emitReturn(node); break;
            case parser::AST_IF_STATEMENT: emitIfStatement(node); break;
            case parser::AST_WHILE_STATEMENT: emitWhileStatement(node); break;
            case parser::AST_DO_WHILE_STATEMENT: emitDoWhileStatement(node); break;
            case parser::AST_FOR_STATEMENT: emitForStatement(node); break;
            case parser::AST_FOREACH_STATEMENT: emitForeachStatement(node); break;
            case parser::AST_BREAK_STATEMENT: emitBreak(); break;
            case parser::AST_CONTINUE_STATEMENT: emitContinue(); break;
            case parser::AST_LABEL_STATEMENT: emitLabelStatement(node); break;
            case parser::AST_GOTO_STATEMENT: emitGotoStatement(node); break;
            case parser::AST_SWITCH_STATEMENT: emitSwitchStatement(node); break;
            case parser::AST_TRY_STATEMENT: emitTryStatement(node); break;
            case parser::AST_THROW_STATEMENT: emitThrowStatement(node); break;
            default: throw utils::SyntaxErrorException(353, {std::to_string(static_cast<int>(node->kind))});
        }
    } catch (utils::CompilationException& e) {
        compilation_error(errorFile(node.get()), node->line, node->column, e.getID(), e.getFormat());
    }
}

void CodeGen::collectPackages(const parser::aNode& node, std::vector<const parser::aNode*>& units, std::vector<std::string>& filenames) {
    if (!node) return;
    if (node->kind == parser::AST_IMPORT) {
        for (const auto& child : node->children) collectPackages(child, units, filenames);
        return;
    }
    if (node->kind != parser::AST_PACKAGE) return;
    if (std::find(filenames.begin(), filenames.end(), node->value) != filenames.end()) return;
    filenames.push_back(node->value);
    for (const auto& child : node->children) collectPackages(child, units, filenames);
    units.push_back(&node);
}

void CodeGen::emitPackage(const parser::aNode& node) {

    std::vector<const parser::aNode*> units;
    std::vector<std::string> filenames;
    collectPackages(node, units, filenames);

    for (const auto* unitHandle : units) {
        for (const auto& child : (*unitHandle)->children){
            if(child->kind == parser::AST_CAST_FUNCTION_DECLARATION) emitCastFunctionHeader(child);
            else if(child->kind == parser::AST_CLASS_DECLARATION) emitClassHeader(child);
        }
    }
    for(auto& [name, cls] : classes) {
        ClassMem* mem = new ClassMem(VARIABLE, STATIC_PUBLIC, name, "long");
        classes["Types"].push_back(mem);
        new llvm::GlobalVariable(
            *module, llvm::Type::getInt64Ty(context), true, llvm::GlobalValue::ExternalLinkage,
            llvm::ConstantInt::get(llvm::Type::getInt64Ty(context),
                name == "String" ? CBG_TYPE_ID_STRING :
                name == "Array" ? CBG_TYPE_ID_ARRAY :
                name == "Refer" ? CBG_TYPE_ID_REFER :
                name == "Generic" ? CBG_TYPE_ID_GENERIC : cbg_class_type_id(name.c_str())),
            "Types."+name
        );
    }
    cabbagelang::finalizeGenericDel(module.get(), context, classes, functions, types);

    for (const auto* unitHandle : units) {
        for (const auto& child : (*unitHandle)->children){
            if(child->kind == parser::AST_CAST_FUNCTION_DECLARATION) emitCastFunction(child);
            else if(child->kind == parser::AST_CLASS_DECLARATION) emitClass(child);
        }
    }
}

void CodeGen::emitCastFunction(const parser::aNode & node) {

    std::string key = "cast." + getTypeStr(node->children[1])+ "."+getTypeStr(node->children[0]);
    llvm::Function* func = module->getFunction(key);
    currentFunction = functions[key];
    currentArgsBundle = nullptr;
    llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", func);
    builder.SetInsertPoint(entry);
    values.clear();
    values["source"] = symbols::create_value(func->getArg(0), getTypeStr(node->children[1]));
    emit(node->children[2]);
    for (llvm::BasicBlock& block : *func) {
        if(block.getTerminator()) continue;
        llvm::IRBuilder<> builder(&block, block.end());
        Terminate(builder);
    }
}

void CodeGen::emitClass(const parser::aNode& node) {
    currentClass = node->value;
    for (const auto& child : node->children) {
        if (child->kind == parser::AstKind::AST_CLASS_PARENTS) continue;
        if(child->children[0]->kind == parser::AST_FUNCTION_DECLARATION) emitFunctionDeclaration(child->children[0]);
        else if(child->children[0]->kind == parser::AST_STATIC_FUNCTION_DECLARATION) emitFunctionDeclaration(child->children[0]);
    }
}

void CodeGen::emitFunctionDeclaration(const parser::aNode & node) {
    std::string funcName = currentClass+"."+node->children[1]->value;
    if(node->children[1]->kind == parser::AST_OPERATOR) {
        std::string opt = node->children[1]->value;
        if(opt == "++" || opt == "--" || opt == "~" || opt == "!") {
            if(node->children[2]->children.size() != 0) throw utils::SyntaxErrorException(325, {opt});
        } else if(opt == "+" || opt == "-") {
            if(opt == "+") {
                if(node->children[2]->children.size() > 2) throw utils::SyntaxErrorException(324, {opt});
                if(node->children[2]->children.size() == 2) funcName = funcName + getTypeStr(node->children[2]->children[0]);
            } else if(opt == "-") {
                if(node->children[2]->children.size() != 0 && node->children[2]->children.size() != 4) throw utils::SyntaxErrorException(324, {opt});
                if(node->children[2]->children.size() == 4) {
                    funcName = funcName + getTypeStr(node->children[2]->children[0]);
                    if(getTypeStr(node->children[2]->children[2]) != "int") throw utils::SyntaxErrorException(315, {opt});
                }
            }
        } else if(opt == "*" || opt == "&" || opt == "|" || opt == "^" || opt == "&&" || opt == "||" || opt == "==" || opt == "!=" || opt == "[") {
            if(node->children[2]->children.size() != 2) throw utils::SyntaxErrorException(321, {opt});
            funcName = funcName + getTypeStr(node->children[2]->children[0]);
        } else if(opt == ">>" || opt == "<<" || opt == "<=" || opt == ">=" || opt == "<" || opt == ">" || opt == "/" || opt == "%") {
            if(node->children[2]->children.size() != 4) throw utils::SyntaxErrorException(321, {opt});
            funcName = funcName + getTypeStr(node->children[2]->children[0]);
            if(getTypeStr(node->children[2]->children[2]) != "int") throw utils::SyntaxErrorException(315, {opt});
        } else if(opt == "=" || opt == "+=" || opt == "-=" || opt == "*=" || opt == "/=" || opt == "%=" || opt == "&=" || opt == "|=" || opt == "^=" || opt == "<<=" || opt == ">>=" || opt == "~=") {
            if(node->children[2]->children.size() != 2) throw utils::SyntaxErrorException(321, {opt});
            funcName = funcName + getTypeStr(node->children[2]->children[0]);
        } else if(opt == "(") {
            bool hasEllipsis = false;
            for (int i = 0; i < node->children[2]->children.size(); i += 2) {
                if(node->children[2]->children[i]->kind == parser::AST_ELLIPSIS_PARAMETER) {
                    hasEllipsis = true;
                    if (node->children[2]->children.size() != 1) throw utils::SyntaxErrorException(323, {funcName});
                    funcName = funcName + "...";
                    break;
                }
                funcName = funcName + getTypeStr(node->children[2]->children[i]) + "@";
            }
        } else throw utils::SyntaxErrorException(326, {opt});
    }
    llvm::Function* func = module->getFunction(funcName);
    currentFunction = functions[funcName];
    llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", func);
    builder.SetInsertPoint(entry);
    int argsSize = functions[funcName]->arguments.size();
    values.clear();
    labels.clear();

    exceptionFrames.clear();
    finallyStack.clear();
    for(int i=0; i <argsSize; i++) {
        Argument* arg = functions[funcName]->arguments[i];
        values[arg->name] = symbols::create_value(func->getArg(i), arg->type);
        values[arg->name]->currentScope = false;
        values[arg->name]->isArgument = true;
    }

    currentArgsBundle = functions[funcName]->hasEllipsis ? func->getArg(argsSize) : nullptr;

    if(node->children[1]->value == "__init__") {

        std::vector<std::string> bodyParents = parentsBuiltByBody(node->children[3], currentClass);
        for(int i=0;i<inhers[currentClass].size();i++) {
            llvm::Value* instance = allocGcObject(builder, module.get(), types[inhers[currentClass][i]], getPtr(), DL, false);
            builder.CreateStore(instance, builder.CreateStructGEP(types[currentClass], func->getArg(0), i));
            defaultInitialiseFields(instance, inhers[currentClass][i]);

            if(std::find(bodyParents.begin(), bodyParents.end(), inhers[currentClass][i]) != bodyParents.end()) continue;
            if(functions.count(inhers[currentClass][i] + ".__init__") == 0) continue;
            if(functions[inhers[currentClass][i] + ".__init__"]->minArgumentCount != 1) continue;
            callFunc(inhers[currentClass][i], "__init__", {
                symbols::create_value(builder.CreateLoad(getPtr(), builder.CreateStructGEP(types[currentClass], func->getArg(0), i)), inhers[currentClass][i])
            });
        }
    }
    bool outerHasTry = functionHasTry;
    functionHasTry = subtreeHasTry(node->children[3]);
    emit(node->children[3]);
    functionHasTry = outerHasTry;
    for(const auto& [name, label] : labels)
        if(label.first == LABEL_PLACEHOLDER) throw utils::SyntaxErrorException(327, {name});

    for (llvm::BasicBlock& block : *func) {
        if(block.getTerminator()) continue;
        llvm::IRBuilder<> builder(&block, block.end());
        Terminate(builder);
    }
    if(node->children.back()->kind == parser::AST_INLINE_TAG) func->addFnAttr(llvm::Attribute::AlwaysInline);
}

std::vector<std::string> CodeGen::parentsBuiltByBody(const parser::aNode& node, const std::string& typeName) {
    std::vector<std::string> parents;
    if(!node) return parents;
    if(node->kind == parser::AST_POSTFIX_EXPRESSION) {
        const parser::AstNode* superNode = nullptr;
        bool hasInit = false;
        std::function<void(const parser::aNode&)> scan = [&](const parser::aNode& child) {
            if(!child) return;
            if(child->kind == parser::AST_SUPER) superNode = child.get();
            if(child->kind == parser::AST_PRIMARY_EXPRESSION && child->value == "__init__") hasInit = true;
            for(const auto& grandChild : child->children) scan(grandChild);
        };
        scan(node);
        if(superNode != nullptr && hasInit) {
            std::string base;
            if(superNode->children.empty()) {
                if(inhers.count(typeName) != 0 && !inhers[typeName].empty()) base = inhers[typeName][0];
            } else base = superNode->children[0]->value;
            if(!base.empty() && std::find(parents.begin(), parents.end(), base) == parents.end()) parents.push_back(base);
        }
    }
    for(const auto& child : node->children) {
        std::vector<std::string> inner = parentsBuiltByBody(child, typeName);
        for(const auto& name : inner)
            if(std::find(parents.begin(), parents.end(), name) == parents.end()) parents.push_back(name);
    }
    return parents;
}

bool CodeGen::isFreshNewExpression(const parser::aNode& node) {
    if(!node) return false;
    const parser::AstNode* expression = node.get();
    while(expression->children.size() == 1 &&
          (expression->kind == parser::AST_EXPRESSION || expression->kind == parser::AST_POSTFIX_EXPRESSION ||
           expression->kind == parser::AST_PRIMARY_EXPRESSION))
        expression = expression->children[0].get();
    return expression->kind == parser::AST_NEW;
}

bool CodeGen::subtreeHasTry(const parser::aNode& node) {
    if(!node) return false;
    if(node->kind == parser::AST_TRY_STATEMENT) return true;
    for(const auto& child : node->children)
        if(subtreeHasTry(child)) return true;
    return false;
}

void CodeGen::emitVariableDeclaration(const parser::aNode & node) {
    for(int i=1;i<node->children.size();i++){
        defineConst = defineVolatile = false;
        std::string varName = node->children[i]->value;
        std::string typeName = getTypeStr(node->children[0]);
        if(values.count(varName) > 0 && values[varName]->currentScope) throw utils::SyntaxErrorException(309, {varName});
        llvm::Type* type = getType(node->children[0]);

        if(functionHasTry) defineVolatile = true;
        if (node->children[i]->children.size() > 0) {
            aValue initValue = cast(emitExpression(node->children[i]->children[0]), typeName, templateObjects);
            llvm::Value* alloca_var = builder.CreateAlloca(type, nullptr, varName);

            bool freshObject = isFreshNewExpression(node->children[i]->children[0]);
            std::pair<std::string, std::string> assignOpt = freshObject? std::make_pair(std::string("."), std::string(".")) : getOptFunc(typeName, initValue->getTypeName(), "=");
            if(assignOpt != std::make_pair<std::string, std::string>(".", ".")) {

                builder.CreateStore(llvm::Constant::getNullValue(type), alloca_var, defineVolatile);
                values[varName] = symbols::create_value(alloca_var, typeName);
                values[varName]->set(true, defineConst, defineVolatile);
                aValue result = callFunc(assignOpt.first, assignOpt.second, {values[varName], initValue});
                if(result->getTypeName() == typeName) builder.CreateStore(result->getValue(), alloca_var, defineVolatile);
            } else {
                builder.CreateStore(initValue->getValue(), alloca_var, defineVolatile);
                values[varName] = symbols::create_value(alloca_var, typeName);
                values[varName]->set(true, defineConst, defineVolatile);
            }
            values[varName]->id = initValue->id;
            if(templateObjects.size() > 0) values[varName]->genericMem = templateObjects;
        } else {
            llvm::Value* alloca_var = builder.CreateAlloca(type, nullptr, varName);
            if (typeName == "String") {
                aValue empty = getString(std::string());
                builder.CreateStore(empty->getValue(), alloca_var, defineVolatile);
            } else {
                builder.CreateStore(llvm::Constant::getNullValue(type), alloca_var, defineVolatile);
            }
            values[varName] = symbols::create_value(alloca_var, typeName);
            values[varName]->set(true, defineConst, defineVolatile);
            if(templateObjects.size() > 0) values[varName]->genericMem = templateObjects;
        }
    }
}

void CodeGen::emitCastFunctionHeader(const parser::aNode& node) {
    currentClass = "cast";

    std::string source = getTypeStr(node->children[1]);
    std::string target = getTypeStr(node->children[0]);
    std::string key = "cast." + source + "." + target;
    if(functions.count(key) > 0) throw utils::SyntaxErrorException(307, {source, target});
    llvm::Type* retType = getType(target);
    llvm::Type* paramType = getType(source);
    Function* function = new Function(key, target);
    functions[key] = function;
    function->genericMem = templateObjects;

    function->addArgument("__source__", source);
    ClassMem* mem = new ClassMem(FUNCTION, STATIC_PUBLIC, source + "." + target, target);
    classes[currentClass].push_back(mem);
    llvm::FunctionType* funcType = llvm::FunctionType::get(retType, {paramType}, false);
    llvm::Function* func = llvm::Function::Create(funcType, llvm::Function::ExternalLinkage, key, module.get());
    func->getArg(0)->setName("__source__");
}

void CodeGen::emitClassHeader(const parser::aNode & node) {
    currentClass = node->value;
    std::vector<llvm::Type*> elements;
    inhers[currentClass] = {};
    for (const auto & child : node->children) {
        if (child->kind == parser::AstKind::AST_CLASS_PARENTS) {
            for (const auto & parent : child->children) {
                if(classes.count(parent->value) == 0) throw utils::SyntaxErrorException(306, {parent->value, currentClass});
                inhers[currentClass].push_back(parent->value);
            }
            for(const auto & parent : inhers[currentClass]) elements.push_back(getPtr());
            continue;
        }
        if (child->children[0]->kind == parser::AST_VARIABLE_DECLARATION) {
            elements.push_back(getType(child->children[0]->children[0]));
        }
    }
    llvm::Type* classType = llvm::StructType::create(context, elements, currentClass);
    classes[currentClass] = std::vector<ClassMem*>(0);
    types[currentClass] = classType;
    currentClassMemIndex = inhers[currentClass].size();
    for (const auto& child : node->children) {
        if (child->kind == parser::AstKind::AST_CLASS_PARENTS) continue;
        Access access = PUBLIC;
        switch(child->kind) {
            case parser::AST_PUBLIC: access = PUBLIC; break;
            case parser::AST_PRIVATE: access = PRIVATE; break;
            case parser::AST_PROTECTED: access = PROTECTED; break;
            case parser::AST_SHARED: access = SHARED; break;
        }
        if(child->children[0]->kind == parser::AST_FUNCTION_DECLARATION) emitFunctionHeader(child->children[0], access);
        else if(child->children[0]->kind == parser::AST_VARIABLE_DECLARATION) emitVariableHeader(child->children[0], access);
        else if(child->children[0]->kind == parser::AST_STATIC_FUNCTION_DECLARATION) emitFunctionHeader(child->children[0], Access(access + STATIC));
        else if(child->children[0]->kind == parser::AST_STATIC_VARIABLE_DECLARATION) emitVariableHeader(child->children[0], Access(access + STATIC));
    }
    if(!funcExists(currentClass, "__init__")) {
        llvm::FunctionType* funcType = llvm::FunctionType::get(llvm::Type::getVoidTy(context), {getPtr()}, false);
        llvm::Function* func = llvm::Function::Create(funcType, llvm::Function::ExternalLinkage, currentClass + ".__init__", module.get());
        func->getArg(0)->setName("self");
        functions[currentClass + ".__init__"] = new Function(currentClass + ".__init__", "void");
        functions[currentClass + ".__init__"]->addArgument("self", currentClass);
        llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", func);
        builder.SetInsertPoint(entry);
        for(int i=0;i<inhers[currentClass].size();i++) {

            llvm::Value* instance = allocGcObject(builder, module.get(), types[inhers[currentClass][i]], getPtr(), DL, false);
            builder.CreateStore(instance, builder.CreateStructGEP(types[currentClass], func->getArg(0), i));
            defaultInitialiseFields(instance, inhers[currentClass][i]);
            if(functions.count(inhers[currentClass][i] + ".__init__") == 0) continue;
            if(functions[inhers[currentClass][i] + ".__init__"]->minArgumentCount != 1) continue;
            callFunc(inhers[currentClass][i], "__init__", {
                symbols::create_value(builder.CreateLoad(getPtr(), builder.CreateStructGEP(types[currentClass], func->getArg(0), i)), inhers[currentClass][i])
            });
        }
        builder.CreateRetVoid();
        classes[currentClass].push_back(new ClassMem(FUNCTION, PUBLIC, "__init__", "void"));
    }
    for(auto& base : inhers[currentClass]) {
        for(auto& element : classes[base]) {
            if(element->name == "__init__" || element->name == "__del__") continue;
            bool found = false;
            for(auto& mem : classes[currentClass]) {
                if(mem->name == element->name) { found = true; break; }
            }
            if(!found) {
                codegen::ClassMem* elementCopy = new codegen::ClassMem(*element);
                elementCopy->from = std::distance(inhers[currentClass].begin(), std::find(inhers[currentClass].begin(), inhers[currentClass].end(), base))+1;
                classes[currentClass].push_back(elementCopy);
            }
        }
    }

    cabbagelang::defineIteratorSupport(module.get(), context, functions, types, classes, currentClass);
}

void CodeGen::emitFunctionHeader(const parser::aNode & node, Access access) {
    std::string funcName = node->children[1]->value;
    if(node->children[1]->kind == parser::AST_OPERATOR) {
        std::string opt = node->children[1]->value;
        if(opt == "++" || opt == "--" || opt == "~" || opt == "!") {
            if(node->children[2]->children.size() != 0) throw utils::SyntaxErrorException(325, {opt});
        } else if(opt == "+" || opt == "-") {
            if(opt == "+") {
                if(node->children[2]->children.size() > 2) throw utils::SyntaxErrorException(324, {opt});
                if(node->children[2]->children.size() == 2) funcName = funcName + getTypeStr(node->children[2]->children[0]);
            } else if(opt == "-") {
                if(node->children[2]->children.size() != 0 && node->children[2]->children.size() != 4) throw utils::SyntaxErrorException(324, {opt});
                if(node->children[2]->children.size() == 4) {
                    funcName = funcName + getTypeStr(node->children[2]->children[0]);
                    if(getTypeStr(node->children[2]->children[2]) != "int") throw utils::SyntaxErrorException(315, {opt});
                }
            }
        } else if(opt == "*" || opt == "&" || opt == "|" || opt == "^" || opt == "&&" || opt == "||" || opt == "==" || opt == "!=" || opt == "[") {
            if(node->children[2]->children.size() != 2) throw utils::SyntaxErrorException(321, {opt});
            funcName = funcName + getTypeStr(node->children[2]->children[0]);
        } else if(opt == ">>" || opt == "<<" || opt == "<=" || opt == ">=" || opt == "<" || opt == ">" || opt == "/" || opt == "%") {
            if(node->children[2]->children.size() != 4) throw utils::SyntaxErrorException(321, {opt});
            funcName = funcName + getTypeStr(node->children[2]->children[0]);
            if(getTypeStr(node->children[2]->children[2]) != "int") throw utils::SyntaxErrorException(315, {opt});
        } else if(opt == "=" || opt == "+=" || opt == "-=" || opt == "*=" || opt == "/=" || opt == "%=" || opt == "&=" || opt == "|=" || opt == "^=" || opt == "<<=" || opt == ">>=" || opt == "~=") {
            if(node->children[2]->children.size() != 2) throw utils::SyntaxErrorException(321, {opt});
            funcName = funcName + getTypeStr(node->children[2]->children[0]);
        } else if(opt == "(") {
            bool hasEllipsis = false;
            for (int i = 0; i < node->children[2]->children.size(); i += 2) {
                if(node->children[2]->children[i]->kind == parser::AST_ELLIPSIS_PARAMETER) {
                    hasEllipsis = true;
                    if (node->children[2]->children.size() != 1) throw utils::SyntaxErrorException(323, {funcName});
                    funcName = funcName + "...";
                    break;
                }
                funcName = funcName + getTypeStr(node->children[2]->children[i]) + "@";
            }
        } else throw utils::SyntaxErrorException(326, {opt});
    }
    llvm::Type* retType = getType(node->children[0]);
    if(funcName == "__init__" || funcName == "__del__") {
        if(access >= STATIC) throw utils::SyntaxErrorException(311, {});
        if(access != 0) throw utils::SyntaxErrorException(310, {});
        if(retType != llvm::Type::getVoidTy(context)) throw utils::SyntaxErrorException(312, {});
    }
    if(funcName == "__del__") {
        if(node->children[2]->children.size() != 0) throw utils::SyntaxErrorException(313, {});
    }
    if(functions.count(funcName) > 0) throw utils::SyntaxErrorException(308, {currentClass+"."+funcName});
    Function* function = new Function(currentClass+"."+funcName, getTypeStr(node->children[0]));
    functions[currentClass+"."+funcName] = function;
    function->genericMem = templateObjects;
    std::vector<std::string> paramTypeNames;
    std::vector<std::string> paramNames;
    if (access < STATIC) {
        paramTypeNames.push_back(currentClass);
        paramNames.push_back("self");
        function->addArgument("self", currentClass);
    }
    bool hasEllipsis = false;
    for (int i = 0; i < node->children[2]->children.size(); i += 2) {
        if(node->children[2]->children[i]->kind != parser::AstKind::AST_ELLIPSIS_PARAMETER) {
            paramTypeNames.push_back(getTypeStr(node->children[2]->children[i]));
            paramNames.push_back(node->children[2]->children[i + 1]->value);
            if(node->children[2]->children[i + 1]->children.size() > 0) {

                std::string paramType = getTypeStr(node->children[2]->children[i]);
                std::string foldedType;
                llvm::Constant* folded = foldAstConstant(context, node->children[2]->children[i + 1]->children[0], foldedType);
                llvm::Constant* converted = folded? convertConstant(folded, getType(paramType), foldedType, paramType) : nullptr;
                if(!converted) throw utils::InvalidExpressionException(409, {});
                function->addArgument(node->children[2]->children[i + 1]->value, paramType, converted);
            } else {
                function->addArgument(node->children[2]->children[i + 1]->value, getTypeStr(node->children[2]->children[i]));
            }
            if(templateObjects.size() > 0) function->arguments.back()->genericMem = templateObjects;
        } else {
            hasEllipsis = true;
            break;
        }
    }
    function->hasEllipsis = hasEllipsis;
    std::vector<llvm::Type*> paramTypes;
    for (const auto& paramTypeName : paramTypeNames) paramTypes.push_back(getType(paramTypeName));

    if (hasEllipsis) paramTypes.push_back(getPtr());
    llvm::FunctionType* funcType = llvm::FunctionType::get(retType, paramTypes, false);
    llvm::Function* func = llvm::Function::Create(funcType, llvm::Function::ExternalLinkage, currentClass + "." + funcName, module.get());
    ClassMem* mem = new ClassMem(FUNCTION, access, funcName, getTypeStr(node->children[0]));
    classes[currentClass].push_back(mem);
    for (int i = 0; i < paramNames.size(); i++) func->getArg(i)->setName(paramNames[i]);
    if (hasEllipsis) func->getArg(paramNames.size())->setName("__args__");
    func->setCallingConv(llvm::CallingConv::C);
}

void CodeGen::emitVariableHeader(const parser::aNode & node, Access access) {
    for (int i = 1; i < node->children.size(); i++) {
        defineConst = defineVolatile = false;
        std::string varName = node->children[i]->value;
        std::string typeName = getTypeStr(node->children[0]);
        if (access < STATIC && node->children[i]->children.size() > 0) throw utils::SyntaxErrorException(202, {});
        if (access >= STATIC && node->children[i]->children.size() == 0) compilation_warning(errorFile(node->children[i].get()), node->children[i]->line, node->children[i]->column, 332, {});
        if (access >= STATIC) {
            aValue initValue = nullptr;
            if (node->children[i]->children.size() > 0) {

                llvm::BasicBlock* outerBlock = builder.GetInsertBlock();
                llvm::BasicBlock::iterator outerPoint = builder.GetInsertPoint();
                builder.SetInsertPoint(initBuilder.GetInsertBlock(), initBuilder.GetInsertPoint());
                try {
                    initValue = cast(emitExpression(node->children[i]->children[0]), typeName, templateObjects);
                } catch (...) {
                    if (outerBlock) builder.SetInsertPoint(outerBlock, outerPoint);
                    else builder.ClearInsertionPoint();
                    throw;
                }
                if (outerBlock) builder.SetInsertPoint(outerBlock, outerPoint);
                else builder.ClearInsertionPoint();
            }
            llvm::GlobalVariable* globalVar = new llvm::GlobalVariable(
                *module, getType(typeName), false, llvm::GlobalValue::ExternalLinkage,
                llvm::Constant::getNullValue(getType(typeName)), llvm::Twine(currentClass + "." + varName),
                nullptr, llvm::GlobalValue::NotThreadLocal, std::nullopt, false
            );
            if(node->children[i]->children.size() > 0) initBuilder.CreateStore(initValue->getValue(), globalVar, defineVolatile);
        }
        ClassMem* mem = new ClassMem(VARIABLE, access, varName, getTypeStr(node->children[0]));
        if(templateObjects.size() > 0) mem->genericMem = templateObjects;
        mem->isConstant = defineConst;
        mem->isVolatile = defineVolatile;
        if(access < STATIC) mem->varIndex = currentClassMemIndex++;
        classes[currentClass].push_back(mem);
    }
}

aValue CodeGen::emitExpression(const parser::aNode & node) {
    if (node->kind == parser::AST_PRIMARY_EXPRESSION || node->kind == parser::AST_NEW || node->kind == parser::AST_SUPER || (node->kind == parser::AST_POSTFIX_EXPRESSION && node->children.size() <= 1)) {
        return emitPrimaryExpression(node);
    } else if (node->kind == parser::AST_POSTFIX_EXPRESSION) {
        return emitPostfixExpression(nullptr, node);
    } else if (node->kind == parser::AST_UNARY_EXPRESSION) {
        return emitUnaryExpression(node);
    } else if (node->kind == parser::AST_CAST_EXPRESSION) {
        return emitCastExpression(node);
    } else if (node->kind == parser::AST_MULTIPLICATIVE_EXPRESSION) {
        return emitMultiplicativeExpression(node);
    } else if (node->kind == parser::AST_ADDITIVE_EXPRESSION) {
        return emitAdditiveExpression(node);
    } else if (node->kind == parser::AST_SHIFT_EXPRESSION) {
        return emitShiftExpression(node);
    } else if (node->kind == parser::AST_RELATIONAL_EXPRESSION) {
        return emitRelationalExpression(node);
    } else if (node->kind == parser::AST_EQUALITY_EXPRESSION) {
        return emitEqualityExpression(node);
    } else if (node->kind == parser::AST_AND_EXPRESSION) {
        return emitAndExpression(node);
    } else if (node->kind == parser::AST_EXCLUSIVE_OR_EXPRESSION) {
        return emitExclusiveOrExpression(node);
    } else if (node->kind == parser::AST_INCLUSIVE_OR_EXPRESSION) {
        return emitInclusiveOrExpression(node);
    } else if (node->kind == parser::AST_LOGICAL_AND_EXPRESSION) {
        return emitLogicalAndExpression(node);
    } else if (node->kind == parser::AST_LOGICAL_OR_EXPRESSION) {
        return emitLogicalOrExpression(node);
    } else if (node->kind == parser::AST_CONDITIONAL_EXPRESSION) {
        return emitConditionalExpression(node);
    } else if (node->kind == parser::AST_ASSIGNMENT_EXPRESSION) {
        return emitAssignmentExpression(node);
    } else {

        aValue head = nullptr;
        for(int i = 0; i < node->children.size(); i++) head = emitExpression(node->children[i]);
        return head;
    }
}

aValue CodeGen::emitPrimaryExpression(const parser::aNode & node) {
    switch (node->token_kind) {
        case lexer::TokenKind::TOKEN_INT_LITERAL: {

            long long value = 0; bool isLong = false;
            if(!parseIntegerLiteral(node->value, value, isLong)) throw utils::InvalidExpressionException(105, {node->value});
            if(value >= INT_MIN && value <= INT_MAX && !isLong)
                return symbols::create_value(llvm::ConstantInt::get(llvm::Type::getInt32Ty(context), value, true), "int", (double)value);
            return symbols::create_value(llvm::ConstantInt::get(llvm::Type::getInt64Ty(context), value, true), "long", (double)value);
        }
        case lexer::TokenKind::TOKEN_FLOAT_LITERAL: {
            double value = 0; bool isFloat = false;
            if(!parseFloatLiteral(node->value, value, isFloat)) throw utils::InvalidExpressionException(105, {node->value});
            if(isFloat) return symbols::create_value(llvm::ConstantFP::get(llvm::Type::getFloatTy(context), value), "float", value);
            return symbols::create_value(llvm::ConstantFP::get(llvm::Type::getDoubleTy(context), value), "double", value);
        }
        case lexer::TokenKind::TOKEN_STRING_LITERAL: return getString(node->value.substr(1, node->value.size() - 2));
        case lexer::TokenKind::TOKEN_CHAR_LITERAL: {

            unsigned char c = node->value.size() > 1? (unsigned char)node->value[1] : 0;
            return symbols::create_value(llvm::ConstantInt::get(llvm::Type::getInt8Ty(context), c, true), "char", c);
        }
        case lexer::TokenKind::TOKEN_TRUE: return symbols::create_value(llvm::ConstantInt::get(llvm::Type::getInt1Ty(context), 1, true), "bool", 1);
        case lexer::TokenKind::TOKEN_FALSE: return symbols::create_value(llvm::ConstantInt::get(llvm::Type::getInt1Ty(context), 0, true), "bool", 0);
        case lexer::TokenKind::TOKEN_NULL: return symbols::create_value(llvm::ConstantPointerNull::get((llvm::PointerType*)getPtr()), "null");
        case lexer::TokenKind::TOKEN_LPAREN: return emitExpression(node->children[0]);
        case lexer::TokenKind::TOKEN_SELF:
            if(values.count("self")==0) throw utils::InvalidExpressionException(352, {});
            return values["self"];
        case lexer::TokenKind::TOKEN_NEW: return emitNew(node);
        case lexer::TokenKind::TOKEN_SUPER: return emitSuper(node);
        case lexer::TokenKind::TOKEN_IDENTIFIER:
            if(values.count(node->value) >0) return values[node->value];
            else if(classes.count(node->value) >0) return symbols::create_value(llvm::ConstantPointerNull::get((llvm::PointerType*)getPtr()), "null");
            else throw utils::InvalidExpressionException(337, {node->value});
    }
    return nullptr;
}

void CodeGen::defaultInitialiseFields(llvm::Value* instance, const std::string& typeName) {
    for (auto& mem : classes[typeName]) {
        if (mem->type == VARIABLE && mem->access < STATIC && !mem->from) {
            llvm::Value* fieldPtr = builder.CreateStructGEP(types[typeName], instance, mem->varIndex);
            if (mem->typeName == "String") {
                aValue empty = getString(std::string());
                builder.CreateStore(empty->getValue(), fieldPtr);
            } else {
                llvm::Constant* zeroValue = llvm::Constant::getNullValue(getType(mem->typeName));
                builder.CreateStore(zeroValue, fieldPtr);
            }
        }
    }
}

aValue CodeGen::emitNew(const parser::aNode& node) {

    const parser::AstNode* newNode = node.get();
    if (newNode->kind != parser::AST_NEW && newNode->children.size() > 0 &&
        newNode->children[0]->kind == parser::AST_NEW)
        newNode = newNode->children[0].get();
    if (newNode->children.empty())
        throw utils::InvalidExpressionException(216, {newNode->value});
    std::string typeName = newNode->children[0]->value;
    if (typeName == "cast" || isSubclassOf(typeName, "Generic") || isSubclassOf(typeName, "Refer") ||

        typeName == "Function") throw utils::InvalidExpressionException(305, {});

    if (typeName == "Iterator") throw utils::InvalidExpressionException(414, {});
    if (classes.count(typeName) == 0) throw utils::InvalidExpressionException(355, {typeName});

    llvm::Value* instance = allocGcObject(builder, module.get(), types[typeName], getPtr(), DL);
    aValue s_ins = symbols::create_value(instance, typeName);
    defaultInitialiseFields(instance, typeName);
    if(funcExists(typeName, "__init__")){
        Function* init = functions[typeName + ".__init__"];
        std::vector<aValue> args;
        args.push_back(s_ins);
        size_t written = newNode->children.size() > 1 ? newNode->children[1]->children.size() : 0;

        if((int)written + 1 > init->maxArgumentCount) throw utils::InvalidExpressionException(319, {typeName});
        for (size_t i = 0; i < written; i++) {
            args.push_back(cast(emitExpression(newNode->children[1]->children[i]), init->arguments[i+1]->type, init->arguments[i+1]->genericMem));
        }
        if(args.size() < init->arguments.size()){
            for (int i = args.size(); i < init->arguments.size(); i++) {
                if(!init->arguments[i]->defaultValue) continue;
                aValue arg = symbols::create_value(init->arguments[i]->defaultValue, init->arguments[i]->type);
                args.push_back(arg);
            }
        }
        if(args.size() < init->minArgumentCount || args.size() > init->maxArgumentCount) throw utils::InvalidExpressionException(319, {typeName});
        callFunc(typeName, "__init__", args);
    }
    values[std::to_string(getUniqueId())] = s_ins;
    s_ins->set(false, true, false);
    return s_ins;
}

aValue CodeGen::emitSuper(const parser::aNode & node) {
    aValue obj = nullptr;
    std::string derived = " ";
    std::string base = " ";
    if(node->children.size() == 0 || values.count(node->children[0]->value)==0)
        if(values.count("self")==0) throw utils::InvalidExpressionException(352, {});
        else obj = values["self"];
    else
        if(values.count(node->children[0]->value) != 0) obj = values[node->children[0]->value];
        else throw utils::InvalidExpressionException(352, {});
    if(!obj->isObject()) throw utils::InvalidExpressionException(350, {});
    derived = obj->getTypeName();
    if(inhers[derived].size() == 0) throw utils::InvalidExpressionException(351, {});
    auto resolveBase = [&](const std::string& name) {
        if(std::find(inhers[derived].begin(), inhers[derived].end(), name) != inhers[derived].end()) base = name;
        else if(classes.count(name) == 0) throw utils::InvalidExpressionException(349, {name});
        else throw utils::InvalidExpressionException(361, {name, derived});
    };
    if(node->children.size() == 0 || (node->children.size() == 1 && values.count(node->children[0]->value)!=0))
        base = inhers[derived][0];
    else if (node->children.size() == 1 && values.count(node->children[0]->value)==0)
        resolveBase(node->children[0]->value);
    else resolveBase(node->children[1]->value);

    int inher_id = std::distance(inhers[derived].begin(), std::find(inhers[derived].begin(), inhers[derived].end(), base));

    llvm::Value* slot = builder.CreateStructGEP(types[derived], obj->getValue(), inher_id);
    llvm::Value* val = builder.CreateLoad(getPtr(), slot);
    symbols::aValue ret = symbols::create_value(val, base);
    ret->isSuper = true;
    return ret;
}

aValue CodeGen::emitPostfixExpression(aValue lhs, const parser::aNode& node) {
    if(node->kind != parser::AST_POSTFIX_EXPRESSION || node->children.size() == 1) return lhs;
    if(!lhs) lhs = emitExpression(node->children[0]);
    if (node->children[1]->value == ".") {
        std::pair<aValue, const parser::aNode&> pair = emitMemberAccess(node, lhs);
        return emitPostfixExpression(pair.first, pair.second);
    } else if (node->children[1]->value == "(") {
        llvm::Function* func = llvm::dyn_cast<llvm::Function>(lhs->getValue());
        if(!func) {
            std::vector<symbols::aValue> args;
            std::string argTypes;
            args.push_back(lhs);
            if (node->children.size() != 2)
                for (int i = 0; i < node->children[2]->children.size(); i++) {
                    args.push_back(emitExpression(node->children[2]->children[i]));
                    argTypes = argTypes + args.back()->getTypeName() + "@";
                }
            std::pair<std::string, std::string> optFunc = getOptFunc(lhs->getTypeName(), "(", argTypes);
            if (optFunc == std::make_pair<std::string, std::string>(".", "."))
                if ((optFunc = getOptFunc(lhs->getTypeName(), "(", "...")) == std::make_pair<std::string, std::string>(".", "."))
                    throw utils::InvalidExpressionException(328, {node->children[0]->value});
            return callFunc(optFunc.first, optFunc.second, args);
        }
        std::vector<llvm::Value*> args;
        std::vector<symbols::aValue> _args;
        Function* callee = functions[(std::string)func->getName()];
        bool nonStatic = func->getFunctionType()->getNumParams() > 0 && func->getArg(0)->getName().str() == "self";
        if(nonStatic) args.push_back(self);

        if(func->getName() == "System.args") {
            if(node->children.size() != 2) throw utils::InvalidExpressionException(320, {node->children[0]->value});
            args.push_back(getSystemArgsValue()->getValue());
            llvm::Value* call = builder.CreateCall(func, args);
            aValue result = symbols::create_value(call, lhs->getTypeName());
            values[std::to_string(getUniqueId())] = result;
            result->set(false, true, false);
            return result;
        }

        std::vector<symbols::aValue> extras;
        if(node->children.size() != 2)
            for(int i = 0; i < node->children[2]->children.size(); i++) {
                aValue arg = emitExpression(node->children[2]->children[i]);
                size_t index = i + (nonStatic?1:0);
                if (index < callee->arguments.size())
                    _args.push_back(cast(arg, callee->arguments[index]->type, callee->arguments[index]->genericMem));
                else if (callee->hasEllipsis)
                    extras.push_back(arg);
                else
                    throw utils::InvalidExpressionException(320, {node->children[0]->value});
                if (index < callee->arguments.size()) args.push_back(_args.back()->getValue());
            }
        if(args.size() < callee->arguments.size()){
            for (int i = args.size(); i < callee->arguments.size(); i++) {
                if(!callee->arguments[i]->defaultValue) continue;
                args.push_back(callee->arguments[i]->defaultValue);
            }
        }
        if(args.size() < callee->minArgumentCount || args.size() > callee->maxArgumentCount) throw utils::InvalidExpressionException(320, {node->children[0]->value});
        if (func->getName() == "Unsafe.syscall_C") {
            if (extras.size() % 2 != 0)
                throw utils::InvalidExpressionException(320, {"Unsafe.syscall_C expects type/value pairs"});
            for (size_t i = 0; i < extras.size(); i += 2) {
                if (extras[i]->getTypeName() != "long")
                    throw utils::InvalidExpressionException(320, {"Unsafe.syscall_C type descriptors must be long"});
            }
        }
        if(callee->hasEllipsis) args.push_back(packArgs(extras)->getValue());
        llvm::Value* call = builder.CreateCall(func, args);
        aValue result = symbols::create_value(call, lhs->getTypeName());
        values[std::to_string(getUniqueId())] = result;
        result->set(false, true, false);

        if (func->getName() == "Array.at" && nonStatic && !args.empty())
            guardElementBox(result, args[0]);
        return result;
    } else if (node->children[1]->value == "++" || node->children[1]->value == "--") {
        std::string type = lhs->getTypeName();

        if(lhs->isElementSlot()) return emitElementIncrement(lhs, node->children[1]->value == "++", false);
        if(!lhs->isVariable()) throw utils::InvalidExpressionException(331, {node->children[0]->value});
        if(!lhs->isNumeric()) throw utils::InvalidExpressionException(403, {node->children[0]->value});
        bool isInteger = isIntegerTypeName(type);
        aValue previous = symbols::create_value(lhs->getValue(), type);
        if(node->children[1]->value == "++") {
            builder.CreateStore(
                isInteger?builder.CreateAdd(lhs->getValue(), llvm::ConstantInt::get(lhs->getValue()->getType(), 1)):
                builder.CreateFAdd(lhs->getValue(), llvm::ConstantFP::get(lhs->getValue()->getType(), 1.0)),
                lhs->getVariable(), lhs->isVolatile()
            );
        } else {
            builder.CreateStore(
                isInteger?builder.CreateSub(lhs->getValue(), llvm::ConstantInt::get(lhs->getValue()->getType(), 1)):
                builder.CreateFSub(lhs->getValue(), llvm::ConstantFP::get(lhs->getValue()->getType(), 1.0)),
                lhs->getVariable(), lhs->isVolatile()
            );
        }
        return previous;
    } else if (node->children[1]->value == "[") {
        if (node->children.size() == 2) throw utils::InvalidExpressionException(318, {});
        aValue val = emitExpression(node->children[2]);
        std::pair<std::string, std::string> opt = getOptFunc(lhs->getTypeName(), val->getTypeName(), node->children[1]->value);

        bool containerSubscript = false;
        if(opt == std::make_pair<std::string, std::string>(".", ".")
           && val->isNumeric() && funcExists(lhs->getTypeName(), "__element_at")) {
            opt = std::make_pair(lhs->getTypeName(), std::string("__element_at"));
            containerSubscript = true;
        }
        if(opt != std::make_pair<std::string, std::string>(".", ".")) {
            aValue self = cast(lhs, opt.first, {});
            aValue index = containerSubscript? cast(val, "int", {}) : val;
            aValue ret = callFunc(opt.first, opt.second, {lhs, val});

            if(opt.first == "String" && ret->getTypeName() == "char") {

                guardStringElement(lhs, val);
                ret->setStringSlot(lhs->getValue(), val->getValue());
            }
            if(containerSubscript && ret->getTypeName() == "Generic") {
                ret->setContainerElementSlot(self->getValue(), index->getValue());
                guardContainerElementBox(ret, self->getValue(), opt.first);
            }
            if(opt.first == "Array" && ret->getTypeName() == "Generic") {
                ret->setElementSlot(lhs->getValue(), val->getValue());

                guardElementBox(ret);
            }
            return ret;
        } else throw utils::InvalidExpressionException(326, {node->children[1]->value});
    }
    return nullptr;
}

std::pair <aValue, const parser::aNode & > CodeGen::emitMemberAccess(const parser::aNode & node, aValue lhs) {
    if(lhs->notNull() && lhs->isObject()) {
        aValue obj = lhs;
        std::string recog = values.count(node->children[0]->value) >0 &&values[node->children[0]->value]->id == obj->id?node->children[0]->value:"<TEMP>";
        std::string memberName = node->children[2]->value;
        if (!obj->isSuper && memberName == "init" || !obj->isSuper && memberName == "del") throw utils::InvalidExpressionException(338, {obj->getTypeName()});
        std::string typeName = obj->getTypeName();
        aValue ret;
        self = obj->getValue();
        if (isSubclassOf(typeName, "Generic")) {
            if(std::find(obj->genericMem.begin(), obj->genericMem.end(), memberName) == obj->genericMem.end()) throw utils::InvalidExpressionException(339, {memberName, recog});
            std::vector<std::string> availableTypes = {};
            for (const auto & [className, classvector] : classes) availableTypes.push_back(className);
            for(auto & gen : obj->genericMem) {
                auto temp = availableTypes;
                for(auto & type : temp) {
                    bool notFound = true;
                    for(auto & mem : classes[type]) {
                        if(gen == mem->name && (mem->access == PUBLIC)) { notFound = false; break; }
                    }
                    if(notFound) availableTypes.erase(std::remove(availableTypes.begin(), availableTypes.end(), type), availableTypes.end());
                }
            }
            if(availableTypes.size() == 0) throw utils::InvalidExpressionException(329, {recog});

            llvm::Value* generic = allocGcObject(builder, module.get(), types["Generic"], getPtr(), DL);
            llvm::BasicBlock* unreachableBB = llvm::BasicBlock::Create(context, getLabel(), builder.GetInsertBlock()->getParent());
            llvm::BasicBlock* mergeBB = llvm::BasicBlock::Create(context, getLabel(), builder.GetInsertBlock()->getParent());
            llvm::IRBuilder<> tempBuilder(unreachableBB);
            tempBuilder.CreateUnreachable();
            llvm::SwitchInst* switchInst = builder.CreateSwitch(
                builder.CreateLoad(llvm::Type::getInt64Ty(context), builder.CreateStructGEP(types[typeName], obj->getValue(), 0)),
                unreachableBB, availableTypes.size()
            );
            for(auto& type : availableTypes) {
                llvm::BasicBlock* caseBlock = llvm::BasicBlock::Create(context, getLabel(), builder.GetInsertBlock()->getParent());
                switchInst->addCase(llvm::dyn_cast<llvm::ConstantInt>(module->getGlobalVariable("Types."+type)->getInitializer()), caseBlock);
                builder.SetInsertPoint(caseBlock);
                symbols::aValue objTMP = obj;

                self = builder.CreateLoad(getPtr(), builder.CreateStructGEP(types["Generic"], obj->getValue(), 1));
                obj = symbols::create_value(self, type);
                typeName=type;
                for(auto& mem : classes[typeName]) {
                    if(mem->name == memberName) {
                        if(mem->from != 0) {
                            std::string declaringType = resolveMemberOrigin(typeName, mem).first;
                            self = baseSubobject(self, typeName, declaringType);
                            typeName = declaringType;
                        }
                        llvm::Value* nullJudge = builder.CreateIsNotNull(self);
                        llvm::BasicBlock* accessBlock = llvm::BasicBlock::Create(context, getLabel(), builder.GetInsertBlock()->getParent());
                        if(!(mem->type == FUNCTION && mem->selfMayBeNull)) {
                            llvm::BasicBlock* throwBlock = llvm::BasicBlock::Create(context, getLabel(), builder.GetInsertBlock()->getParent());
                            builder.CreateCondBr(nullJudge, accessBlock, throwBlock);
                            builder.SetInsertPoint(throwBlock);
                            emitRuntimeThrow("cannot access \"" + memberName + "\" of a null " + typeName, "NullPointerException");
                        } else {
                            builder.CreateBr(accessBlock);
                        }
                        builder.SetInsertPoint(accessBlock);
                        if(mem->type == VARIABLE) {
                            llvm::Value* gep = builder.CreateStructGEP(types[typeName], self, mem->varIndex);
                            builder.CreateStore(module->getGlobalVariable("Types."+type)->getInitializer(), builder.CreateStructGEP(types["Generic"], generic, 0));
                            builder.CreateStore(gep, builder.CreateStructGEP(types["Generic"], generic, 1));
                        } else if(mem->type == FUNCTION) {
                            llvm::Value* retv = module->getFunction(typeName+"."+mem->name);
                            builder.CreateStore(module->getGlobalVariable("Types."+type)->getInitializer(), builder.CreateStructGEP(types["Generic"], generic, 0));
                            builder.CreateStore(retv, builder.CreateStructGEP(types["Generic"], generic, 1));
                        }
                        ret = symbols::create_value(generic, "Generic");
                        ret->set(false, true, false);
                        break;
                    }
                }
                obj = objTMP;
                self = obj->getValue();
                builder.CreateBr(mergeBB);
            }
            {
                ret->isMember = true;
                builder.SetInsertPoint(mergeBB);
                return {ret, std::move(node->children[2])};
            }
        }
        for(auto& mem : classes[typeName]) {
            if(mem->name == memberName) {

                std::string declaringType = mem->from != 0? resolveMemberOrigin(typeName, mem).first : typeName;
                if(mem->access >= STATIC) throw utils::InvalidExpressionException(348, {memberName, recog});
                if(mem->access == PRIVATE && currentClass != declaringType) throw utils::InvalidExpressionException(342, {node->children[2]->value, recog});
                if(mem->access == SHARED && mainClassNames.classNames[currentClass].package != mainClassNames.classNames[declaringType].package) throw utils::InvalidExpressionException(346, {node->children[2]->value, recog});
                if(mem->access == PROTECTED && !isSubclassOf(currentClass, declaringType)) throw utils::InvalidExpressionException(344, {node->children[2]->value, recog});

                bool trapOnNullReceiver = !(mem->type == FUNCTION && mem->selfMayBeNull);

                llvm::BasicBlock* accessBlock = llvm::BasicBlock::Create(context, getLabel(), builder.GetInsertBlock()->getParent());
                if(trapOnNullReceiver) {
                    llvm::BasicBlock* throwBlock = llvm::BasicBlock::Create(context, getLabel(), builder.GetInsertBlock()->getParent());
                    builder.CreateCondBr(builder.CreateIsNotNull(self), accessBlock, throwBlock);
                    builder.SetInsertPoint(throwBlock);
                    emitRuntimeThrow("cannot access \"" + memberName + "\" of a null " + typeName, "NullPointerException");
                } else {

                    builder.CreateBr(accessBlock);
                }
                builder.SetInsertPoint(accessBlock);
                if(mem->from != 0) {
                    self = baseSubobject(self, typeName, declaringType);
                    typeName = declaringType;
                }
                if(mem->type == VARIABLE) {
                    llvm::Value* gep = builder.CreateStructGEP(types[typeName], self, mem->varIndex);
                    ret = symbols::create_value(gep, mem->typeName);
                    ret->genericMem = mem->genericMem;
                    ret->set(true, mem->isConstant, mem->isVolatile);
                } else if(mem->type == FUNCTION) {
                    ret = symbols::create_value(module->getFunction(typeName+"."+mem->name), functions[typeName+"."+mem->name]->returnType);
                }
                break;
            }
        }
        if(!ret) throw utils::InvalidExpressionException(357, {node->children[2]->value, recog});
        else {
            ret->isMember = true;
            return {ret, std::move(node->children[2])};
        }
    } else {
        if(classes.count(node->children[0]->value) == 0) throw utils::InvalidExpressionException(354, {node->children[0]->value});
        std::string typeName = node->children[0]->value;
        std::string memberName = node->children[2]->value;
        aValue ret;
        for(auto& mem : classes[typeName]) {
            if(mem->name == memberName) {
                if(mem->from != 0) typeName = resolveMemberOrigin(typeName, mem).first;
                if(mem->access < STATIC) throw utils::InvalidExpressionException(340, {memberName, typeName});
                if(mem->access == STATIC_PRIVATE && currentClass != typeName) throw utils::InvalidExpressionException(341, {node->children[2]->value, typeName});
                if(mem->access == STATIC_SHARED && mainClassNames.classNames[currentClass].package != mainClassNames.classNames[typeName].package) throw utils::InvalidExpressionException(345, {node->children[2]->value, typeName});
                if(mem->access == STATIC_PROTECTED && !isSubclassOf(currentClass, typeName)) throw utils::InvalidExpressionException(343, {node->children[2]->value, typeName});
                if(mem->type == VARIABLE){
                    llvm::Value* globalValue = module->getGlobalVariable(typeName+"."+mem->name);
                    ret = symbols::create_value(globalValue, mem->typeName);
                    ret->genericMem = mem->genericMem;
                    ret->set(true, mem->isConstant, mem->isVolatile);
                } else if(mem->type == FUNCTION) {
                    ret = symbols::create_value(module->getFunction(typeName+"."+mem->name), functions[typeName+"."+mem->name]->returnType);
                }
                break;
            }
        }
        if(!ret) throw utils::InvalidExpressionException(357, {node->children[2]->value, node->children[0]->value});
        else {
            ret->isMember = true;
            return {ret, std::move(node->children[2])};
        }
    }
}

aValue CodeGen::emitUnaryExpression(const parser::aNode & node) {
    if(node->children[0]->value == "+" || node->children[0]->value == "-") {
        aValue val = emitExpression(node->children[1]);
        if(getOptFunc(val->getTypeName(), node->children[0]->value) != std::make_pair<std::string, std::string>(".", ".")) {
            std::pair<std::string, std::string> opt = getOptFunc(val->getTypeName(), node->children[0]->value);
            return callFunc(opt.first, opt.second, {val});
        }
        if(!val->isNumeric()) throw utils::InvalidExpressionException(403, {node->children[1]->value});
        if(node->children[0]->value == "+") return val;
        else {

            bool isInteger = isIntegerTypeName(val->getTypeName());
            llvm::Value* neg = isInteger? builder.CreateNeg(val->getValue()) : builder.CreateFNeg(val->getValue());
            aValue ret = symbols::create_value(neg, val->getTypeName());
            return ret;
        }
    } else if(node->children[0]->value == "!") {
        aValue val = emitExpression(node->children[1]);
        if(getOptFunc(val->getTypeName(), node->children[0]->value) != std::make_pair<std::string, std::string>(".", ".")) {
            std::pair<std::string, std::string> opt = getOptFunc(val->getTypeName(), node->children[0]->value);
            return callFunc(opt.first, opt.second, {val});
        }
        aValue ret = symbols::create_value(builder.CreateNot(cast(val, "bool", {})->getValue()), "bool");
        return ret;
    } else if(node->children[0]->value == "~") {
        aValue val = emitExpression(node->children[1]);
        if(getOptFunc(val->getTypeName(), node->children[0]->value) != std::make_pair<std::string, std::string>(".", ".")) {
            std::pair<std::string, std::string> opt = getOptFunc(val->getTypeName(), node->children[0]->value);
            return callFunc(opt.first, opt.second, {val});
        }
        if(!val->isNumeric()) throw utils::InvalidExpressionException(403, {node->children[1]->value});

        if(val->getTypeName() == "float" || val->getTypeName() == "double")
            throw utils::InvalidExpressionException(408, {node->children[0]->value});
        llvm::Value* neg = builder.CreateNot(val->getValue());
        aValue ret = symbols::create_value(neg, val->getTypeName());
        return ret;
    } else if(node->children[0]->value == "++" || node->children[0]->value == "--") {
        aValue val = emitExpression(node->children[1]);
        if(getOptFunc(val->getTypeName(), node->children[0]->value) != std::make_pair<std::string, std::string>(".", ".")) {
            std::pair<std::string, std::string> opt = getOptFunc(val->getTypeName(), node->children[0]->value);
            return callFunc(opt.first, opt.second, {val});
        }
        std::string type = val->getTypeName();

        if(val->isElementSlot()) return emitElementIncrement(val, node->children[0]->value == "++", true);
        if(!val->isVariable()) throw utils::InvalidExpressionException(331, {node->children[0]->value});
        if(!val->isNumeric()) throw utils::InvalidExpressionException(403, {node->children[0]->value});
        bool isInteger = isIntegerTypeName(type);

        llvm::Value* value = nullptr;
        if(node->children[0]->value == "++") {
            value = isInteger?builder.CreateAdd(val->getValue(), llvm::ConstantInt::get(val->getValue()->getType(), 1)):
                builder.CreateFAdd(val->getValue(), llvm::ConstantFP::get(val->getValue()->getType(), 1.0));
        } else {
            value = isInteger?builder.CreateSub(val->getValue(), llvm::ConstantInt::get(val->getValue()->getType(), 1)):
                builder.CreateFSub(val->getValue(), llvm::ConstantFP::get(val->getValue()->getType(), 1.0));
        }
        builder.CreateStore(value, val->getVariable(), val->isVolatile());
        aValue ret = symbols::create_value(value, val->getTypeName());
        return ret;
    }
    throw utils::InvalidExpressionException(326, {node->children[0]->value});
}

aValue CodeGen::emitCastExpression(const parser::aNode& node) {
    return cast(emitExpression(node->children[1]), getTypeStr(node->children[0]), templateObjects);
}

aValue CodeGen::emitMultiplicativeExpression(const parser::aNode & node) {
    aValue left = emitExpression(node->children[0]);
    aValue right = emitExpression(node->children[2]);
    if(getOptFunc(left->getTypeName(), right->getTypeName(), node->children[1]->value) != std::make_pair<std::string, std::string>(".", ".")) {
        std::pair<std::string, std::string> opt = getOptFunc(left->getTypeName(), right->getTypeName(), node->children[1]->value);
        aValue param = left, source = right;
        aValue flag = nullptr;
        if(opt.first == left->getTypeName()) { param = right; source = left; flag = symbols::create_value(llvm::ConstantInt::get(llvm::Type::getInt32Ty(context), 0), "int"); }
        else flag = symbols::create_value(llvm::ConstantInt::get(llvm::Type::getInt32Ty(context), 1), "int");
        if(node->children[1]->value == "*") return callFunc(opt.first, opt.second, {source, param});
        return callFunc(opt.first, opt.second, {source, param, flag});
    }
    if(!left->isNumeric() || !right->isNumeric()) throw utils::InvalidExpressionException(404, {node->children[0]->value, node->children[1]->value, node->children[2]->value});
    bool isInteger = isIntegerTypeName(left->getTypeName()) && isIntegerTypeName(right->getTypeName());
    std::string type = getNumericTypeStr(std::max(getNumericType(left->getTypeName()), getNumericType(right->getTypeName())));
    aValue ret = nullptr;
    if(node->children[1]->value == "*") {
        ret = symbols::create_value(isInteger? builder.CreateMul(cast(left, type, {})->getValue(), cast(right, type, {})->getValue()): builder.CreateFMul(cast(left, type, {})->getValue(), cast(right, type, {})->getValue()), type);
    } else if(node->children[1]->value == "/") {
        if(node->children[2]->value == "0") compilation_warning(errorFile(node->children[2].get()), node->children[2]->line, node->children[2]->column, 314, {});
        llvm::Value* lhsValue = cast(left, type, {})->getValue();
        llvm::Value* rhsValue = cast(right, type, {})->getValue();

        if(isInteger) emitDivisionGuard("division", lhsValue, rhsValue);
        ret = symbols::create_value(isInteger? builder.CreateSDiv(lhsValue, rhsValue) : builder.CreateFDiv(lhsValue, rhsValue), type);
    } else {
        if(node->children[2]->value == "0") compilation_warning(errorFile(node->children[2].get()), node->children[2]->line, node->children[2]->column, 314, {});
        llvm::Value* lhsValue = cast(left, type, {})->getValue();
        llvm::Value* rhsValue = cast(right, type, {})->getValue();

        if(isInteger) emitDivisionGuard("remainder", lhsValue, rhsValue);
        ret = symbols::create_value(isInteger? builder.CreateSRem(lhsValue, rhsValue) : builder.CreateFRem(lhsValue, rhsValue), type);
    }
    return ret;
}

aValue CodeGen::emitAdditiveExpression(const parser::aNode & node) {
    aValue left = emitExpression(node->children[0]);
    aValue right = emitExpression(node->children[2]);
    if(getOptFunc(left->getTypeName(), right->getTypeName(), node->children[1]->value) != std::make_pair<std::string, std::string>(".", ".")) {
        std::pair<std::string, std::string> opt = getOptFunc(left->getTypeName(), right->getTypeName(), node->children[1]->value);
        aValue param = left, source = right;
        aValue flag = nullptr;
        if(opt.first == left->getTypeName()) { param = right; source = left; flag = symbols::create_value(llvm::ConstantInt::get(llvm::Type::getInt32Ty(context), 0), "int"); }
        else flag = symbols::create_value(llvm::ConstantInt::get(llvm::Type::getInt32Ty(context), 1), "int");
        if(node->children[1]->value == "+") return callFunc(opt.first, opt.second, {source, param});
        return callFunc(opt.first, opt.second, {source, param, flag});
    }
    if(!left->isNumeric() || !right->isNumeric()) throw utils::InvalidExpressionException(404, {node->children[0]->value, node->children[1]->value, node->children[2]->value});
    bool isInteger = isIntegerTypeName(left->getTypeName()) && isIntegerTypeName(right->getTypeName());
    std::string type = getNumericTypeStr(std::max(getNumericType(left->getTypeName()), getNumericType(right->getTypeName())));
    aValue ret = nullptr;
    if(node->children[1]->value == "+") {
        ret = symbols::create_value(isInteger? builder.CreateAdd(cast(left, type, {})->getValue(), cast(right, type, {})->getValue()): builder.CreateFAdd(cast(left, type, {})->getValue(), cast(right, type, {})->getValue()), type);
    } else {
        ret = symbols::create_value(isInteger? builder.CreateSub(cast(left, type, {})->getValue(), cast(right, type, {})->getValue()): builder.CreateFSub(cast(left, type, {})->getValue(), cast(right, type, {})->getValue()), type);
    }
    return ret;
}

aValue CodeGen::emitShiftExpression(const parser::aNode & node) {
    aValue left = emitExpression(node->children[0]);
    aValue right = emitExpression(node->children[2]);
    if(getOptFunc(left->getTypeName(), right->getTypeName(), node->children[1]->value) != std::make_pair<std::string, std::string>(".", ".")) {
        std::pair<std::string, std::string> opt = getOptFunc(left->getTypeName(), right->getTypeName(), node->children[1]->value);
        aValue param = left, source = right;
        aValue flag = nullptr;
        if(opt.first == left->getTypeName()) { param = right; source = left; flag = symbols::create_value(llvm::ConstantInt::get(llvm::Type::getInt32Ty(context), 0), "int"); }
        else flag = symbols::create_value(llvm::ConstantInt::get(llvm::Type::getInt32Ty(context), 1), "int");
        return callFunc(opt.first, opt.second, {source, param, flag});
    }
    if(!left->isNumeric() || !right->isNumeric()) throw utils::InvalidExpressionException(404, {node->children[0]->value, node->children[1]->value, node->children[2]->value});
    bool isInteger = isIntegerTypeName(left->getTypeName()) && isIntegerTypeName(right->getTypeName());
    if(!isInteger) throw utils::InvalidExpressionException(406, {node->children[0]->value, node->children[1]->value, node->children[2]->value});
    std::string type = getNumericTypeStr(std::max(getNumericType(left->getTypeName()), getNumericType(right->getTypeName())));
    aValue ret = nullptr;
    llvm::Value* lhsValue = cast(left, type, {})->getValue();
    llvm::Value* amountValue = cast(right, type, {})->getValue();

    emitShiftGuard(lhsValue, amountValue);
    if(node->children[1]->value == "<<") ret = symbols::create_value(builder.CreateShl(lhsValue, amountValue), type);

    else ret = symbols::create_value(builder.CreateAShr(lhsValue, amountValue), type);
    return ret;
}

aValue CodeGen::emitRelationalExpression(const parser::aNode & node) {
    aValue left = emitExpression(node->children[0]);
    aValue right = emitExpression(node->children[2]);
    if(getOptFunc(left->getTypeName(), right->getTypeName(), node->children[1]->value) != std::make_pair<std::string, std::string>(".", ".")) {
        std::pair<std::string, std::string> opt = getOptFunc(left->getTypeName(), right->getTypeName(), node->children[1]->value);
        aValue param = left, source = right;
        aValue flag = nullptr;
        if(opt.first == left->getTypeName()) { param = right; source = left; flag = symbols::create_value(llvm::ConstantInt::get(llvm::Type::getInt32Ty(context), 0), "int"); }
        else flag = symbols::create_value(llvm::ConstantInt::get(llvm::Type::getInt32Ty(context), 1), "int");
        return callFunc(opt.first, opt.second, {source, param, flag});
    }
    if(!left->isNumeric() || !right->isNumeric()) throw utils::InvalidExpressionException(404, {node->children[0]->value, node->children[1]->value, node->children[2]->value});
    bool isInteger = isIntegerTypeName(left->getTypeName()) && isIntegerTypeName(right->getTypeName());
    std::string type = getNumericTypeStr(std::max(getNumericType(left->getTypeName()), getNumericType(right->getTypeName())));
    aValue ret = nullptr;
    if(node->children[1]->value == "<") ret = symbols::create_value(isInteger? builder.CreateICmpSLT(cast(left, type, {})->getValue(), cast(right, type, {})->getValue()): builder.CreateFCmpOLT(cast(left, type, {})->getValue(), cast(right, type, {})->getValue()), "bool");
    else if(node->children[1]->value == ">") ret = symbols::create_value(isInteger? builder.CreateICmpSGT(cast(left, type, {})->getValue(), cast(right, type, {})->getValue()): builder.CreateFCmpOGT(cast(left, type, {})->getValue(), cast(right, type, {})->getValue()), "bool");
    else if(node->children[1]->value == "<=") ret = symbols::create_value(isInteger? builder.CreateICmpSLE(cast(left, type, {})->getValue(), cast(right, type, {})->getValue()): builder.CreateFCmpOLE(cast(left, type, {})->getValue(), cast(right, type, {})->getValue()), "bool");
    else ret = symbols::create_value(isInteger? builder.CreateICmpSGE(cast(left, type, {})->getValue(), cast(right, type, {})->getValue()): builder.CreateFCmpOGE(cast(left, type, {})->getValue(), cast(right, type, {})->getValue()), "bool");
    return ret;
}

aValue CodeGen::emitBoxedEquality(aValue boxed, aValue plain, bool isEqual) {
    const std::vector<std::string> numericTypes = {"int", "long", "short", "char", "byte", "bool", "float", "double"};
    llvm::Value* box = boxed->getValue();
    if (box->getType() != getPtr()) box = builder.CreateBitCast(box, getPtr());
    llvm::Value* hash = builder.CreateLoad(llvm::Type::getInt64Ty(context),
                                           builder.CreateStructGEP(types["Generic"], box, 0));
    llvm::Value* dataPtr = builder.CreateLoad(getPtr(), builder.CreateStructGEP(types["Generic"], box, 1));

    llvm::Function* parent = builder.GetInsertBlock()->getParent();
    llvm::BasicBlock* defaultBlock = llvm::BasicBlock::Create(context, getLabel(), parent);
    llvm::BasicBlock* mergeBlock = llvm::BasicBlock::Create(context, getLabel(), parent);
    llvm::SwitchInst* switchInst = builder.CreateSwitch(hash, defaultBlock, numericTypes.size());

    std::vector<std::pair<llvm::BasicBlock*, llvm::Value*>> incoming;
    for (const auto& typeName : numericTypes) {
        llvm::GlobalVariable* typeGlobal = module->getGlobalVariable("Types." + typeName);
        if (!typeGlobal) continue;
        auto* caseHash = llvm::dyn_cast<llvm::ConstantInt>(typeGlobal->getInitializer());
        if (!caseHash) continue;
        llvm::BasicBlock* caseBlock = llvm::BasicBlock::Create(context, getLabel(), parent);
        switchInst->addCase(caseHash, caseBlock);
        builder.SetInsertPoint(caseBlock);
        llvm::Type* valueType = getType(typeName);
        llvm::Value* stored = builder.CreateLoad(valueType, dataPtr);
        llvm::Value* operand = plain->getValue();
        if (operand->getType() != valueType) operand = cast(plain, typeName, {})->getValue();
        llvm::Value* equal = valueType->isFloatingPointTy()?
            builder.CreateFCmpOEQ(stored, operand) : builder.CreateICmpEQ(stored, operand);
        builder.CreateBr(mergeBlock);
        incoming.push_back({caseBlock, equal});
    }

    builder.SetInsertPoint(defaultBlock);
    builder.CreateBr(mergeBlock);

    builder.SetInsertPoint(mergeBlock);
    llvm::PHINode* result = builder.CreatePHI(llvm::Type::getInt1Ty(context), incoming.size() + 1);
    result->addIncoming(llvm::ConstantInt::getFalse(context), defaultBlock);
    for (auto& [block, value] : incoming) result->addIncoming(value, block);
    if (!isEqual) return symbols::create_value(builder.CreateXor(result, llvm::ConstantInt::getTrue(context)), "bool");
    return symbols::create_value(result, "bool");
}

aValue CodeGen::emitGenericEquality(aValue left, aValue right, bool isEqual) {
    const std::vector<std::string> numericTypes = {"int", "long", "short", "char", "byte", "bool", "float", "double"};
    auto asPtr = [&](llvm::Value* value) {
        return value->getType() == getPtr()? value : builder.CreateBitCast(value, getPtr());
    };
    llvm::Value* leftBox = asPtr(left->getValue());
    llvm::Value* rightBox = asPtr(right->getValue());
    llvm::Value* leftHash = builder.CreateLoad(llvm::Type::getInt64Ty(context), builder.CreateStructGEP(types["Generic"], leftBox, 0));
    llvm::Value* rightHash = builder.CreateLoad(llvm::Type::getInt64Ty(context), builder.CreateStructGEP(types["Generic"], rightBox, 0));
    llvm::Value* leftData = builder.CreateLoad(getPtr(), builder.CreateStructGEP(types["Generic"], leftBox, 1));
    llvm::Value* rightData = builder.CreateLoad(getPtr(), builder.CreateStructGEP(types["Generic"], rightBox, 1));

    llvm::Function* parent = builder.GetInsertBlock()->getParent();
    llvm::BasicBlock* compareBlock = llvm::BasicBlock::Create(context, getLabel(), parent);
    llvm::BasicBlock* differentBlock = llvm::BasicBlock::Create(context, getLabel(), parent);
    llvm::BasicBlock* objectBlock = llvm::BasicBlock::Create(context, getLabel(), parent);
    llvm::BasicBlock* mergeBlock = llvm::BasicBlock::Create(context, getLabel(), parent);

    builder.CreateCondBr(builder.CreateICmpEQ(leftHash, rightHash), compareBlock, differentBlock);

    builder.SetInsertPoint(compareBlock);
    llvm::SwitchInst* switchInst = builder.CreateSwitch(leftHash, objectBlock, numericTypes.size());
    std::vector<std::pair<llvm::BasicBlock*, llvm::Value*>> incoming;
    for (const auto& typeName : numericTypes) {
        llvm::GlobalVariable* typeGlobal = module->getGlobalVariable("Types." + typeName);
        if (!typeGlobal) continue;
        auto* caseHash = llvm::dyn_cast<llvm::ConstantInt>(typeGlobal->getInitializer());
        if (!caseHash) continue;
        llvm::BasicBlock* caseBlock = llvm::BasicBlock::Create(context, getLabel(), parent);
        switchInst->addCase(caseHash, caseBlock);
        builder.SetInsertPoint(caseBlock);
        llvm::Type* valueType = getType(typeName);
        llvm::Value* leftValue = builder.CreateLoad(valueType, leftData);
        llvm::Value* rightValue = builder.CreateLoad(valueType, rightData);
        llvm::Value* equal = valueType->isFloatingPointTy()?
            builder.CreateFCmpOEQ(leftValue, rightValue) : builder.CreateICmpEQ(leftValue, rightValue);
        builder.CreateBr(mergeBlock);
        incoming.push_back({caseBlock, equal});
    }

    for (const auto& [className, members] : classes) {
        if (className == "Generic" || className == "Refer") continue;
        if (types.count(className) == 0 || !types[className]->isSized()) continue;
        llvm::GlobalVariable* typeGlobal = module->getGlobalVariable("Types." + className);
        if (!typeGlobal) continue;
        auto* caseHash = llvm::dyn_cast<llvm::ConstantInt>(typeGlobal->getInitializer());
        if (!caseHash) continue;
        llvm::BasicBlock* caseBlock = llvm::BasicBlock::Create(context, getLabel(), parent);
        switchInst->addCase(caseHash, caseBlock);
        builder.SetInsertPoint(caseBlock);
        auto opt = getOptFunc(className, className, "==");
        llvm::Value* equal = nullptr;
        if (opt.first != ".") {
            aValue leftInstance = symbols::create_value(leftData, className);
            leftInstance->set(false, true, false);
            aValue rightInstance = symbols::create_value(rightData, className);
            rightInstance->set(false, true, false);
            equal = cast(callFunc(opt.first, opt.second, {leftInstance, rightInstance}), "bool", {})->getValue();
        } else {

            llvm::FunctionType* memcmpType = llvm::FunctionType::get(builder.getInt32Ty(), {getPtr(), getPtr(), builder.getInt64Ty()}, false);
            llvm::Function* memcmpFn = llvm::cast<llvm::Function>(module->getOrInsertFunction("memcmp", memcmpType).getCallee());
            llvm::Value* diff = builder.CreateCall(memcmpFn, {leftData, rightData, builder.getInt64(DL.getTypeAllocSize(types[className]))});
            equal = builder.CreateICmpEQ(diff, builder.getInt32(0));
        }
        builder.CreateBr(mergeBlock);
        incoming.push_back({caseBlock, equal});
    }

    builder.SetInsertPoint(objectBlock);
    llvm::Value* sameCell = builder.CreateICmpEQ(leftData, rightData);
    builder.CreateBr(mergeBlock);
    incoming.push_back({objectBlock, sameCell});

    builder.SetInsertPoint(differentBlock);
    builder.CreateBr(mergeBlock);

    builder.SetInsertPoint(mergeBlock);
    llvm::PHINode* result = builder.CreatePHI(llvm::Type::getInt1Ty(context), incoming.size() + 1);
    result->addIncoming(llvm::ConstantInt::getFalse(context), differentBlock);
    for (auto& [block, value] : incoming) result->addIncoming(value, block);
    if (!isEqual) return symbols::create_value(builder.CreateXor(result, llvm::ConstantInt::getTrue(context)), "bool");
    return symbols::create_value(result, "bool");
}

aValue CodeGen::emitEqualityExpression(const parser::aNode & node) {
    aValue left = emitExpression(node->children[0]);
    aValue right = emitExpression(node->children[2]);
    if(getOptFunc(left->getTypeName(), right->getTypeName(), node->children[1]->value) != std::make_pair<std::string, std::string>(".", ".")) {
        std::pair<std::string, std::string> opt = getOptFunc(left->getTypeName(), right->getTypeName(), node->children[1]->value);
        aValue param = left, source = right;
        aValue flag = nullptr;
        if(opt.first == left->getTypeName()) { param = right; source = left; flag = symbols::create_value(llvm::ConstantInt::get(llvm::Type::getInt32Ty(context), 0), "int"); }
        else flag = symbols::create_value(llvm::ConstantInt::get(llvm::Type::getInt32Ty(context), 1), "int");
        return callFunc(opt.first, opt.second, {source, param});
    }
    if(!left->isSimple() || !right->isSimple()) {

        bool isEq = node->children[1]->value == "==";
        if(left->getTypeName() == "null" && right->getTypeName() == "null")
            return symbols::create_value(llvm::ConstantInt::get(llvm::Type::getInt1Ty(context), isEq?1:0, true), "bool");
        aValue object = nullptr;
        if(left->getTypeName() == "null" && right->isObject() && classes.count(right->getTypeName()) > 0) object = right;
        else if(right->getTypeName() == "null" && left->isObject() && classes.count(left->getTypeName()) > 0) object = left;
        if(object) {
            llvm::Value* ptr = object->getValue();
            if(ptr->getType() != getPtr()) ptr = builder.CreateBitCast(ptr, getPtr());
            llvm::Constant* nullPtr = llvm::ConstantPointerNull::get((llvm::PointerType*)getPtr());
            return symbols::create_value(isEq? builder.CreateICmpEQ(ptr, nullPtr) : builder.CreateICmpNE(ptr, nullPtr), "bool");
        }

        if(isSubclassOf(left->getTypeName(), "Generic") && isSubclassOf(right->getTypeName(), "Generic"))
            return emitGenericEquality(left, right, isEq);

        if(isSubclassOf(left->getTypeName(), "Generic") != isSubclassOf(right->getTypeName(), "Generic")) {
            aValue boxed = isSubclassOf(left->getTypeName(), "Generic")? left : right;
            aValue plain = isSubclassOf(left->getTypeName(), "Generic")? right : left;
            if(plain->isNumeric()) return emitBoxedEquality(boxed, plain, isEq);
        }
        if(canCast(left->getTypeName(), "long", {}) && canCast(right->getTypeName(), "long", {})) {
            llvm::Value* l = cast(left, "long", {})->getValue();
            llvm::Value* r = cast(right, "long", {})->getValue();
            return symbols::create_value(isEq? builder.CreateICmpEQ(l, r) : builder.CreateICmpNE(l, r), "bool");
        }
        if(canCast(left->getTypeName(), "double", {}) && canCast(right->getTypeName(), "double", {})) {
            llvm::Value* l = cast(left, "double", {})->getValue();
            llvm::Value* r = cast(right, "double", {})->getValue();
            return symbols::create_value(isEq? builder.CreateFCmpOEQ(l, r) : builder.CreateFCmpUNE(l, r), "bool");
        }
        throw utils::InvalidExpressionException(404, {node->children[0]->value, node->children[1]->value, node->children[2]->value});
    }
    bool isInteger = isIntegerTypeName(left->getTypeName()) && isIntegerTypeName(right->getTypeName());
    std::string type = getNumericTypeStr(std::max(getNumericType(left->getTypeName()), getNumericType(right->getTypeName())));
    aValue ret = nullptr;

    if(node->children[1]->value == "==") ret = symbols::create_value(isInteger? builder.CreateICmpEQ(cast(left, type, {})->getValue(), cast(right, type, {})->getValue()): builder.CreateFCmpOEQ(cast(left, type, {})->getValue(), cast(right, type, {})->getValue()), "bool");

    else ret = symbols::create_value(isInteger? builder.CreateICmpNE(cast(left, type, {})->getValue(), cast(right, type, {})->getValue()): builder.CreateFCmpUNE(cast(left, type, {})->getValue(), cast(right, type, {})->getValue()), "bool");
    return ret;
}

aValue CodeGen::emitAndExpression(const parser::aNode & node) {
    aValue left = emitExpression(node->children[0]);
    aValue right = emitExpression(node->children[2]);
    if(getOptFunc(left->getTypeName(), right->getTypeName(), node->children[1]->value) != std::make_pair<std::string, std::string>(".", ".")) {
        std::pair<std::string, std::string> opt = getOptFunc(left->getTypeName(), right->getTypeName(), node->children[1]->value);
        aValue param = left, source = right;
        aValue flag = nullptr;
        if(opt.first == left->getTypeName()) { param = right; source = left; flag = symbols::create_value(llvm::ConstantInt::get(llvm::Type::getInt32Ty(context), 0), "int"); }
        else flag = symbols::create_value(llvm::ConstantInt::get(llvm::Type::getInt32Ty(context), 1), "int");
        return callFunc(opt.first, opt.second, {source, param});
    }
    if(!left->isNumeric() || !right->isNumeric()) throw utils::InvalidExpressionException(404, {node->children[0]->value, node->children[1]->value, node->children[2]->value});
    bool isInteger = isIntegerTypeName(left->getTypeName()) && isIntegerTypeName(right->getTypeName());
    if(!isInteger) throw utils::InvalidExpressionException(401, {node->children[0]->value, node->children[1]->value, node->children[2]->value});
    std::string type = getNumericTypeStr(std::max(getNumericType(left->getTypeName()), getNumericType(right->getTypeName())));
    aValue ret = symbols::create_value(builder.CreateAnd(cast(left, type, {})->getValue(), cast(right, type, {})->getValue()), type);
    return ret;
}

aValue CodeGen::emitExclusiveOrExpression(const parser::aNode & node) {
    aValue left = emitExpression(node->children[0]);
    aValue right = emitExpression(node->children[2]);
    if(getOptFunc(left->getTypeName(), right->getTypeName(), node->children[1]->value) != std::make_pair<std::string, std::string>(".", ".")) {
        std::pair<std::string, std::string> opt = getOptFunc(left->getTypeName(), right->getTypeName(), node->children[1]->value);
        aValue param = left, source = right;
        aValue flag = nullptr;
        if(opt.first == left->getTypeName()) { param = right; source = left; flag = symbols::create_value(llvm::ConstantInt::get(llvm::Type::getInt32Ty(context), 0), "int"); }
        else flag = symbols::create_value(llvm::ConstantInt::get(llvm::Type::getInt32Ty(context), 1), "int");
        return callFunc(opt.first, opt.second, {source, param});
    }
    if(!left->isNumeric() || !right->isNumeric()) throw utils::InvalidExpressionException(404, {node->children[0]->value, node->children[1]->value, node->children[2]->value});
    bool isInteger = isIntegerTypeName(left->getTypeName()) && isIntegerTypeName(right->getTypeName());
    if(!isInteger) throw utils::InvalidExpressionException(407, {node->children[0]->value, node->children[1]->value, node->children[2]->value});
    std::string type = getNumericTypeStr(std::max(getNumericType(left->getTypeName()), getNumericType(right->getTypeName())));
    aValue ret = symbols::create_value(builder.CreateXor(cast(left, type, {})->getValue(), cast(right, type, {})->getValue()), type);
    return ret;
}

aValue CodeGen::emitInclusiveOrExpression(const parser::aNode & node) {
    aValue left = emitExpression(node->children[0]);
    aValue right = emitExpression(node->children[2]);
    if(getOptFunc(left->getTypeName(), right->getTypeName(), node->children[1]->value) != std::make_pair<std::string, std::string>(".", ".")) {
        std::pair<std::string, std::string> opt = getOptFunc(left->getTypeName(), right->getTypeName(), node->children[1]->value);
        aValue param = left, source = right;
        aValue flag = nullptr;
        if(opt.first == left->getTypeName()) { param = right; source = left; flag = symbols::create_value(llvm::ConstantInt::get(llvm::Type::getInt32Ty(context), 0), "int"); }
        else flag = symbols::create_value(llvm::ConstantInt::get(llvm::Type::getInt32Ty(context), 1), "int");
        return callFunc(opt.first, opt.second, {source, param});
    }
    if(!left->isNumeric() || !right->isNumeric()) throw utils::InvalidExpressionException(404, {node->children[0]->value, node->children[1]->value, node->children[2]->value});
    bool isInteger = isIntegerTypeName(left->getTypeName()) && isIntegerTypeName(right->getTypeName());
    if(!isInteger) throw utils::InvalidExpressionException(405, {node->children[0]->value, node->children[1]->value, node->children[2]->value});
    std::string type = getNumericTypeStr(std::max(getNumericType(left->getTypeName()), getNumericType(right->getTypeName())));
    aValue ret = symbols::create_value(builder.CreateOr(cast(left, type, {})->getValue(), cast(right, type, {})->getValue()), type);
    return ret;
}

llvm::Value* CodeGen::materializeValue(const symbols::aValue& v) {
    if(!v->isVariable()) return v->getValue();
    return builder.CreateLoad(getType(v->getTypeName()), v->getVariable(), v->isVolatile());
}

aValue CodeGen::emitLogicalExpression(const parser::aNode & node, bool isAnd) {
    aValue left = emitExpression(node->children[0]);

    if(left->isObject() && !left->isSimple()) {
        aValue right = emitExpression(node->children[2]);
        std::pair<std::string, std::string> opt = getOptFunc(left->getTypeName(), right->getTypeName(), node->children[1]->value);
        if(opt != std::make_pair<std::string, std::string>(".", ".")) {
            aValue param = left, source = right;
            aValue flag = nullptr;
            if(opt.first == left->getTypeName()) { param = right; source = left; flag = symbols::create_value(llvm::ConstantInt::get(llvm::Type::getInt32Ty(context), 0), "int"); }
            else flag = symbols::create_value(llvm::ConstantInt::get(llvm::Type::getInt32Ty(context), 1), "int");
            return callFunc(opt.first, opt.second, {source, param});
        }
        return symbols::create_value(isAnd? builder.CreateAnd(cast(left, "bool", {})->getValue(), cast(right, "bool", {})->getValue())
                                            : builder.CreateOr(cast(left, "bool", {})->getValue(), cast(right, "bool", {})->getValue()), "bool");
    }

    aValue leftBool = cast(left, "bool", {});
    llvm::Function* func = builder.GetInsertBlock()->getParent();
    llvm::BasicBlock* rhsBlock = llvm::BasicBlock::Create(context, getLabel(), func);
    llvm::BasicBlock* endBlock = llvm::BasicBlock::Create(context, getLabel(), func);
    llvm::BasicBlock* lhsBlock = builder.GetInsertBlock();
    builder.CreateCondBr(leftBool->getValue(), isAnd? rhsBlock : endBlock, isAnd? endBlock : rhsBlock);

    builder.SetInsertPoint(rhsBlock);
    aValue rightBool = cast(emitExpression(node->children[2]), "bool", {});
    llvm::BasicBlock* rhsEnd = builder.GetInsertBlock();
    bool fallsThrough = rhsEnd->getTerminator() == nullptr;
    llvm::Value* rightOperand = materializeValue(rightBool);
    if(fallsThrough) builder.CreateBr(endBlock);

    builder.SetInsertPoint(endBlock);
    llvm::PHINode* phi = llvm::PHINode::Create(llvm::Type::getInt1Ty(context), 2);
    builder.Insert(phi);
    phi->addIncoming(builder.getInt1(isAnd? 0 : 1), lhsBlock);
    if(fallsThrough) phi->addIncoming(rightOperand, rhsEnd);
    return symbols::create_value(phi, "bool");
}

aValue CodeGen::emitLogicalAndExpression(const parser::aNode & node) {
    return emitLogicalExpression(node, true);
}

aValue CodeGen::emitLogicalOrExpression(const parser::aNode & node) {
    return emitLogicalExpression(node, false);
}

aValue CodeGen::emitConditionalExpression(const parser::aNode & node) {
    aValue condition = cast(emitExpression(node->children[0]), "bool", {});
    llvm::Function* func = builder.GetInsertBlock()->getParent();
    llvm::BasicBlock* trueBlock = llvm::BasicBlock::Create(context, getLabel(), func);
    llvm::BasicBlock* falseBlock = llvm::BasicBlock::Create(context, getLabel(), func);
    llvm::BasicBlock* endBlock = llvm::BasicBlock::Create(context, getLabel(), func);
    builder.CreateCondBr(condition->getValue(), trueBlock, falseBlock);

    builder.SetInsertPoint(trueBlock);
    aValue trueValue = emitExpression(node->children[1]);
    std::string trueType = trueValue->getTypeName();
    llvm::Value* trueOperand = materializeValue(trueValue);
    llvm::BasicBlock* trueEnd = builder.GetInsertBlock();
    bool trueFalls = trueEnd->getTerminator() == nullptr;

    builder.SetInsertPoint(falseBlock);
    aValue falseValue = emitExpression(node->children[2]);
    std::string falseType = falseValue->getTypeName();
    llvm::Value* falseOperand = materializeValue(falseValue);
    llvm::BasicBlock* falseEnd = builder.GetInsertBlock();
    bool falseFalls = falseEnd->getTerminator() == nullptr;

    std::string type = trueType;
    if(trueType != falseType) {
        if(falseType == "null") type = trueType;
        else if(trueType == "null") type = falseType;
        else if(isNumericTypeName(trueType) && isNumericTypeName(falseType))
            type = getNumericTypeStr(std::max(getNumericType(trueType), getNumericType(falseType)));
        else if(isSubclassOf(falseType, trueType)) type = trueType;
        else if(isSubclassOf(trueType, falseType)) type = falseType;
    }
    std::vector<std::string> genericMem = (type == falseType)? falseValue->genericMem : trueValue->genericMem;

    llvm::BasicBlock* trueEdge = nullptr;
    llvm::BasicBlock* falseEdge = nullptr;
    if(trueFalls) {
        builder.SetInsertPoint(trueEnd);
        if(type != trueType) trueOperand = cast(symbols::create_value(trueOperand, trueType), type, genericMem)->getValue();
        trueEdge = builder.GetInsertBlock();
        builder.CreateBr(endBlock);
    }
    if(falseFalls) {
        builder.SetInsertPoint(falseEnd);
        if(type != falseType) falseOperand = cast(symbols::create_value(falseOperand, falseType), type, genericMem)->getValue();
        falseEdge = builder.GetInsertBlock();
        builder.CreateBr(endBlock);
    }

    builder.SetInsertPoint(endBlock);
    llvm::Type* llvmType = (trueFalls? trueOperand : falseOperand)->getType();
    if(!trueFalls && !falseFalls) {

        builder.CreateUnreachable();
        aValue ret = symbols::create_value(llvm::Constant::getNullValue(llvmType), type);
        return ret;
    }
    llvm::PHINode* phi = llvm::PHINode::Create(llvmType, 2);
    builder.Insert(phi);
    if(trueFalls) phi->addIncoming(trueOperand, trueEdge);
    if(falseFalls) phi->addIncoming(falseOperand, falseEdge);
    return symbols::create_value(phi, type);
}

aValue CodeGen::emitAssignmentExpression(const parser::aNode & node) {
    aValue left = emitExpression(node->children[0]);
    aValue right = emitExpression(node->children[2]);

    if(left->isElementSlot()) return emitElementAssignment(node, left, right);

    if(left->isStringSlot()) return emitStringElementAssignment(node, left, right);
    if(!left->isVariable()) throw utils::InvalidExpressionException(304, {node->children[0]->value});
    if(left->isConstant()) throw utils::InvalidExpressionException(303, {node->children[0]->value});
    aValue ret = nullptr;
    if(node->children[1]->value == "=") {

        std::pair<std::string, std::string> assignOpt = getOptFunc(left->getTypeName(), right->getTypeName(), "=");
        if(assignOpt != std::make_pair<std::string, std::string>(".", ".")) {
            aValue result = callFunc(assignOpt.first, assignOpt.second, {left, right});
            if(result->getTypeName() == left->getTypeName()) builder.CreateStore(result->getValue(), left->getVariable(), left->isVolatile());
            return result;
        }
        if(left->getTypeName() == "Refer" && right->getTypeName() != "Refer") {

            ret = symbols::create_value(builder.CreateStore(makeRefer(right)->getValue(), left->getVariable(), left->isVolatile()), "Refer");
        } else if(left->getTypeName() == "Refer") {
            llvm::Value* value = right->getValue();
            builder.CreateStore(value, left->getVariable(), left->isVolatile());
            ret = symbols::create_value(value, "Refer");
        } else {

            aValue stored = cast(right, left->getTypeName(), left->genericMem);
            llvm::Value* value = stored->getValue();
            builder.CreateStore(value, left->getVariable(), left->isVolatile());
            ret = symbols::create_value(value, left->getTypeName());
        }
    } else {
        std::pair<std::string, std::string> compoundOpt = getOptFunc(left->getTypeName(), right->getTypeName(), node->children[1]->value);
        if(compoundOpt != std::make_pair<std::string, std::string>(".", ".")) {
            aValue result = callFunc(compoundOpt.first, compoundOpt.second, {left, right});

            if(result->getTypeName() == left->getTypeName()) builder.CreateStore(result->getValue(), left->getVariable(), left->isVolatile());
            return result;
        }
        if(!left->isNumeric() || !right->isNumeric()) throw utils::InvalidExpressionException(404, {node->children[0]->value, node->children[1]->value, node->children[2]->value});
        std::string type = left->getTypeName();
        bool isInteger = isIntegerTypeName(type);
        std::string op = node->children[1]->value;
        bool bitwise = (op == "<<=" || op == ">>=" || op == "&=" || op == "|=" || op == "^=" || op == "~=");

        if(bitwise && !isInteger) throw utils::InvalidExpressionException(406, {node->children[0]->value, node->children[1]->value, node->children[2]->value});
        llvm::Value* lhsValue = cast(left, type, {})->getValue();
        llvm::Value* rhsValue = cast(right, type, {})->getValue();
        if(op == "/=" || op == "%=")
            if(node->children[2]->value == "0") compilation_warning(errorFile(node->children[2].get()), node->children[2]->line, node->children[2]->column, 314, {});

        if(isInteger && (op == "/=" || op == "%=")) emitDivisionGuard(op == "/="? "division" : "remainder", lhsValue, rhsValue);
        if(op == "<<=" || op == ">>=") emitShiftGuard(lhsValue, rhsValue);
        llvm::Value* value = emitCompoundValue(op, lhsValue, rhsValue, isInteger);
        if(!value) throw utils::InvalidExpressionException(326, {op});
        builder.CreateStore(value, left->getVariable(), left->isVolatile());
        ret = symbols::create_value(value, type);
    }
    return ret;
}

llvm::Value* CodeGen::emitCompoundValue(const std::string& op, llvm::Value* lhsValue, llvm::Value* rhsValue, bool isInteger) {
    if(op == "+=") return isInteger? builder.CreateAdd(lhsValue, rhsValue) : builder.CreateFAdd(lhsValue, rhsValue);
    if(op == "-=") return isInteger? builder.CreateSub(lhsValue, rhsValue) : builder.CreateFSub(lhsValue, rhsValue);
    if(op == "*=") return isInteger? builder.CreateMul(lhsValue, rhsValue) : builder.CreateFMul(lhsValue, rhsValue);
    if(op == "/=") return isInteger? builder.CreateSDiv(lhsValue, rhsValue) : builder.CreateFDiv(lhsValue, rhsValue);
    if(op == "%=") return isInteger? builder.CreateSRem(lhsValue, rhsValue) : builder.CreateFRem(lhsValue, rhsValue);
    if(op == "<<=") return builder.CreateShl(lhsValue, rhsValue);
    if(op == ">>=") return builder.CreateAShr(lhsValue, rhsValue);
    if(op == "&=") return builder.CreateAnd(lhsValue, rhsValue);
    if(op == "|=") return builder.CreateOr(lhsValue, rhsValue);
    if(op == "^=") return builder.CreateXor(lhsValue, rhsValue);
    if(op == "~=") return builder.CreateNot(rhsValue);
    return nullptr;
}

void CodeGen::emitDivisionGuard(const std::string& what, llvm::Value* lhsValue, llvm::Value* rhsValue) {
    llvm::Function* func = builder.GetInsertBlock()->getParent();
    llvm::BasicBlock* zeroBlock = llvm::BasicBlock::Create(context, getLabel(), func);
    llvm::BasicBlock* overlapBlock = llvm::BasicBlock::Create(context, getLabel(), func);
    llvm::BasicBlock* overflowBlock = llvm::BasicBlock::Create(context, getLabel(), func);
    llvm::BasicBlock* okBlock = llvm::BasicBlock::Create(context, getLabel(), func);
    llvm::Type* type = lhsValue->getType();

    builder.CreateCondBr(builder.CreateICmpEQ(rhsValue, llvm::ConstantInt::get(type, 0)), zeroBlock, overlapBlock);

    builder.SetInsertPoint(zeroBlock);
    emitRuntimeThrow("integer " + what + " by zero", "ArithmeticException");

    builder.SetInsertPoint(overlapBlock);

    llvm::Value* minValue = builder.CreateShl(llvm::ConstantInt::get(type, 1), type->getIntegerBitWidth() - 1);
    llvm::Value* isMin = builder.CreateICmpEQ(lhsValue, minValue);
    llvm::Value* isMinusOne = builder.CreateICmpEQ(rhsValue, llvm::ConstantInt::get(type, -1, true));
    builder.CreateCondBr(builder.CreateAnd(isMin, isMinusOne), overflowBlock, okBlock);

    builder.SetInsertPoint(overflowBlock);
    emitRuntimeThrow("integer " + what + " overflows: the smallest value of the type divided by -1",
                     "ArithmeticException");

    builder.SetInsertPoint(okBlock);
}

void CodeGen::emitShiftGuard(llvm::Value* lhsValue, llvm::Value* amountValue) {
    llvm::Function* func = builder.GetInsertBlock()->getParent();
    unsigned bits = lhsValue->getType()->getIntegerBitWidth();
    llvm::BasicBlock* badBlock = llvm::BasicBlock::Create(context, getLabel(), func);
    llvm::BasicBlock* okBlock = llvm::BasicBlock::Create(context, getLabel(), func);
    builder.CreateCondBr(builder.CreateICmpUGE(amountValue, llvm::ConstantInt::get(amountValue->getType(), bits)),
                         badBlock, okBlock);
    builder.SetInsertPoint(badBlock);
    emitRuntimeThrow("shift amount is outside 0.." + std::to_string(bits - 1) + " for a "
                         + std::to_string(bits) + "-bit value", "ArithmeticException");
    builder.SetInsertPoint(okBlock);
}

aValue CodeGen::emitElementCompoundAssign(aValue left, aValue right, const std::string& op, bool bitwise) {
    llvm::Function* func = builder.GetInsertBlock()->getParent();
    llvm::Value* box = left->getValue();
    llvm::BasicBlock* outOfRangeBlock = llvm::BasicBlock::Create(context, getLabel(), func);
    llvm::BasicBlock* matchBlock = llvm::BasicBlock::Create(context, getLabel(), func);
    llvm::BasicBlock* throwBlock = llvm::BasicBlock::Create(context, getLabel(), func);
    llvm::BasicBlock* mergeBlock = llvm::BasicBlock::Create(context, getLabel(), func);

    builder.CreateCondBr(builder.CreateIsNull(box), outOfRangeBlock, matchBlock);

    builder.SetInsertPoint(outOfRangeBlock);
    emitRuntimeThrow("Array index out of range", "RangeException");

    builder.SetInsertPoint(matchBlock);
    llvm::Value* typeHash = builder.CreateLoad(builder.getInt64Ty(), builder.CreateStructGEP(types["Generic"], box, 0));

    std::vector<std::pair<llvm::Value*, llvm::BasicBlock*>> results;
    const std::vector<std::string> numericTypes = {"int", "short", "long", "float", "double", "byte", "char"};
    llvm::BasicBlock* chainBlock = matchBlock;
    for(size_t i = 0; i < numericTypes.size(); i++) {
        const std::string& type = numericTypes[i];
        bool isFloat = (type == "float" || type == "double");
        llvm::BasicBlock* typeBlock = llvm::BasicBlock::Create(context, getLabel(), func);
        llvm::BasicBlock* nextBlock = i + 1 == numericTypes.size()? throwBlock : llvm::BasicBlock::Create(context, getLabel(), func);
        builder.SetInsertPoint(chainBlock);
        builder.CreateCondBr(builder.CreateICmpEQ(typeHash, module->getGlobalVariable("Types."+type)->getInitializer()),
                             typeBlock, nextBlock);

        builder.SetInsertPoint(typeBlock);

        if((bitwise && isFloat) || !canCast(right->getTypeName(), type, {})) {
            builder.CreateBr(nextBlock);
            chainBlock = nextBlock;
            continue;
        }
        aValue oldValue = cast(symbols::create_value(box, "Generic"), type, {});
        llvm::Value* rhsValue = cast(right, type, {})->getValue();
        bool isInteger = isIntegerTypeName(type);
        if(isInteger && (op == "/=" || op == "%="))
            emitDivisionGuard(op == "/="? "division" : "remainder", oldValue->getValue(), rhsValue);
        if(op == "<<=" || op == ">>=") emitShiftGuard(oldValue->getValue(), rhsValue);
        llvm::Value* value = emitCompoundValue(op, oldValue->getValue(), rhsValue, isInteger);
        if(!value) throw utils::InvalidExpressionException(410, {op});
        aValue newBox = cast(symbols::create_value(value, type), "Generic", {});
        emitElementStore(left, newBox);
        results.push_back({newBox->getValue(), builder.GetInsertBlock()});
        builder.CreateBr(mergeBlock);
        chainBlock = nextBlock;
    }

    builder.SetInsertPoint(throwBlock);
    emitRuntimeThrow(bitwise
                         ? std::string("Array element does not hold an integer, so \"") + op + "\" cannot be applied to it"
                         : std::string("Array element does not hold a number, so \"") + op + "\" cannot be applied to it",
                     "TypeException");

    builder.SetInsertPoint(mergeBlock);
    if(results.empty()) throw utils::InvalidExpressionException(404, {left->getTypeName(), op, right->getTypeName()});
    llvm::PHINode* result = builder.CreatePHI(getPtr(), results.size());
    for(auto& entry : results) result->addIncoming(entry.first, entry.second);
    return symbols::create_value(result, "Generic");
}

aValue CodeGen::emitElementAssignment(const parser::aNode & node, aValue left, aValue right) {
    std::string op = node->children[1]->value;
    aValue stored = nullptr;
    if(op == "=") {
        stored = cast(right, "Generic", {});
        emitElementStore(left, stored);
    } else {
        if(!right->isNumeric()) throw utils::InvalidExpressionException(404, {node->children[0]->value, op, node->children[2]->value});
        bool bitwise = (op == "<<=" || op == ">>=" || op == "&=" || op == "|=" || op == "^=" || op == "~=");
        if(op == "/=" || op == "%=")
            if(node->children[2]->value == "0") compilation_warning(errorFile(node->children[2].get()), node->children[2]->line, node->children[2]->column, 314, {});

        stored = emitElementCompoundAssign(left, right, op, bitwise);
    }

    return symbols::create_value(stored->getValue(), "Generic");
}

aValue CodeGen::emitStringElementAssignment(const parser::aNode & node, aValue left, aValue right) {
    std::string op = node->children[1]->value;
    aValue stored = nullptr;
    if(op == "=") {
        stored = cast(right, "char", {});
    } else {
        if(!right->isNumeric()) throw utils::InvalidExpressionException(404, {node->children[0]->value, op, node->children[2]->value});

        std::string type = right->getTypeName();
        bool isInteger = isIntegerTypeName(type);
        bool bitwise = (op == "<<=" || op == ">>=" || op == "&=" || op == "|=" || op == "^=" || op == "~=");

        if(bitwise && !isInteger) {
            if(op == "<<=" || op == ">>=")
                throw utils::InvalidExpressionException(406, {node->children[0]->value, op, node->children[2]->value});
            throw utils::InvalidExpressionException(408, {op});
        }
        if(op == "/=" || op == "%=")
            if(node->children[2]->value == "0") compilation_warning(errorFile(node->children[2].get()), node->children[2]->line, node->children[2]->column, 314, {});
        llvm::Value* lhsValue = cast(left, type, {})->getValue();
        llvm::Value* rhsValue = cast(right, type, {})->getValue();

        if(isInteger && (op == "/=" || op == "%=")) emitDivisionGuard(op == "/="? "division" : "remainder", lhsValue, rhsValue);
        if(op == "<<=" || op == ">>=") emitShiftGuard(lhsValue, rhsValue);
        llvm::Value* value = emitCompoundValue(op, lhsValue, rhsValue, isInteger);
        if(!value) throw utils::InvalidExpressionException(410, {op});
        stored = cast(symbols::create_value(value, type), "char", {});
    }
    llvm::Value* result = builder.CreateCall(llvm::cast<llvm::Function>(module->getFunction("String.store")),
                                             {left->getStringOwner(), left->getElementIndex(), stored->getValue()});
    llvm::Function* func = builder.GetInsertBlock()->getParent();
    llvm::BasicBlock* storedBlock = llvm::BasicBlock::Create(context, getLabel(), func);
    llvm::BasicBlock* rangeBlock = llvm::BasicBlock::Create(context, getLabel(), func);
    builder.CreateCondBr(builder.CreateICmpEQ(result, builder.getInt32(0)), storedBlock, rangeBlock);
    builder.SetInsertPoint(rangeBlock);
    emitRuntimeThrow("String index out of range", "RangeException");
    builder.SetInsertPoint(storedBlock);
    return symbols::create_value(stored->getValue(), "char");
}

void CodeGen::emitElementStore(aValue left, aValue stored) {
    if(left->isContainerElementSlot()) {

        builder.CreateMemCpy(left->getValue(), llvm::MaybeAlign(1), stored->getValue(), llvm::MaybeAlign(1),
                             builder.getInt64(DL.getTypeAllocSize(types["Generic"])));
        return;
    }
    llvm::Value* result = builder.CreateCall(llvm::cast<llvm::Function>(module->getFunction("Array.store")),
                                             {left->getElementArray(), left->getElementIndex(), stored->getValue()});
    llvm::Function* func = builder.GetInsertBlock()->getParent();
    llvm::BasicBlock* storedBlock = llvm::BasicBlock::Create(context, getLabel(), func);
    llvm::BasicBlock* rangeBlock = llvm::BasicBlock::Create(context, getLabel(), func);
    builder.CreateCondBr(builder.CreateICmpEQ(result, builder.getInt32(0)), storedBlock, rangeBlock);
    builder.SetInsertPoint(rangeBlock);
    emitRuntimeThrow("Array index out of range", "RangeException");
    builder.SetInsertPoint(storedBlock);
}

void CodeGen::emitRuntimeThrow(const std::string& message, const std::string& typeName) {
    llvm::Value* exception = allocGcObject(builder, module.get(), types[typeName], getPtr(), DL, false);
    aValue s_exc = symbols::create_value(exception, typeName);
    callFunc(typeName, "__init__", {s_exc, getString(message)});
    builder.CreateStore(s_exc->getValue(), __exception_hanging);
    builder.CreateStore(module->getGlobalVariable("Types." + typeName)->getInitializer(), __exception_hanging_type);
    emitThrowJump();
}

void CodeGen::guardElementBox(aValue element, llvm::Value* owner) {
    llvm::Function* func = builder.GetInsertBlock()->getParent();
    llvm::BasicBlock* checkBoxBlock = llvm::BasicBlock::Create(context, getLabel(), func);
    llvm::BasicBlock* nullArrayBlock = llvm::BasicBlock::Create(context, getLabel(), func);
    llvm::BasicBlock* outOfRangeBlock = llvm::BasicBlock::Create(context, getLabel(), func);
    llvm::BasicBlock* liveBlock = llvm::BasicBlock::Create(context, getLabel(), func);

    llvm::Value* array = owner ? owner : element->getElementArray();
    builder.CreateCondBr(builder.CreateIsNull(array), nullArrayBlock, checkBoxBlock);
    builder.SetInsertPoint(nullArrayBlock);
    emitRuntimeThrow("cannot access an element of a null Array", "NullPointerException");
    builder.SetInsertPoint(checkBoxBlock);
    builder.CreateCondBr(builder.CreateIsNull(element->getValue()), outOfRangeBlock, liveBlock);
    builder.SetInsertPoint(outOfRangeBlock);
    emitRuntimeThrow("Array index out of range", "RangeException");
    builder.SetInsertPoint(liveBlock);
}

void CodeGen::guardElementRefer(llvm::Value* instance) {
    llvm::Function* parent = builder.GetInsertBlock()->getParent();
    llvm::BasicBlock* elementBlock = llvm::BasicBlock::Create(context, getLabel(), parent);
    llvm::BasicBlock* checkedBlock = llvm::BasicBlock::Create(context, getLabel(), parent);
    llvm::Value* array = builder.CreateLoad(getPtr(), builder.CreateStructGEP(types["Refer"], instance, 3));
    builder.CreateCondBr(builder.CreateIsNull(array), checkedBlock, elementBlock);

    builder.SetInsertPoint(elementBlock);
    llvm::Value* liveData = builder.CreateLoad(getPtr(), builder.CreateStructGEP(types["Array"], array, 1));
    llvm::Value* seenData = builder.CreateLoad(getPtr(), builder.CreateStructGEP(types["Refer"], instance, 5));
    llvm::Value* size = builder.CreateLoad(builder.getInt32Ty(), builder.CreateStructGEP(types["Array"], array, 2));
    llvm::Value* index = builder.CreateLoad(builder.getInt32Ty(), builder.CreateStructGEP(types["Refer"], instance, 4));

    llvm::BasicBlock* staleBlock = llvm::BasicBlock::Create(context, getLabel(), parent);
    llvm::BasicBlock* rangeBlock = llvm::BasicBlock::Create(context, getLabel(), parent);
    llvm::BasicBlock* liveBlock = llvm::BasicBlock::Create(context, getLabel(), parent);
    llvm::BasicBlock* bufferBlock = llvm::BasicBlock::Create(context, getLabel(), parent);

    builder.CreateCondBr(builder.CreateIsNull(seenData), checkedBlock, bufferBlock);
    builder.SetInsertPoint(bufferBlock);
    builder.CreateCondBr(builder.CreateICmpNE(liveData, seenData), staleBlock, liveBlock);

    builder.SetInsertPoint(liveBlock);
    builder.CreateCondBr(builder.CreateICmpUGE(index, size), rangeBlock, checkedBlock);

    builder.SetInsertPoint(staleBlock);
    emitRuntimeThrow("Refer to an array element is stale: the array moved its elements after the refer was bound",
                     "NullPointerException");
    builder.SetInsertPoint(rangeBlock);
    emitRuntimeThrow("Array index out of range", "RangeException");

    builder.SetInsertPoint(checkedBlock);
}

void CodeGen::guardContainerElementBox(aValue element, llvm::Value* container, const std::string& containerType) {
    llvm::Function* func = builder.GetInsertBlock()->getParent();
    llvm::BasicBlock* liveBlock = llvm::BasicBlock::Create(context, getLabel(), func);
    llvm::BasicBlock* nullBlock = llvm::BasicBlock::Create(context, getLabel(), func);
    llvm::BasicBlock* missingBlock = llvm::BasicBlock::Create(context, getLabel(), func);
    llvm::BasicBlock* heldBlock = llvm::BasicBlock::Create(context, getLabel(), func);
    builder.CreateCondBr(builder.CreateIsNull(container), nullBlock, liveBlock);
    builder.SetInsertPoint(nullBlock);
    emitRuntimeThrow("cannot access an element of a null " + containerType, "NullPointerException");
    builder.SetInsertPoint(liveBlock);
    builder.CreateCondBr(builder.CreateIsNull(element->getValue()), missingBlock, heldBlock);
    builder.SetInsertPoint(missingBlock);
    emitRuntimeThrow(containerType + " index out of range", "RangeException");
    builder.SetInsertPoint(heldBlock);
}

aValue CodeGen::emitElementIncrement(aValue left, bool isIncrement, bool isPrefix) {
    llvm::Function* func = builder.GetInsertBlock()->getParent();
    llvm::Value* box = left->getValue();
    llvm::BasicBlock* outOfRangeBlock = llvm::BasicBlock::Create(context, getLabel(), func);
    llvm::BasicBlock* matchBlock = llvm::BasicBlock::Create(context, getLabel(), func);
    llvm::BasicBlock* throwBlock = llvm::BasicBlock::Create(context, getLabel(), func);
    llvm::BasicBlock* mergeBlock = llvm::BasicBlock::Create(context, getLabel(), func);

    auto emitThrow = [&](const std::string& message, const std::string& typeName) { emitRuntimeThrow(message, typeName); };

    builder.CreateCondBr(builder.CreateIsNull(box), outOfRangeBlock, matchBlock);

    builder.SetInsertPoint(outOfRangeBlock);
    emitThrow("Array index out of range", "RangeException");

    builder.SetInsertPoint(matchBlock);
    llvm::Value* typeHash = builder.CreateLoad(builder.getInt64Ty(),
                                               builder.CreateStructGEP(types["Generic"], box, 0));

    std::vector<std::pair<llvm::Value*, llvm::BasicBlock*>> results;
    const std::vector<std::string> steppedTypes = {"int", "short", "long", "float", "double", "byte", "char"};
    llvm::BasicBlock* chainBlock = matchBlock;
    for (size_t i = 0; i < steppedTypes.size(); i++) {
        const std::string& type = steppedTypes[i];
        llvm::BasicBlock* typeBlock = llvm::BasicBlock::Create(context, getLabel(), func);
        llvm::BasicBlock* nextBlock = i + 1 == steppedTypes.size()?
            throwBlock : llvm::BasicBlock::Create(context, getLabel(), func);
        builder.SetInsertPoint(chainBlock);
        builder.CreateCondBr(
            builder.CreateICmpEQ(typeHash, module->getGlobalVariable("Types."+type)->getInitializer()),
            typeBlock, nextBlock);

        builder.SetInsertPoint(typeBlock);

        aValue oldValue = cast(symbols::create_value(box, "Generic"), type, {});
        bool isFloat = (type == "float" || type == "double");
        llvm::Value* step = isFloat? llvm::ConstantFP::get(oldValue->getValue()->getType(), 1.0)
                                   : llvm::ConstantInt::get(oldValue->getValue()->getType(), 1);
        llvm::Value* newValue = nullptr;
        if(isIncrement)
            newValue = isFloat? builder.CreateFAdd(oldValue->getValue(), step) : builder.CreateAdd(oldValue->getValue(), step);
        else
            newValue = isFloat? builder.CreateFSub(oldValue->getValue(), step) : builder.CreateSub(oldValue->getValue(), step);

        aValue newBox = cast(symbols::create_value(newValue, type), "Generic", {});
        aValue oldBox = cast(symbols::create_value(oldValue->getValue(), type), "Generic", {});
        emitElementStore(left, newBox);
        results.push_back({isPrefix? newBox->getValue() : oldBox->getValue(), builder.GetInsertBlock()});
        builder.CreateBr(mergeBlock);
        chainBlock = nextBlock;
    }

    builder.SetInsertPoint(throwBlock);
    emitThrow(std::string("Array element does not hold a number, so \"") + (isIncrement? "++\"" : "--\"")
                  + " cannot be applied to it", "TypeException");

    builder.SetInsertPoint(mergeBlock);
    llvm::PHINode* result = builder.CreatePHI(getPtr(), results.size());
    for(auto& entry : results) result->addIncoming(entry.first, entry.second);
    return symbols::create_value(result, "Generic");
}

void CodeGen::guardStringElement(aValue self, aValue index) {
    llvm::Function* func = builder.GetInsertBlock()->getParent();
    llvm::BasicBlock* checkBlock = llvm::BasicBlock::Create(context, getLabel(), func);
    llvm::BasicBlock* nullBlock = llvm::BasicBlock::Create(context, getLabel(), func);
    llvm::BasicBlock* rangeBlock = llvm::BasicBlock::Create(context, getLabel(), func);
    llvm::BasicBlock* liveBlock = llvm::BasicBlock::Create(context, getLabel(), func);
    llvm::Value* owner = self->getValue();
    builder.CreateCondBr(builder.CreateIsNull(owner), nullBlock, checkBlock);
    builder.SetInsertPoint(nullBlock);
    emitRuntimeThrow("cannot read a character of a null String", "NullPointerException");
    builder.SetInsertPoint(checkBlock);
    llvm::Value* length = builder.CreateLoad(builder.getInt32Ty(), builder.CreateStructGEP(types["String"], owner, 2));

    llvm::Value* position = cast(index, "int", {})->getValue();
    builder.CreateCondBr(builder.CreateICmpULT(position, length), liveBlock, rangeBlock);
    builder.SetInsertPoint(rangeBlock);
    emitRuntimeThrow("String index out of range", "RangeException");
    builder.SetInsertPoint(liveBlock);
}

void CodeGen::emitIfStatement(const parser::aNode& node) {
    if(node->children.size() == 3) {
        llvm::Value* condition = cast(emitExpression(node->children[0]), "bool", {})->getValue();
        llvm::BasicBlock* thenBlock = llvm::BasicBlock::Create(context, getLabel(), builder.GetInsertBlock()->getParent());
        llvm::BasicBlock* elseBlock = llvm::BasicBlock::Create(context, getLabel(), builder.GetInsertBlock()->getParent());
        llvm::BasicBlock* mergeBlock = llvm::BasicBlock::Create(context, getLabel(), builder.GetInsertBlock()->getParent());
        builder.CreateCondBr(condition, thenBlock, elseBlock);
        builder.SetInsertPoint(thenBlock); emit(node->children[1]); branchTo(builder, mergeBlock);
        builder.SetInsertPoint(elseBlock); emit(node->children[2]); branchTo(builder, mergeBlock);
        builder.SetInsertPoint(mergeBlock);
    } else {
        llvm::Value* condition = cast(emitExpression(node->children[0]), "bool", {})->getValue();
        llvm::BasicBlock* thenBlock = llvm::BasicBlock::Create(context, getLabel(), builder.GetInsertBlock()->getParent());
        llvm::BasicBlock* mergeBlock = llvm::BasicBlock::Create(context, getLabel(), builder.GetInsertBlock()->getParent());
        builder.CreateCondBr(condition, thenBlock, mergeBlock);
        builder.SetInsertPoint(thenBlock); emit(node->children[1]); branchTo(builder, mergeBlock);
        builder.SetInsertPoint(mergeBlock);
    }
}

void CodeGen::emitWhileStatement(const parser::aNode& node) {
    llvm::BasicBlock* conditionBlock = llvm::BasicBlock::Create(context, getLabel(), builder.GetInsertBlock()->getParent());
    llvm::BasicBlock* loopBlock = llvm::BasicBlock::Create(context, getLabel(), builder.GetInsertBlock()->getParent());
    llvm::BasicBlock* afterLoopBlock = llvm::BasicBlock::Create(context, getLabel(), builder.GetInsertBlock()->getParent());
    pushBreakTarget(afterLoopBlock); pushContinueTarget(conditionBlock);
    builder.CreateBr(conditionBlock);
    builder.SetInsertPoint(conditionBlock);
    llvm::Value* condition = cast(emitExpression(node->children[0]), "bool", {})->getValue();
    builder.CreateCondBr(condition, loopBlock, afterLoopBlock);
    builder.SetInsertPoint(loopBlock); emit(node->children[1]); branchTo(builder, conditionBlock);
    builder.SetInsertPoint(afterLoopBlock);
    popBreakTarget(); popContinueTarget();
}

void CodeGen::emitDoWhileStatement(const parser::aNode& node) {
    llvm::BasicBlock* conditionBlock = llvm::BasicBlock::Create(context, getLabel(), builder.GetInsertBlock()->getParent());
    llvm::BasicBlock* loopBlock = llvm::BasicBlock::Create(context, getLabel(), builder.GetInsertBlock()->getParent());
    llvm::BasicBlock* afterLoopBlock = llvm::BasicBlock::Create(context, getLabel(), builder.GetInsertBlock()->getParent());
    pushBreakTarget(afterLoopBlock); pushContinueTarget(conditionBlock);
    builder.CreateBr(loopBlock);
    builder.SetInsertPoint(loopBlock); emit(node->children[0]); branchTo(builder, conditionBlock);
    builder.SetInsertPoint(conditionBlock);
    llvm::Value* condition = cast(emitExpression(node->children[1]), "bool", {})->getValue();
    builder.CreateCondBr(condition, loopBlock, afterLoopBlock);
    builder.SetInsertPoint(afterLoopBlock);
    popBreakTarget(); popContinueTarget();
}

void CodeGen::emitForStatement(const parser::aNode& node) {

    std::unordered_map<std::string, aValue> oldValues = values;
    std::unordered_map<std::string, bool> oldScopes;
    for(const auto& [name, value] : oldValues) {
        oldScopes[name] = value->currentScope;
        value->currentScope = false;
    }
    llvm::BasicBlock* initBlock = llvm::BasicBlock::Create(context, getLabel(), builder.GetInsertBlock()->getParent());
    llvm::BasicBlock* conditionBlock = llvm::BasicBlock::Create(context, getLabel(), builder.GetInsertBlock()->getParent());
    llvm::BasicBlock* finalBlock = llvm::BasicBlock::Create(context, getLabel(), builder.GetInsertBlock()->getParent());
    llvm::BasicBlock* loopBlock = llvm::BasicBlock::Create(context, getLabel(), builder.GetInsertBlock()->getParent());
    llvm::BasicBlock* afterLoopBlock = llvm::BasicBlock::Create(context, getLabel(), builder.GetInsertBlock()->getParent());
    pushBreakTarget(afterLoopBlock); pushContinueTarget(finalBlock);
    builder.CreateBr(initBlock);
    builder.SetInsertPoint(initBlock); emit(node->children[0]); branchTo(builder, conditionBlock);
    builder.SetInsertPoint(conditionBlock);
    llvm::Value* condition = cast(emitExpression(node->children[1]), "bool", {})->getValue();
    builder.CreateCondBr(condition, loopBlock, afterLoopBlock);
    builder.SetInsertPoint(loopBlock); emit(node->children[3]); branchTo(builder, finalBlock);
    builder.SetInsertPoint(finalBlock); emit(node->children[2]); branchTo(builder, conditionBlock);
    builder.SetInsertPoint(afterLoopBlock);
    popBreakTarget(); popContinueTarget();
    values = oldValues;
    for(const auto& [name, value] : values) value->currentScope = oldScopes[name];
}

void CodeGen::emitForeachStatement(const parser::aNode& node) {
    std::string varType = getTypeStr(node->children[0]);
    std::string varName = node->children[1]->value;
    aValue container = emitExpression(node->children[2]);
    std::string containerType = container->getTypeName();

    if(!funcExists(containerType, "begin") || !funcExists(containerType, "end"))
        throw utils::InvalidExpressionException(412, {containerType});
    std::string iterType = functions[containerType + ".begin"]->returnType;
    if(iterType != "Iterator") throw utils::InvalidExpressionException(412, {containerType});

    llvm::Value* iterSlot = builder.CreateAlloca(getPtr(), nullptr, "foreach." + varName + ".it");
    builder.CreateStore(callFunc(containerType, "begin", {container})->getValue(), iterSlot);
    llvm::Value* endSlot = builder.CreateAlloca(getPtr(), nullptr, "foreach." + varName + ".end");
    builder.CreateStore(callFunc(containerType, "end", {container})->getValue(), endSlot);
    llvm::Value* elementSlot = builder.CreateAlloca(getType(varType), nullptr, varName);

    llvm::BasicBlock* conditionBlock = llvm::BasicBlock::Create(context, getLabel(), builder.GetInsertBlock()->getParent());
    llvm::BasicBlock* loopBlock = llvm::BasicBlock::Create(context, getLabel(), builder.GetInsertBlock()->getParent());
    llvm::BasicBlock* stepBlock = llvm::BasicBlock::Create(context, getLabel(), builder.GetInsertBlock()->getParent());
    llvm::BasicBlock* afterLoopBlock = llvm::BasicBlock::Create(context, getLabel(), builder.GetInsertBlock()->getParent());
    pushBreakTarget(afterLoopBlock); pushContinueTarget(stepBlock);
    builder.CreateBr(conditionBlock);

    builder.SetInsertPoint(conditionBlock);
    aValue iterator = symbols::create_value(builder.CreateLoad(getPtr(), iterSlot), iterType);
    aValue end = symbols::create_value(builder.CreateLoad(getPtr(), endSlot), iterType);
    llvm::Value* differs = callFunc(iterType, "!=" + iterType, {iterator, end})->getValue();
    builder.CreateCondBr(differs, loopBlock, afterLoopBlock);

    builder.SetInsertPoint(loopBlock);
    aValue element = callFunc(iterType, "get", {symbols::create_value(builder.CreateLoad(getPtr(), iterSlot), iterType)});
    aValue converted = cast(element, varType, templateObjects);
    builder.CreateStore(converted->getValue(), elementSlot, defineVolatile);

    bool shadowed = values.count(varName) > 0;
    aValue oldValue = shadowed? values[varName] : nullptr;
    values[varName] = symbols::create_value(elementSlot, varType);
    values[varName]->set(true, false, defineVolatile);
    values[varName]->id = converted->id;
    if(templateObjects.size() > 0) values[varName]->genericMem = templateObjects;
    emit(node->children[3]);
    if(shadowed) values[varName] = oldValue; else values.erase(varName);
    branchTo(builder, stepBlock);

    builder.SetInsertPoint(stepBlock);

    llvm::Function* advanceFn = module->getFunction("Iterator.__advance");
    if(advanceFn != nullptr) {
        builder.CreateCall(advanceFn, {builder.CreateLoad(getPtr(), iterSlot)});
    } else {
        aValue stepped = callFunc(iterType, "next", {symbols::create_value(builder.CreateLoad(getPtr(), iterSlot), iterType)});
        builder.CreateStore(stepped->getValue(), iterSlot);
    }
    branchTo(builder, conditionBlock);

    builder.SetInsertPoint(afterLoopBlock);
    popBreakTarget(); popContinueTarget();
}

void CodeGen::emitLabelStatement(const parser::aNode & node) {
    if(labels.count(node->children[0]->value) > 0 && labels[node->children[0]->value].first != LABEL_PLACEHOLDER) throw utils::SyntaxErrorException(327, {node->children[0]->value});
    llvm::BasicBlock* labelBlock = llvm::BasicBlock::Create(context, node->children[0]->value, builder.GetInsertBlock()->getParent());
    builder.CreateBr(labelBlock);
    builder.SetInsertPoint(labelBlock);

    emitRestoreExceptionHandlerToDepth(builder, exceptionFrames.size());
    labels[node->children[0]->value].first = labelBlock;

    if(labels[node->children[0]->value].second) labels[node->children[0]->value].second->setSuccessor(0, labelBlock);
}

void CodeGen::emitGotoStatement(const parser::aNode& node) {
    if(labels.count(node->children[0]->value) == 0) labels[node->children[0]->value] = {LABEL_PLACEHOLDER, nullptr};
    llvm::BranchInst* br = builder.CreateBr(labels[node->children[0]->value].first);
    labels[node->children[0]->value].second = br;
    builder.SetInsertPoint(llvm::BasicBlock::Create(context, getLabel(), builder.GetInsertBlock()->getParent()));
}

void CodeGen::emitSwitchStatement(const parser::aNode& node) {
    aValue switch_value = emitExpression(node->children[0]);
    if(!isIntegerTypeName(switch_value->getTypeName())) throw utils::SyntaxErrorException(336, {});
    llvm::BasicBlock* mergeBlock = llvm::BasicBlock::Create(context, getLabel(), builder.GetInsertBlock()->getParent());
    pushBreakTarget(mergeBlock);
    llvm::BasicBlock* currentBlock = builder.GetInsertBlock();
    std::map<uint64_t, llvm::BasicBlock*> cases;
    llvm::BasicBlock* defaultBlock = nullptr;

    llvm::BasicBlock* openLabel = nullptr;
    for(int i=1; i<node->children.size(); i++) {
        if(node->children[i]->kind == parser::AST_CASE_LABEL) {

            builder.SetInsertPoint(currentBlock);
            aValue case_const = emitExpression(node->children[i]->children[0]);
            if(!case_const->isConstantValue || !isIntegerTypeName(case_const->getTypeName())) throw utils::SyntaxErrorException(335, {});
            uint64_t key = (uint64_t)(long long)case_const->constant;
            if(cases.count(key)) throw utils::SyntaxErrorException(359, {node->children[i]->children[0]->value});
            llvm::BasicBlock* caseBlock = llvm::BasicBlock::Create(context, getLabel(), builder.GetInsertBlock()->getParent());
            if(openLabel && openLabel->empty()) {
                builder.SetInsertPoint(openLabel);
                builder.CreateBr(caseBlock);
            }
            cases[key] = caseBlock;
            builder.SetInsertPoint(caseBlock);
            openLabel = caseBlock;
        } else if(node->children[i]->kind == parser::AST_DEFAULT_LABEL) {
            if(defaultBlock) throw utils::SyntaxErrorException(360, {});
            defaultBlock = llvm::BasicBlock::Create(context, getLabel(), builder.GetInsertBlock()->getParent());
            if(openLabel && openLabel->empty()) {
                builder.SetInsertPoint(openLabel);
                builder.CreateBr(defaultBlock);
            }
            builder.SetInsertPoint(defaultBlock);
            openLabel = defaultBlock;
        } else {
            emit(node->children[i]);
        }
    }
    if(!defaultBlock) defaultBlock = llvm::BasicBlock::Create(context, getLabel(), builder.GetInsertBlock()->getParent());
    if(!defaultBlock->getTerminator()) { builder.SetInsertPoint(defaultBlock); builder.CreateBr(mergeBlock); }
    builder.SetInsertPoint(currentBlock);
    llvm::Value* subject = cast(switch_value, "long", {})->getValue();
    llvm::SwitchInst* switch_inst = builder.CreateSwitch(subject, defaultBlock, cases.size());
    for(const auto& [key, caseBlock] : cases) {
        if(!caseBlock->getTerminator()) { builder.SetInsertPoint(caseBlock); builder.CreateBr(mergeBlock); }
        switch_inst->addCase(llvm::ConstantInt::get(llvm::Type::getInt64Ty(context), key, true), caseBlock);
    }
    builder.SetInsertPoint(mergeBlock);
    popBreakTarget();
}

void CodeGen::emitTryStatement(const parser::aNode& node) {
    llvm::Function* func = builder.GetInsertBlock()->getParent();
    std::string tryLabel = getLabel(), normalLabel = getLabel(), catchLabel = getLabel(), resumeLabel = getLabel(), contLabel = getLabel();
    llvm::BasicBlock* tryBB = llvm::BasicBlock::Create(context, tryLabel, func);
    llvm::BasicBlock* normalBB = llvm::BasicBlock::Create(context, normalLabel, func);
    llvm::BasicBlock* catchBB = llvm::BasicBlock::Create(context, catchLabel, func);
    llvm::BasicBlock* resumeBB = llvm::BasicBlock::Create(context, resumeLabel, func);
    llvm::BasicBlock* contBB = llvm::BasicBlock::Create(context, contLabel, func);
    llvm::BasicBlock* finallyBB = nullptr;
    FinallyTarget* finallyTarget = nullptr;
    if (node->children.back()->kind == parser::AST_FINALLY_STATEMENT) {
        finallyBB = llvm::BasicBlock::Create(context, getLabel(), func);
        finallyTargets.emplace_back();
        finallyTarget = &finallyTargets.back();
        finallyTarget->block = finallyBB;

        finallyTarget->frameDepth = exceptionFrames.size();
        llvm::BasicBlock& entry = func->getEntryBlock();
        llvm::IRBuilder<> entryBuilder(&entry, entry.begin());
        finallyTarget->tag = entryBuilder.CreateAlloca(llvm::Type::getInt32Ty(context), nullptr, "finally.case");
        finallyStack.push_back(finallyTarget);
    }
    builder.CreateBr(tryBB);
    builder.SetInsertPoint(tryBB);

    llvm::Value* frame = pushExceptionFrame(getLabel() + "_handler");
    llvm::Value* jmp = createSetjmp(builder, exceptionFrameEnv(frame));
    builder.CreateCondBr(builder.CreateICmpEQ(jmp, llvm::ConstantInt::get(llvm::Type::getInt32Ty(context), 0)), normalBB, catchBB);
    builder.SetInsertPoint(normalBB);
    for (const auto& [name, value] : values) value->tryProtect++;
    emit(node->children[0]);
    for (const auto& [name, value] : values) value->tryProtect--;
    popExceptionFrame(frame);

    if (finallyTarget) branchIntoFinally(finallyTarget, contBB);
    else branchTo(builder, contBB);

    builder.SetInsertPoint(catchBB);

    popExceptionFrame(frame);
    llvm::Value* exceptionType = builder.CreateLoad(llvm::Type::getInt64Ty(context), __exception_hanging_type);
    llvm::SwitchInst* switch_inst = builder.CreateSwitch(exceptionType, resumeBB, node->children.size() - ((finallyBB != nullptr)?2:1));

    std::set<llvm::ConstantInt*> claimedTypes;
    for(int i=1; i<node->children.size()-((finallyBB!=nullptr)?1:0); i++) {
        llvm::BasicBlock* caseBlock = llvm::BasicBlock::Create(context, getLabel(), builder.GetInsertBlock()->getParent());

        bool catchAll = !node->children[i]->children.empty() && node->children[i]->children[0]->kind == parser::AST_ELLIPSIS_TYPE;
        std::string catchType = catchAll? "Exception" : node->children[i]->children[0]->children[0]->value;
        if(catchAll) {
            switch_inst->setDefaultDest(caseBlock);
        } else {
            for (const auto& [candidate, members] : classes) {
                if (!isSubclassOf(candidate, catchType)) continue;
                auto typeGlobal = module->getGlobalVariable("Types." + candidate);
                if (!typeGlobal) continue;
                llvm::ConstantInt* typeId = llvm::cast<llvm::ConstantInt>(typeGlobal->getInitializer());
                if (!claimedTypes.insert(typeId).second) continue;
                switch_inst->addCase(typeId, caseBlock);
            }
        }
        builder.SetInsertPoint(caseBlock);
        std::string catchName = (node->children[i]->children.size() > 2)? node->children[i]->children[1]->value : "";
        llvm::Value* exc = builder.CreateAlloca(getType(catchType), nullptr, catchName.empty()? std::to_string(getUniqueId()) : catchName);
        aValue s_exc = symbols::create_value(exc, catchType);
        std::string key = std::to_string(getUniqueId());
        values[key] = s_exc;
        s_exc->set(true, true, false);
        builder.CreateStore(builder.CreateLoad(getPtr(), __exception_hanging), exc);

        aValue shadowed = nullptr;
        if (!catchName.empty()) {
            auto shadow = values.find(catchName);
            if (shadow != values.end()) shadowed = shadow->second;
            values[catchName] = s_exc;
        }
        std::size_t outerCatchDepth = catchThrowDepth;
        if (finallyTarget) catchThrowDepth = exceptionFrames.size();
        emit(node->children[i]->children.back());
        catchThrowDepth = outerCatchDepth;
        if (!catchName.empty()) {
            if (shadowed != nullptr) values[catchName] = shadowed;
            else values.erase(catchName);
        }
        values.erase(values.find(key));
        if(finallyTarget) branchIntoFinally(finallyTarget, contBB);
        else branchTo(builder, contBB);
    }
    builder.SetInsertPoint(resumeBB);

    if (finallyTarget) {
        llvm::BasicBlock* propagateBB = llvm::BasicBlock::Create(context, getLabel(), func);
        branchIntoFinally(finallyTarget, propagateBB);
        builder.SetInsertPoint(propagateBB);
        emitLongjmpToHandler();
    } else emitLongjmpToHandler();
    if (finallyTarget) {
        builder.SetInsertPoint(finallyBB);

        finallyStack.pop_back();
        emit(node->children.back()->children[0]);
        llvm::BasicBlock* dispatchBB = llvm::BasicBlock::Create(context, getLabel(), func);
        branchTo(builder, dispatchBB);
        builder.SetInsertPoint(dispatchBB);
        llvm::SwitchInst* finallySwitchInst = builder.CreateSwitch(
            builder.CreateLoad(llvm::Type::getInt32Ty(context), finallyTarget->tag), contBB, finallyTarget->cases.size());
        for (int i = 0; i < (int)finallyTarget->cases.size(); i++)
            finallySwitchInst->addCase(builder.getInt32(i), finallyTarget->cases[i]);
    }
    builder.SetInsertPoint(contBB);
}

void CodeGen::emitThrowStatement(const parser::aNode& node) {
    llvm::BasicBlock* newBlock = llvm::BasicBlock::Create(context, getLabel(), builder.GetInsertBlock()->getParent());
    aValue excValue = emitExpression(node->children[0]);
    std::string excType = excValue->getTypeName();
    if (!isExceptionType(excType)) throw utils::InvalidExpressionException(301, {});
    builder.CreateStore(excValue->getValue(), __exception_hanging);
    builder.CreateStore(module->getGlobalVariable("Types." + excType)->getInitializer(), __exception_hanging_type);
    emitThrowJump();
    builder.SetInsertPoint(newBlock);
}

void CodeGen::emitReturn(const parser::aNode& node) {
    if(node->children.size() > 0) {
        aValue ret = emitExpression(node->children[0]);
        aValue converted = cast(ret, currentFunction->returnType, currentFunction->genericMem);
        llvm::Value* value = converted->getValue();

        llvm::AllocaInst* slot = nullptr;
        if (!finallyStack.empty()) {
            llvm::BasicBlock& fnEntry = builder.GetInsertBlock()->getParent()->getEntryBlock();
            llvm::IRBuilder<> entryBuilder(&fnEntry, fnEntry.begin());
            slot = entryBuilder.CreateAlloca(value->getType(), nullptr, "return.value");
            builder.CreateStore(value, slot);
        }

        emitExitThroughFinallys(0, [&]() {
            builder.CreateRet(slot ? builder.CreateLoad(slot->getAllocatedType(), slot, "return.load") : value);
        });
    } else {
        emitExitThroughFinallys(0, [&]() { Terminate(builder); });
    }
    exceptionFrames.clear();
    builder.SetInsertPoint(llvm::BasicBlock::Create(context, getLabel(), builder.GetInsertBlock()->getParent()));
};

std::string CodeGen::getTypeStr(const parser::aNode& typeNode) {
    std::string type = "";
    std::vector<std::string> templateOBJ;
    for(const auto& child : typeNode->children){
        if(child->value == "const") defineConst = true;
        else if(child->value == "volatile") defineVolatile = true;
        else if(child->kind == parser::AST_TYPE_TEMPLATE) {
            for(const auto& obj : child->children) templateOBJ.push_back(obj->value);
        } else type += child->value;
    }
    if(templateOBJ.size() > 0) {
        if(!isSubclassOf(type, "Generic")) throw utils::InvalidExpressionException(317, {});
        templateObjects = templateOBJ;
    }
    return type;
}

llvm::Type* CodeGen::getType(const std::string & type, bool exact) {
    if (type == "int") return llvm::Type::getInt32Ty(context);
    else if (type == "short") return llvm::Type::getInt16Ty(context);
    else if (type == "long") return llvm::Type::getInt64Ty(context);
    else if (type == "char") return llvm::Type::getInt8Ty(context);
    else if (type == "void") return llvm::Type::getVoidTy(context);
    else if (type == "float") return llvm::Type::getFloatTy(context);
    else if (type == "double") return llvm::Type::getDoubleTy(context);
    else if (type == "bool") return llvm::Type::getInt1Ty(context);
    else if (type == "byte") return llvm::Type::getInt8Ty(context);
    else return exact?types[type]:getPtr();
}

llvm::Type* CodeGen::getType(const parser::aNode& typeNode) { return getType(getTypeStr(typeNode)); }

llvm::Type* CodeGen::getPtr(){
    return llvm::PointerType::get(context, 0);
}

int CodeGen::getUniqueId() { return uniqueId++; }
std::string CodeGen::getLabel() { return "label_" + std::to_string(lableId++); }

void CodeGen::Terminate(llvm::IRBuilder<> & builder) {

    emitRestoreExceptionHandler(builder);
    if(currentFunction->returnType == "void") builder.CreateRetVoid();
    else {
        std::string type = currentFunction->returnType;
        if(type == "int") builder.CreateRet(llvm::ConstantInt::get(llvm::Type::getInt32Ty(context), 0, true));
        else if(type == "short") builder.CreateRet(llvm::ConstantInt::get(llvm::Type::getInt16Ty(context), 0, true));
        else if(type == "long") builder.CreateRet(llvm::ConstantInt::get(llvm::Type::getInt64Ty(context), 0, true));
        else if(type == "char") builder.CreateRet(llvm::ConstantInt::get(llvm::Type::getInt8Ty(context), 0, true));
        else if(type == "float") builder.CreateRet(llvm::ConstantFP::get(llvm::Type::getFloatTy(context), 0.0));
        else if(type == "double") builder.CreateRet(llvm::ConstantFP::get(llvm::Type::getDoubleTy(context), 0.0));
        else if(type == "bool") builder.CreateRet(llvm::ConstantInt::get(llvm::Type::getInt1Ty(context), 0, true));
        else if(type == "byte") builder.CreateRet(llvm::ConstantInt::get(llvm::Type::getInt8Ty(context), 0, true));
        else builder.CreateRet(llvm_nullptr);
    }
}

bool CodeGen::isExceptionType(const std::string& typeName) {
    if (types.count(typeName) == 0) return false;
    return typeName == "Exception" || isSubclassOf(typeName, "Exception");
}

llvm::Value* CodeGen::baseSubobject(llvm::Value* instance, const std::string& fromType, const std::string& toType) {
    if(classes.count(fromType) == 0 || classes.count(toType) == 0) return nullptr;
    if(fromType == toType) return instance;
    if(!isSubclassOf(fromType, toType)) return nullptr;

    std::string current = fromType;
    while(current != toType) {
        int index = -1;
        std::string next;
        for(std::size_t i = 0; i < inhers[current].size(); i++) {
            if(!isSubclassOf(inhers[current][i], toType)) continue;
            index = (int)i;
            next = inhers[current][i];
            break;
        }
        if(index < 0) return nullptr;
        instance = builder.CreateLoad(getPtr(), builder.CreateStructGEP(types[current], instance, index));
        current = next;
    }
    return instance;
}

std::pair<std::string, codegen::ClassMem*> CodeGen::resolveMemberOrigin(const std::string& typeName, codegen::ClassMem* mem) {
    std::string current = typeName;
    codegen::ClassMem* currentMem = mem;
    while(currentMem->from != 0) {
        std::size_t index = (std::size_t)currentMem->from - 1;
        if(inhers.count(current) == 0 || index >= inhers[current].size()) break;
        std::string base = inhers[current][index];
        codegen::ClassMem* next = nullptr;
        for(auto& candidate : classes[base]) {
            if(candidate->name != currentMem->name) continue;
            if(candidate->type != currentMem->type) continue;
            if(candidate->varIndex != currentMem->varIndex) continue;
            next = candidate;
            break;
        }
        if(next == nullptr) break;
        current = base;
        currentMem = next;
    }
    return {current, currentMem};
}

bool CodeGen::isSubclassOf(const std::string& child, const std::string& parent) {
    if(child == parent) return true;
    if(std::find(inhers[child].begin(), inhers[child].end(), parent) != inhers[child].end()) return true;
    for(auto& _parent : inhers[child]) if(isSubclassOf(_parent, parent)) return true;
    return false;
}

llvm::Value* CodeGen::exceptionFramePrev(llvm::Value* frame) {
    return builder.CreateStructGEP(exceptionFrameType, frame, 1);
}

llvm::Value* CodeGen::exceptionFrameEnv(llvm::Value* frame) {
    return builder.CreateStructGEP(exceptionFrameType, frame, 0);
}

llvm::Value* CodeGen::pushExceptionFrame(const std::string& name) {
    llvm::Function* func = builder.GetInsertBlock()->getParent();
    llvm::BasicBlock& entry = func->getEntryBlock();
    llvm::IRBuilder<> entryBuilder(&entry, entry.begin());
    llvm::Value* frame = entryBuilder.CreateAlloca(exceptionFrameType, nullptr, name);
    llvm::cast<llvm::AllocaInst>(frame)->setAlignment(llvm::Align(16));
    if (exceptionHandlerSaves.count(func) == 0) {
        llvm::Value* save = entryBuilder.CreateAlloca(getPtr(), nullptr, "handler_on_entry");
        entryBuilder.CreateStore(entryBuilder.CreateLoad(getPtr(), exceptionHandler), save);
        exceptionHandlerSaves[func] = save;
    }
    builder.CreateStore(builder.CreateLoad(getPtr(), exceptionHandler), exceptionFramePrev(frame));
    builder.CreateStore(frame, exceptionHandler);
    exceptionFrames.push_back(frame);
    return frame;
}

void CodeGen::popExceptionFrame(llvm::Value* frame) {
    if (builder.GetInsertBlock()->getTerminator()) return;
    builder.CreateStore(builder.CreateLoad(getPtr(), exceptionFramePrev(frame)), exceptionHandler);
    for (std::size_t i = exceptionFrames.size(); i > 0; i--) {
        if (exceptionFrames[i - 1] != frame) continue;
        exceptionFrames.erase(exceptionFrames.begin() + (i - 1));
        break;
    }
}

void CodeGen::popExceptionFramesTo(std::size_t depth) {
    if (exceptionFrames.size() <= depth) return;
    if (builder.GetInsertBlock()->getTerminator()) return;
    llvm::Value* outermost = exceptionFrames[depth];
    builder.CreateStore(builder.CreateLoad(getPtr(), exceptionFramePrev(outermost)), exceptionHandler);
    exceptionFrames.resize(depth);
}

void CodeGen::emitLongjmpToHandler() {
    llvm::Value* frame = builder.CreateLoad(getPtr(), exceptionHandler);
    builder.CreateCall(getExceptionalFunction(LONGJMP_FN), {exceptionFrameEnv(frame), builder.getInt32(1)});
    builder.CreateUnreachable();
}

void CodeGen::emitThrowJump() {
    if (catchThrowDepth == catchThrowNone) { emitLongjmpToHandler(); return; }
    emitExitThroughFinallys(catchThrowDepth, [&]() { emitLongjmpToHandler(); });
}

void CodeGen::emitRestoreExceptionHandler(llvm::IRBuilder<>& irBuilder) {
    if (!irBuilder.GetInsertBlock()) return;
    llvm::Function* func = irBuilder.GetInsertBlock()->getParent();
    auto save = exceptionHandlerSaves.find(func);
    if (save == exceptionHandlerSaves.end()) return;
    irBuilder.CreateStore(irBuilder.CreateLoad(getPtr(), save->second), exceptionHandler);
}

void CodeGen::emitRestoreExceptionHandlerToDepth(llvm::IRBuilder<>& irBuilder, std::size_t depth) {
    if (!irBuilder.GetInsertBlock()) return;
    llvm::Function* func = irBuilder.GetInsertBlock()->getParent();
    if (depth > 0 && depth <= exceptionFrames.size()) {
        irBuilder.CreateStore(exceptionFrames[depth - 1], exceptionHandler);
        return;
    }
    auto save = exceptionHandlerSaves.find(func);
    if (save == exceptionHandlerSaves.end()) return;
    irBuilder.CreateStore(irBuilder.CreateLoad(getPtr(), save->second), exceptionHandler);
}

void CodeGen::pushBreakTarget(llvm::BasicBlock* target) {
    breakStack.push(target);
    breakExceptionDepth.push(exceptionFrames.size());
}

void CodeGen::popBreakTarget() {
    breakStack.pop();
    breakExceptionDepth.pop();
}

void CodeGen::pushContinueTarget(llvm::BasicBlock* target) {
    continueStack.push(target);
    continueExceptionDepth.push(exceptionFrames.size());
}

void CodeGen::popContinueTarget() {
    continueStack.pop();
    continueExceptionDepth.pop();
}

void CodeGen::emitBreak() {
    std::size_t depth = breakExceptionDepth.empty()? exceptionFrames.size() : breakExceptionDepth.top();
    llvm::BasicBlock* target = breakStack.top();
    emitExitThroughFinallys(depth, [&]() { builder.CreateBr(target); });

    builder.SetInsertPoint(llvm::BasicBlock::Create(context, getLabel(), builder.GetInsertBlock()->getParent()));
}

void CodeGen::emitContinue() {
    std::size_t depth = continueExceptionDepth.empty()? exceptionFrames.size() : continueExceptionDepth.top();
    llvm::BasicBlock* target = continueStack.top();
    emitExitThroughFinallys(depth, [&]() { builder.CreateBr(target); });
    builder.SetInsertPoint(llvm::BasicBlock::Create(context, getLabel(), builder.GetInsertBlock()->getParent()));
}

void CodeGen::branchIntoFinally(FinallyTarget* target, llvm::BasicBlock* resume) {
    int index = (int)target->cases.size();
    target->cases.push_back(resume);
    builder.CreateStore(builder.getInt32(index), target->tag);
    builder.CreateBr(target->block);
}

void CodeGen::emitExitThroughFinallys(std::size_t destinationDepth, const std::function<void()>& finish) {
    std::vector<FinallyTarget*> leaving;
    for (std::size_t i = finallyStack.size(); i > 0; i--) {
        FinallyTarget* target = finallyStack[i - 1];
        if (target->frameDepth < destinationDepth) continue;
        leaving.push_back(target);
    }

    popExceptionFramesTo(destinationDepth);
    for (FinallyTarget* target : leaving) {
        llvm::BasicBlock* after = llvm::BasicBlock::Create(context, getLabel(), builder.GetInsertBlock()->getParent());
        int index = (int)target->cases.size();
        target->cases.push_back(after);
        builder.CreateStore(builder.getInt32(index), target->tag);
        builder.CreateBr(target->block);
        builder.SetInsertPoint(after);
    }
    finish();
}

llvm::Function* CodeGen::getExceptionalFunction(ExceptionalFnType type) {
    switch (type) {
        case SETJMP_FN: {

#if defined(_WIN32)
            const bool seh = true;
#else
            const bool seh = llvm::Triple(module->getTargetTriple()).isOSWindows();
#endif
            llvm::FunctionType *setjmpTy = seh
                ? llvm::FunctionType::get(llvm::Type::getInt32Ty(context), {getPtr(), getPtr()}, false)
                : llvm::FunctionType::get(llvm::Type::getInt32Ty(context), {getPtr()}, false);
            llvm::Function *setjmpFn = llvm::cast<llvm::Function>(
                module->getOrInsertFunction(seh ? "_setjmpex" : "setjmp", setjmpTy).getCallee());
            setjmpFn->addFnAttr(llvm::Attribute::ReturnsTwice);
            return setjmpFn;
        }
        case LONGJMP_FN: {
            llvm::FunctionType *longjmpTy = llvm::FunctionType::get(llvm::Type::getVoidTy(context), {getPtr(), llvm::Type::getInt32Ty(context)}, false);
            llvm::Function *longjmpFn = llvm::cast<llvm::Function>(module->getOrInsertFunction("longjmp", longjmpTy).getCallee());
            longjmpFn->addFnAttr(llvm::Attribute::NoReturn);
            return longjmpFn;
        }
        default: throw utils::SyntaxErrorException(356, {});
    }
}

llvm::CallInst* CodeGen::createSetjmp(llvm::IRBuilder<>& builder, llvm::Value* buffer) {
    llvm::Function *fn = getExceptionalFunction(SETJMP_FN);
    if (fn->arg_size() == 1 || fn->isVarArg())
        return builder.CreateCall(fn, {buffer});

    llvm::Function *frameAddress = llvm::Intrinsic::getDeclaration(
        module.get(), llvm::Intrinsic::frameaddress, {getPtr()});
    return builder.CreateCall(fn, {buffer, builder.CreateCall(frameAddress, {builder.getInt32(0)})});
}

llvm::Value* CodeGen::makeString(llvm::Value* data, llvm::Value* length) {
    llvm::Value* instance = allocGcObject(builder, module.get(), types["String"], getPtr(), DL, false);
    llvm::GlobalVariable* totVar = module->getGlobalVariable("__tot");
    if (!totVar) totVar = new llvm::GlobalVariable(*module.get(), builder.getInt64Ty(), false, llvm::GlobalValue::ExternalLinkage, builder.getInt64(0), "__tot");
    llvm::Value* newTot = builder.CreateAdd(builder.CreateLoad(builder.getInt64Ty(), totVar), builder.getInt64(1));
    builder.CreateStore(newTot, totVar);
    builder.CreateStore(newTot, builder.CreateStructGEP(types["String"], instance, 0));
    builder.CreateStore(data, builder.CreateStructGEP(types["String"], instance, 1));
    builder.CreateStore(length, builder.CreateStructGEP(types["String"], instance, 2));
    builder.CreateStore(builder.CreateAdd(length, builder.getInt32(1)), builder.CreateStructGEP(types["String"], instance, 3));
    return instance;
}

aValue CodeGen::getString(const std::string& str) {
    size_t len = str.size();
    llvm::FunctionType* gcNewRawTy = llvm::FunctionType::get(getPtr(), {builder.getInt64Ty()}, false);
    llvm::Function* gcNewRawFn = llvm::cast<llvm::Function>(module->getOrInsertFunction("__cabbagelang_gc_new_raw", gcNewRawTy).getCallee());
    llvm::Value* data = builder.CreateCall(gcNewRawFn, {builder.getInt64(len + 1)});
    llvm::Value* srcPtr = builder.CreateGlobalString(str);
    builder.CreateMemCpy(data, llvm::MaybeAlign(1), srcPtr, llvm::MaybeAlign(1), builder.getInt64(len + 1));
    return symbols::create_value(makeString(data, builder.getInt32(len)), "String");
}

aValue CodeGen::getString(llvm::Value* srcPtr, int strSize) {
    llvm::FunctionType* gcNewRawTy = llvm::FunctionType::get(getPtr(), {builder.getInt64Ty()}, false);
    llvm::Function* gcNewRawFn = llvm::cast<llvm::Function>(module->getOrInsertFunction("__cabbagelang_gc_new_raw", gcNewRawTy).getCallee());
    llvm::Value* newData = builder.CreateCall(gcNewRawFn, {builder.getInt64(strSize)});
    builder.CreateMemCpy(newData, llvm::MaybeAlign(1), srcPtr, llvm::MaybeAlign(1), builder.getInt64(strSize));
    return symbols::create_value(makeString(newData, builder.getInt32(strSize - 1)), "String");
}

aValue CodeGen::getSystemArgsValue() {
    if (currentArgsBundle) return symbols::create_value(currentArgsBundle, "Array");
    if (currentFunction && currentFunction->name == "Main.main") return buildArgvArray();
    return newArray(DL.getTypeAllocSize(types["Generic"]));
}

aValue CodeGen::newArray(int elemSize) {
    llvm::Value* instance = allocGcObject(builder, module.get(), types["Array"], getPtr(), DL);
    aValue array = symbols::create_value(instance, "Array");
    callFunc("Array", "__init__", {array, symbols::create_value(builder.getInt32(elemSize), "int")});
    return array;
}

aValue CodeGen::boxObject(aValue value, std::vector<std::string> genericMembers) {
    std::string typeName = value->getTypeName();
    llvm::Value* instance = allocGcObject(builder, module.get(), types["Generic"], getPtr(), DL);
    builder.CreateStore(module->getGlobalVariable("Types."+typeName)->getInitializer(), builder.CreateStructGEP(types["Generic"], instance, 0));
    llvm::Value* dataSize = llvm::ConstantInt::get(builder.getInt64Ty(), DL.getTypeAllocSize(types[typeName]));
    llvm::Value* dataPtr = allocGcObject(builder, module.get(), types[typeName], getPtr(), DL, false);
    llvm::Value* source = value->getValue();
    if (typeName == "String" && !value->isSimple()) {
        llvm::GlobalVariable* emptyString = module->getGlobalVariable("__cabbagelang_empty_string");
        if (emptyString)
            source = builder.CreateSelect(
                builder.CreateICmpEQ(source, llvm::ConstantPointerNull::get(llvm::cast<llvm::PointerType>(getPtr()))),
                emptyString, source);
    }
    if (!value->isSimple()) builder.CreateMemCpy(dataPtr, llvm::MaybeAlign(1), source, llvm::MaybeAlign(1), dataSize, value->isVolatile());
    else builder.CreateStore(value->getValue(), dataPtr);
    builder.CreateStore(dataPtr, builder.CreateStructGEP(types["Generic"], instance, 1));
    aValue ret = symbols::create_value(instance, "Generic");
    values[std::to_string(getUniqueId())] = ret;
    ret->set(false, true, false);
    ret->genericMem = genericMembers;
    return ret;
}

aValue CodeGen::boxValue(aValue value) {

    if (isSubclassOf(value->getTypeName(), "Refer")) return boxObject(value, {});
    if (value->getTypeName() == "null") {

        llvm::Value* instance = allocGcObject(builder, module.get(), types["Generic"], getPtr(), DL);
        builder.CreateStore(builder.getInt64(0), builder.CreateStructGEP(types["Generic"], instance, 0));
        builder.CreateStore(builder.getInt64(0), builder.CreateStructGEP(types["Generic"], instance, 1));
        aValue ret = symbols::create_value(instance, "Generic");
        ret->set(false, true, false);
        return ret;
    }
    return cast(value, "Generic", {});
}

aValue CodeGen::makeRefer(aValue value) {

    if(value->isElementSlot()) {
        llvm::Function* func = builder.GetInsertBlock()->getParent();
        llvm::BasicBlock* nonNullBlock = llvm::BasicBlock::Create(context, getLabel(), func);
        llvm::BasicBlock* nullBlock = llvm::BasicBlock::Create(context, getLabel(), func);
        llvm::BasicBlock* boundBlock = llvm::BasicBlock::Create(context, getLabel(), func);
        llvm::BasicBlock* outOfRangeBlock = llvm::BasicBlock::Create(context, getLabel(), func);
        llvm::Value* ownerArray = value->getElementArray();
        builder.CreateCondBr(builder.CreateIsNull(ownerArray), nullBlock, nonNullBlock);
        builder.SetInsertPoint(nullBlock);
        emitRuntimeThrow("cannot bind a Refer to an element of a null container", "NullPointerException");
        builder.SetInsertPoint(nonNullBlock);
        builder.CreateCondBr(builder.CreateIsNull(value->getValue()), outOfRangeBlock, boundBlock);
        builder.SetInsertPoint(outOfRangeBlock);
        emitRuntimeThrow("index out of range: the container holds no element there", "RangeException");
        builder.SetInsertPoint(boundBlock);
    }
    llvm::Value* slot = nullptr;
    if(value->isVariable()) slot = value->getVariable();
    else if(value->isElementSlot()) {

        slot = value->getValue();
    } else if(value->isStringSlot()) {

        llvm::Value* owner = value->getStringOwner();
        llvm::Value* index = value->getElementIndex();
        llvm::Function* func = builder.GetInsertBlock()->getParent();
        llvm::BasicBlock* nonNullBlock = llvm::BasicBlock::Create(context, getLabel(), func);
        llvm::BasicBlock* nullBlock = llvm::BasicBlock::Create(context, getLabel(), func);
        builder.CreateCondBr(builder.CreateIsNull(owner), nullBlock, nonNullBlock);
        builder.SetInsertPoint(nullBlock);
        emitRuntimeThrow("cannot bind a Refer to a character of a null String", "NullPointerException");
        builder.SetInsertPoint(nonNullBlock);
        llvm::BasicBlock* liveBlock = llvm::BasicBlock::Create(context, getLabel(), func);
        llvm::BasicBlock* rangeBlock = llvm::BasicBlock::Create(context, getLabel(), func);
        llvm::Value* length = builder.CreateLoad(builder.getInt32Ty(),
                                                 builder.CreateStructGEP(types["String"], owner, 2));
        builder.CreateCondBr(builder.CreateICmpULT(index, length), liveBlock, rangeBlock);
        builder.SetInsertPoint(rangeBlock);
        emitRuntimeThrow("String index out of range", "RangeException");
        builder.SetInsertPoint(liveBlock);
        llvm::Value* data = builder.CreateLoad(getPtr(), builder.CreateStructGEP(types["String"], owner, 1));
        slot = builder.CreateGEP(builder.getInt8Ty(), data, builder.CreateSExt(index, builder.getInt64Ty()));
    } else {
        slot = builder.CreateAlloca(value->getValue()->getType());
        builder.CreateStore(value->getValue(), slot);
    }

    llvm::Value* instance = allocGcObject(builder, module.get(), types["Refer"], getPtr(), DL, false);
    aValue object = symbols::create_value(instance, "Refer");
    callFunc("Refer", "__init__", {object});

    llvm::Value* typeHash = value->getTypeName() == "null"?
        builder.getInt64(0) : module->getGlobalVariable("Types."+value->getTypeName())->getInitializer();
    builder.CreateStore(typeHash, builder.CreateStructGEP(types["Refer"], instance, 1));
    builder.CreateStore(slot, builder.CreateStructGEP(types["Refer"], instance, 2));

    llvm::Value* ownerArray = llvm::ConstantPointerNull::get(llvm::cast<llvm::PointerType>(getPtr()));
    llvm::Value* ownerIndex = builder.getInt32(0);
    llvm::Value* ownerData = ownerArray;
    if(value->isElementSlot()) {
        ownerArray = value->getElementArray();
        ownerIndex = builder.CreateIntCast(value->getElementIndex(), builder.getInt32Ty(), true);

        if(!value->isContainerElementSlot())
            ownerData = builder.CreateLoad(getPtr(), builder.CreateStructGEP(types["Array"], ownerArray, 1));
    }
    builder.CreateStore(ownerArray, builder.CreateStructGEP(types["Refer"], instance, 3));
    builder.CreateStore(ownerIndex, builder.CreateStructGEP(types["Refer"], instance, 4));
    builder.CreateStore(ownerData, builder.CreateStructGEP(types["Refer"], instance, 5));

    llvm::Value* slotSize = nullptr;
    if(value->isElementSlot() && value->isContainerElementSlot())

        slotSize = builder.getInt64(DL.getTypeAllocSize(types["Generic"]));
    else if(value->isElementSlot())
        slotSize = builder.CreateZExt(builder.CreateLoad(builder.getInt32Ty(),
                                        builder.CreateStructGEP(types["Array"], ownerArray, 4)),
                                      builder.getInt64Ty());
    else if(value->getTypeName() == "null")
        slotSize = builder.getInt64(0);
    else
        slotSize = builder.getInt64(DL.getTypeAllocSize(getType(value->getTypeName())));
    builder.CreateStore(slotSize, builder.CreateStructGEP(types["Refer"], instance, 6));

    aValue ret = symbols::create_value(instance, "Refer");
    values[std::to_string(getUniqueId())] = ret;
    ret->set(false, true, false);
    return ret;
}

aValue CodeGen::makeFunctionObject(aValue function) {
    llvm::Function* callee = llvm::cast<llvm::Function>(function->getValue());
    std::string name = callee->getName().str();
    if (functions.count(name) == 0) throw utils::InvalidExpressionException(328, {name});
    Function* meta = functions[name];

    if (meta->hasEllipsis || callee->getFunctionType()->getNumParams() != meta->arguments.size())
        throw utils::InvalidExpressionException(413, {name});
    bool nonStatic = callee->getFunctionType()->getNumParams() > 0 && callee->getArg(0)->getName().str() == "self";
    size_t first = nonStatic? 1 : 0;

    std::vector<uint64_t> descriptors;
    std::vector<uint64_t> classes;
    for (size_t i = first; i < meta->arguments.size(); i++) {
        descriptors.push_back(getABIDescriptor(meta->arguments[i]->type));
        classes.push_back(getClassTypeId(module.get(), meta->arguments[i]->type));
    }

    llvm::Value* instance = allocGcObject(builder, module.get(), types["Function"], getPtr(), DL, false);
    aValue object = symbols::create_value(instance, "Function");
    callFunc("Function", "__init__", {object});
    builder.CreateStore(builder.CreatePtrToInt(callee, builder.getInt64Ty()), builder.CreateStructGEP(types["Function"], instance, 1));

    builder.CreateStore(nonStatic? builder.CreatePtrToInt(self, builder.getInt64Ty()) : builder.getInt64(0),
                        builder.CreateStructGEP(types["Function"], instance, 2));
    builder.CreateStore(builder.getInt64(getABIDescriptor(meta->returnType)), builder.CreateStructGEP(types["Function"], instance, 3));
    builder.CreateStore(builder.getInt64(descriptors.size()), builder.CreateStructGEP(types["Function"], instance, 4));
    builder.CreateStore(builder.getInt64(nonStatic? 1 : 0), builder.CreateStructGEP(types["Function"], instance, 5));
    builder.CreateStore(functionSignature(name, descriptors), builder.CreateStructGEP(types["Function"], instance, 6));

    builder.CreateStore(functionClassIds(name, classes), builder.CreateStructGEP(types["Function"], instance, 7));
    values[std::to_string(getUniqueId())] = object;
    object->set(false, true, false);
    return object;
}

llvm::Value* CodeGen::functionSignature(const std::string& name, const std::vector<uint64_t>& descriptors) {
    auto cached = functionSignatures.find(name);
    if (cached != functionSignatures.end()) return cached->second;

    if (descriptors.empty()) {
        llvm::Value* nothing = llvm::ConstantPointerNull::get(llvm::cast<llvm::PointerType>(getPtr()));
        functionSignatures[name] = nothing;
        return nothing;
    }
    std::vector<llvm::Constant*> elements;
    for (uint64_t descriptor : descriptors) elements.push_back(builder.getInt64(descriptor));
    llvm::ArrayType* arrayType = llvm::ArrayType::get(builder.getInt64Ty(), elements.size());
    llvm::GlobalVariable* array = new llvm::GlobalVariable(
        *module, arrayType, true, llvm::GlobalValue::PrivateLinkage,
        llvm::ConstantArray::get(arrayType, elements),
        "Function.signature." + std::to_string(functionSignatures.size()));
    array->setUnnamedAddr(llvm::GlobalValue::UnnamedAddr::Global);

    functionSignatures[name] = array;
    return array;
}

llvm::Value* CodeGen::functionClassIds(const std::string& name, const std::vector<uint64_t>& classes) {
    auto cached = functionClassIdsCache.find(name);
    if (cached != functionClassIdsCache.end()) return cached->second;

    if (classes.empty()) {
        llvm::Value* nothing = llvm::ConstantPointerNull::get(llvm::cast<llvm::PointerType>(getPtr()));
        functionClassIdsCache[name] = nothing;
        return nothing;
    }
    std::vector<llvm::Constant*> elements;
    for (uint64_t id : classes) elements.push_back(builder.getInt64(id));
    llvm::ArrayType* arrayType = llvm::ArrayType::get(builder.getInt64Ty(), elements.size());
    llvm::GlobalVariable* array = new llvm::GlobalVariable(
        *module, arrayType, true, llvm::GlobalValue::PrivateLinkage,
        llvm::ConstantArray::get(arrayType, elements),
        "Function.classes." + std::to_string(functionClassIdsCache.size()));
    array->setUnnamedAddr(llvm::GlobalValue::UnnamedAddr::Global);
    functionClassIdsCache[name] = array;
    return array;
}

aValue CodeGen::packArgs(const std::vector<aValue>& extras) {
    aValue array = newArray(DL.getTypeAllocSize(types["Generic"]));
    for (const aValue& extra : extras) callFunc("Array", "push_back", {array, boxValue(extra)});
    return array;
}

aValue CodeGen::getStringFromCStr(llvm::Value* cstr) {
    llvm::FunctionType* strlenTy = llvm::FunctionType::get(builder.getInt64Ty(), {getPtr()}, false);
    llvm::Function* strlenFn = llvm::cast<llvm::Function>(module->getOrInsertFunction("strlen", strlenTy).getCallee());
    llvm::Value* length = builder.CreateCall(strlenFn, {cstr});
    llvm::Value* size = builder.CreateAdd(length, builder.getInt64(1));

    llvm::FunctionType* gcNewRawTy = llvm::FunctionType::get(getPtr(), {builder.getInt64Ty()}, false);
    llvm::Function* gcNewRawFn = llvm::cast<llvm::Function>(module->getOrInsertFunction("__cabbagelang_gc_new_raw", gcNewRawTy).getCallee());
    llvm::Value* data = builder.CreateCall(gcNewRawFn, {size});
    builder.CreateMemCpy(data, llvm::MaybeAlign(1), cstr, llvm::MaybeAlign(1), size);

    return symbols::create_value(makeString(data, builder.CreateTrunc(length, builder.getInt32Ty())), "String");
}

aValue CodeGen::buildArgvArray() {
    llvm::Value* argc = builder.CreateLoad(builder.getInt32Ty(), module->getGlobalVariable("__system_argc"));
    llvm::Value* argv = builder.CreateLoad(getPtr(), module->getGlobalVariable("__system_argv"));
    aValue array = newArray(DL.getTypeAllocSize(types["Generic"]));

    llvm::BasicBlock* preBlock = builder.GetInsertBlock();
    llvm::BasicBlock* condBlock = llvm::BasicBlock::Create(context, getLabel(), preBlock->getParent());
    llvm::BasicBlock* bodyBlock = llvm::BasicBlock::Create(context, getLabel(), preBlock->getParent());
    llvm::BasicBlock* endBlock = llvm::BasicBlock::Create(context, getLabel(), preBlock->getParent());
    builder.CreateBr(condBlock);

    builder.SetInsertPoint(condBlock);
    llvm::PHINode* index = builder.CreatePHI(builder.getInt32Ty(), 2, "argi");
    index->addIncoming(builder.getInt32(0), preBlock);
    builder.CreateCondBr(builder.CreateICmpSLT(index, argc), bodyBlock, endBlock);

    builder.SetInsertPoint(bodyBlock);
    llvm::Value* offset = builder.CreateSExt(index, builder.getInt64Ty());
    llvm::Value* argPtr = builder.CreateLoad(getPtr(), builder.CreateGEP(getPtr(), argv, offset));
    callFunc("Array", "push_back", {array, boxValue(getStringFromCStr(argPtr))});
    llvm::BasicBlock* bodyEnd = builder.GetInsertBlock();
    llvm::Value* next = builder.CreateAdd(index, builder.getInt32(1));
    builder.CreateBr(condBlock);
    index->addIncoming(next, bodyEnd);

    builder.SetInsertPoint(endBlock);
    return array;
}

bool CodeGen::canCast(const std::string & from, const std::string & to, std::vector<std::string> genericMembers) {

    if(from == to) return true;
    if(isSubclassOf(to, "Generic")) {
        bool notFound = false;
        for(auto mem : genericMembers) {
            if(mem == "!" || mem == "&&" || mem == "||") {}
            else if(from == "int" || from == "short" || from == "long" || from == "float" || from == "double") {
                if(mem == "++" || mem == "--" || mem == "!" || mem == "~" || mem == "+" || mem == "-" || mem == "*" || mem == "&" || mem == "|" || mem == "^" || mem == "==" || mem == "!=" || mem == "<" || mem == ">" || mem == "<=" || mem == ">=" || mem == "<<" || mem == ">>" || mem == "%" || mem == "/" || mem == "&&" || mem == "||" || mem == "!"){}
                else notFound = true;
            } else if(!(from == "int" || from == "short" || from == "long" || from == "char" || from == "void" || from == "float" || from == "double" || from == "bool" || from == "byte")) {
                if(getOptFunc(from, mem) != std::make_pair<std::string, std::string>(".", ".")) {}
                else {
                    notFound = true;
                    for(auto element : classes[from]) {
                        if(element->name == mem) { notFound = false; if(element->access != PUBLIC) notFound = true; break; }
                    }
                }
            } else notFound = true;
        }
        if(notFound) return false;
        return true;
    } else if(isSubclassOf(from, "Generic") && (to == "int" || to == "short" || to == "long" || to == "char" || to == "void" || to == "float" || to == "double" || to == "bool" || to == "byte" || classes.count(to) != 0)) {

        return true;
    }

    if(to == "Refer" && from != "void" && from != "null") return true;
    if(from == "Refer" && to != "Refer" && to != "void" && to != "null")
        return classes.count(to) != 0 || to == "int" || to == "short" || to == "long" || to == "char" || to == "byte" || to == "bool" || to == "float" || to == "double";
    if(from == "null" && classes.count(to) != 0) return true;

    if(from == "bool" && (to == "int" || to == "short" || to == "long" || to == "byte" || to == "char" || to == "float" || to == "double")) return true;
    if(from == "void" || to == "void") return false;

    if(classes.count(from) != 0 && classes.count(to) != 0 && isSubclassOf(from, to)) return true;
    if(classes.count(from) == 0 && classes.count(to) == 0) return true;
    if(from == to) return true;
    if(funcExists("cast", from + "." + to)) return true;
    if(from == "char") { if (funcExists("cast", "byte." + to)) return true; }
    else if(from == "byte") { if (funcExists("cast", "char." + to)) return true; }
    else if(to == "char") { if (funcExists("cast", from + ".byte")) return true; }
    else if(to == "byte") { if (funcExists("cast", from + ".char")) return true; }

    return false;
}

aValue CodeGen::cast(aValue from, const std::string& toType, std::vector<std::string> genericMembers) {
    std::string fromType = from->getTypeName();

    if (toType == "Function" && fromType != "Function" && llvm::isa<llvm::Function>(from->getValue()))
        return makeFunctionObject(from);
    if(!canCast(fromType, toType, genericMembers)) throw utils::InvalidExpressionException(402, {fromType, toType});
    if(fromType == toType) return from;
    if (toType == "Refer" && fromType != "Refer") {

        if (isSubclassOf(fromType, "Generic")) {
            llvm::Value* box = from->getValue();
            llvm::Value* boxedRefer = builder.CreateICmpEQ(
                builder.CreateLoad(llvm::Type::getInt64Ty(context), builder.CreateStructGEP(types["Generic"], box, 0)),
                module->getGlobalVariable("Types.Refer")->getInitializer()
            );
            llvm::Function* parent = builder.GetInsertBlock()->getParent();
            llvm::BasicBlock* unwrapBlock = llvm::BasicBlock::Create(context, getLabel(), parent);
            llvm::BasicBlock* bindBlock = llvm::BasicBlock::Create(context, getLabel(), parent);
            llvm::BasicBlock* mergeBlock = llvm::BasicBlock::Create(context, getLabel(), parent);
            builder.CreateCondBr(boxedRefer, unwrapBlock, bindBlock);

            builder.SetInsertPoint(unwrapBlock);
            llvm::Value* unwrapped = builder.CreateLoad(getPtr(), builder.CreateStructGEP(types["Generic"], box, 1));
            builder.CreateBr(mergeBlock);
            llvm::BasicBlock* unwrapEnd = builder.GetInsertBlock();

            builder.SetInsertPoint(bindBlock);
            llvm::Value* bound = makeRefer(from)->getValue();
            builder.CreateBr(mergeBlock);
            llvm::BasicBlock* bindEnd = builder.GetInsertBlock();

            builder.SetInsertPoint(mergeBlock);
            llvm::PHINode* instance = builder.CreatePHI(getPtr(), 2, "refer");
            instance->addIncoming(unwrapped, unwrapEnd);
            instance->addIncoming(bound, bindEnd);
            aValue merged = symbols::create_value(instance, "Refer");
            values[std::to_string(getUniqueId())] = merged;
            merged->set(false, true, false);
            return merged;
        }
        return makeRefer(from);
    }
    if (fromType == "Refer" && !isSubclassOf(toType, "Refer")) {

        guardElementRefer(from->getValue());
        llvm::Value* slot = builder.CreateLoad(getPtr(), builder.CreateStructGEP(types["Refer"], from->getValue(), 2));
        llvm::Value* storedHash = builder.CreateLoad(llvm::Type::getInt64Ty(context), builder.CreateStructGEP(types["Refer"], from->getValue(), 1));
        llvm::Value* wantHash = module->getGlobalVariable("Types."+toType)->getInitializer();
        llvm::Function* parent = builder.GetInsertBlock()->getParent();
        llvm::BasicBlock* castBlock = llvm::BasicBlock::Create(context, getLabel(), parent);
        llvm::BasicBlock* throwBlock = llvm::BasicBlock::Create(context, getLabel(), parent);
        llvm::BasicBlock* unboxGate = nullptr;
        llvm::BasicBlock* unboxCheck = nullptr;
        llvm::BasicBlock* unboxBlock = nullptr;
        llvm::BasicBlock* mergeBlock = nullptr;

        bool canUnbox = classes.count(toType) == 0 && !isSubclassOf(toType, "Generic");
        if (!canUnbox) {

            builder.CreateCondBr(builder.CreateICmpEQ(storedHash, wantHash), castBlock, throwBlock);
        } else {
            unboxGate = llvm::BasicBlock::Create(context, getLabel(), parent);
            unboxCheck = llvm::BasicBlock::Create(context, getLabel(), parent);
            unboxBlock = llvm::BasicBlock::Create(context, getLabel(), parent);
            mergeBlock = llvm::BasicBlock::Create(context, getLabel(), parent);
            builder.CreateCondBr(builder.CreateICmpEQ(storedHash, wantHash), castBlock, unboxGate);

            builder.SetInsertPoint(unboxGate);
            builder.CreateCondBr(builder.CreateICmpEQ(storedHash, module->getGlobalVariable("Types.Generic")->getInitializer()), unboxCheck, throwBlock);
            builder.SetInsertPoint(unboxCheck);

            llvm::Value* slotOwner = builder.CreateLoad(getPtr(),
                                         builder.CreateStructGEP(types["Refer"], from->getValue(), 3));
            llvm::Value* box = builder.CreateSelect(builder.CreateIsNotNull(slotOwner), slot,
                                                    builder.CreateLoad(getPtr(), slot));
            llvm::Value* boxHash = builder.CreateLoad(llvm::Type::getInt64Ty(context), builder.CreateStructGEP(types["Generic"], box, 0));
            builder.CreateCondBr(builder.CreateICmpEQ(boxHash, wantHash), unboxBlock, throwBlock);
            builder.SetInsertPoint(unboxBlock);
            llvm::Value* payload = builder.CreateLoad(getPtr(), builder.CreateStructGEP(types["Generic"], box, 1));
            builder.CreateBr(mergeBlock);
            builder.SetInsertPoint(castBlock);
            builder.CreateBr(mergeBlock);
            llvm::BasicBlock* castEnd = builder.GetInsertBlock();
            builder.SetInsertPoint(mergeBlock);
            llvm::PHINode* address = builder.CreatePHI(getPtr(), 2, "target");
            address->addIncoming(slot, castEnd);
            address->addIncoming(payload, unboxBlock);
            slot = address;
        }

        builder.SetInsertPoint(throwBlock);
        emitRuntimeThrow("cannot read this refer as \"" + toType + "\": it is bound to a different type",
                         "TypeException");
        builder.SetInsertPoint(mergeBlock != nullptr? mergeBlock : castBlock);
        aValue ret = symbols::create_value(slot, toType);
        ret->set(true, false, false);

        if (isSubclassOf(toType, "Generic")) ret->genericMem = genericMembers;
        return ret;
    }
    if (toType != "Refer" && isSubclassOf(toType, "Refer")) {
        llvm::Value* typeJudge = builder.CreateICmpEQ(
            builder.CreateLoad(llvm::Type::getInt64Ty(context), builder.CreateStructGEP(types["Refer"], from->getValue(), 1)),
            module->getGlobalVariable("Types."+toType)->getInitializer()
        );
        llvm::BasicBlock* castBlock = llvm::BasicBlock::Create(context, getLabel(), builder.GetInsertBlock()->getParent());
        llvm::BasicBlock* throwBlock = llvm::BasicBlock::Create(context, getLabel(), builder.GetInsertBlock()->getParent());
        builder.CreateCondBr(typeJudge, castBlock, throwBlock);
        builder.SetInsertPoint(throwBlock);
        emitRuntimeThrow("cannot read this refer as \"" + toType + "\": it is bound to a different type",
                         "TypeException");
        builder.SetInsertPoint(castBlock);
        llvm::Value* instance = builder.CreateLoad(getType(toType, true), builder.CreateStructGEP(types["Refer"], from->getValue(), 2));
        aValue ret = symbols::create_value(instance, toType);
        ret->set(false, true, false);
        return ret;
    }
    if(isSubclassOf(toType, "Generic")) {

        if (fromType == "null") {
            llvm::Value* nullInstance = allocGcObject(builder, module.get(), types["Generic"], getPtr(), DL);
            builder.CreateStore(builder.getInt64(0), builder.CreateStructGEP(types["Generic"], nullInstance, 0));
            builder.CreateStore(llvm::ConstantPointerNull::get((llvm::PointerType*)getPtr()), builder.CreateStructGEP(types["Generic"], nullInstance, 1));
            aValue ret = symbols::create_value(nullInstance, "Generic");
            values[std::to_string(getUniqueId())] = ret;
            ret->set(false, true, false);
            ret->genericMem = genericMembers;
            return ret;
        }
        return boxObject(from, genericMembers);
    } else if(isSubclassOf(fromType, "Generic")) {
        llvm::Function* castFunc = builder.GetInsertBlock()->getParent();
        llvm::Value* boxedType = builder.CreateLoad(llvm::Type::getInt64Ty(context), builder.CreateStructGEP(types["Generic"], from->getValue(), 0));

        llvm::Value* dataPtr = builder.CreateLoad(getPtr(), builder.CreateStructGEP(types["Generic"], from->getValue(), 1));
        bool isObjectTarget = classes.count(toType) != 0 || toType == "void" || toType == "Generic";
        llvm::Type* toTypeLLVM = isObjectTarget? nullptr : getType(toType);

        bool acceptsBoxedBool = !isObjectTarget && toType != "bool" &&
                                (toTypeLLVM->isIntegerTy() || toTypeLLVM->isFloatingPointTy());

        llvm::BasicBlock* castBlock = llvm::BasicBlock::Create(context, getLabel(), castFunc);
        llvm::BasicBlock* throwBlock = llvm::BasicBlock::Create(context, getLabel(), castFunc);
        llvm::BasicBlock* boolBlock = acceptsBoxedBool? llvm::BasicBlock::Create(context, getLabel(), castFunc) : nullptr;
        llvm::BasicBlock* boolCastBlock = acceptsBoxedBool? llvm::BasicBlock::Create(context, getLabel(), castFunc) : nullptr;
        llvm::BasicBlock* mergeBlock = acceptsBoxedBool? llvm::BasicBlock::Create(context, getLabel(), castFunc) : nullptr;
        llvm::Value* boolCastValue = nullptr;

        builder.CreateCondBr(builder.CreateICmpEQ(boxedType, module->getGlobalVariable("Types."+toType)->getInitializer()),
                             castBlock, acceptsBoxedBool? boolBlock : throwBlock);
        if(acceptsBoxedBool) {

            builder.SetInsertPoint(boolBlock);
            builder.CreateCondBr(builder.CreateICmpEQ(boxedType, module->getGlobalVariable("Types.bool")->getInitializer()),
                                 boolCastBlock, throwBlock);
            builder.SetInsertPoint(boolCastBlock);
            llvm::Value* flag = builder.CreateLoad(llvm::Type::getInt1Ty(context), dataPtr);
            boolCastValue = toTypeLLVM->isIntegerTy()? builder.CreateZExt(flag, toTypeLLVM)
                                                     : builder.CreateUIToFP(flag, toTypeLLVM);
            builder.CreateBr(mergeBlock);
        }
        builder.SetInsertPoint(throwBlock);
        emitRuntimeThrow("cannot read this boxed value as \"" + toType + "\": it holds a different type",
                         "TypeException");
        builder.SetInsertPoint(castBlock);
        llvm::Value* casted = isObjectTarget? dataPtr : builder.CreateLoad(toTypeLLVM, dataPtr);
        if(acceptsBoxedBool) {
            builder.CreateBr(mergeBlock);
            builder.SetInsertPoint(mergeBlock);
            llvm::PHINode* phi = llvm::PHINode::Create(toTypeLLVM, 2);
            builder.Insert(phi);
            phi->addIncoming(casted, castBlock);
            phi->addIncoming(boolCastValue, boolCastBlock);
            casted = phi;
        }
        aValue ret = symbols::create_value(casted, toType);
        ret->set(false, true, false);
        return ret;
    }

    if (fromType == "bool" && classes.count(toType) == 0) {
        llvm::Type* toTypeLLVM = getType(toType);
        if (toTypeLLVM->isIntegerTy()) return symbols::create_value(builder.CreateZExt(from->getValue(), toTypeLLVM), toType);
        if (toTypeLLVM->isFloatingPointTy()) return symbols::create_value(builder.CreateUIToFP(from->getValue(), toTypeLLVM), toType);
    }
    if(classes.count(fromType) == 0 && classes.count(toType) == 0) {
        llvm::Type* fromTypeLLVM = getType(fromType);
        llvm::Type* toTypeLLVM = getType(toType);
        if (toTypeLLVM->isIntegerTy(1)) {
            if (fromTypeLLVM->isIntegerTy()) { aValue ret = symbols::create_value(builder.CreateICmpNE(from->getValue(), llvm::ConstantInt::get(fromTypeLLVM, 0, true)), toType); return ret; }
            else if (fromTypeLLVM->isFloatingPointTy()) { aValue ret = symbols::create_value(builder.CreateFCmpUNE(from->getValue(), llvm::ConstantFP::get(fromTypeLLVM, 0.0)), toType); return ret; }
            else if (fromTypeLLVM->isPointerTy()) { aValue ret = symbols::create_value(builder.CreateICmpNE(builder.CreateBitCast(from->getValue(), getPtr()), llvm::ConstantPointerNull::get((llvm::PointerType*)getPtr())), toType); return ret; }
            else { aValue ret = symbols::create_value(builder.CreateICmpNE(from->getValue(), llvm::ConstantInt::get(fromTypeLLVM, 0, true)), toType); return ret; }
        }
        if (fromTypeLLVM->isIntegerTy() && toTypeLLVM->isIntegerTy()) {
            unsigned fromBits = fromTypeLLVM->getIntegerBitWidth();
            unsigned toBits = toTypeLLVM->getIntegerBitWidth();
            if (fromBits > toBits) { aValue ret = symbols::create_value(builder.CreateTrunc(from->getValue(), toTypeLLVM), toType); return ret; }
            else { aValue ret = symbols::create_value(builder.CreateSExt(from->getValue(), toTypeLLVM), toType); return ret; }
        }
        if (fromTypeLLVM->isFloatingPointTy() && toTypeLLVM->isFloatingPointTy()) {
            if (fromTypeLLVM->isFloatTy() && toTypeLLVM->isDoubleTy()) { aValue ret = symbols::create_value(builder.CreateFPExt(from->getValue(), toTypeLLVM), toType); return ret; }
            else if (fromTypeLLVM->isDoubleTy() && toTypeLLVM->isFloatTy()) { aValue ret = symbols::create_value(builder.CreateFPTrunc(from->getValue(), toTypeLLVM), toType); return ret; }
        }
        if (fromTypeLLVM->isIntegerTy() && toTypeLLVM->isFloatingPointTy()) { aValue ret = symbols::create_value(builder.CreateSIToFP(from->getValue(), toTypeLLVM), toType); return ret; }
        if (fromTypeLLVM->isFloatingPointTy() && toTypeLLVM->isIntegerTy()) { aValue ret = symbols::create_value(builder.CreateFPToSI(from->getValue(), toTypeLLVM), toType); return ret; }
    }
    if(classes.count(fromType) != 0 && classes.count(toType) != 0 && isSubclassOf(fromType, toType)) {

        llvm::Value* base = baseSubobject(from->getValue(), fromType, toType);
        aValue ret = symbols::create_value(base, toType);
        return ret;
    }
    if(funcExists("cast", fromType + "." + toType)) return callFunc("cast", fromType + "." + toType, {from});
    if(fromType == "char" && funcExists("cast", "byte." + toType)) return callFunc("cast", "byte." + toType, {from});
    if(fromType == "byte" && funcExists("cast", fromType + ".char")) return callFunc("cast", fromType + ".char", {from});
    if(toType == "char" && funcExists("cast", fromType + ".byte")) return callFunc("cast", fromType + ".byte", {from});
    if(fromType == "byte" && funcExists("cast", fromType + ".char")) return callFunc("cast", fromType + ".char", {from});
    if(fromType == "null") { aValue ret = symbols::create_value(llvm_nullptr, toType); return ret; }
    return nullptr;
}

bool CodeGen::funcExists(const std::string& className, const std::string& funcName) { return functions.count(className+"."+funcName)>0; }

std::pair<std::string, std::string> CodeGen::getOptFunc(const std::string& lType, const std::string& rType, const std::string& op) {
    if(funcExists(lType, op+rType)) return std::make_pair(lType, op+rType);
    else if(funcExists(rType, op+lType)) return std::make_pair(rType, op+lType);
    else return std::make_pair<std::string, std::string>(".", ".");
}

std::pair<std::string, std::string> CodeGen::getOptFunc(const std::string& type, const std::string& op) {
    if(funcExists(type, op)) return std::make_pair(type, op);
    else return std::make_pair<std::string, std::string>(".", ".");
}

aValue CodeGen::callFunc(const std::string & className, const std::string & funcName, std::vector<aValue> args) {
    if(!funcExists(className, funcName)) throw utils::InvalidExpressionException(316, {className+"."+funcName});
    Function* func = functions[className+"."+funcName];

    if(className == "System" && funcName == "args") args = {getSystemArgsValue()};

    std::vector<aValue> extras;
    if(func->hasEllipsis) {
        if(args.size() < func->arguments.size()) throw utils::InvalidExpressionException(320, {className+"."+funcName});
        extras.assign(args.begin() + func->arguments.size(), args.end());
        args.resize(func->arguments.size());
    }
    for(int i = 0; i < args.size(); i++) {
        if(isSubclassOf(func->arguments[i]->type, "Generic")) {
            bool notFound = false;
            for(auto mem : func->arguments[i]->genericMem) {
                if(mem == "!" || mem == "&&" || mem == "||") {}
                else if(args[i]->isNumeric()) {
                    if(mem == "++" || mem == "--" || mem == "!" || mem == "~" || mem == "+" || mem == "-" || mem == "*" || mem == "&" || mem == "|" || mem == "^" || mem == "==" || mem == "!=" || mem == "<" || mem == ">" || mem == "<=" || mem == ">=" || mem == "<<" || mem == ">>" || mem == "%" || mem == "/" || mem == "&&" || mem == "||" || mem == "!"){}
                    else notFound = true;
                } else if(args[i]->isObject()) {
                    if(getOptFunc(args[i]->getTypeName(), mem) != std::make_pair<std::string, std::string>(".", ".")) {}
                    else {
                        notFound = true;
                        for(auto element : classes[args[i]->getTypeName()]) {
                            if(element->name == mem) { notFound = false; if(element->access != PUBLIC) notFound = true; break; }
                        }
                    }
                } else notFound = true;
            }
            if(notFound) throw utils::InvalidExpressionException(358, {});
        }
    }
    std::vector<llvm::Value*> llvmArgs;
    for (int i = 0; i < args.size(); i++) llvmArgs.push_back(args[i]->getValue());
    if(func->hasEllipsis) llvmArgs.push_back(packArgs(extras)->getValue());
    aValue ret = symbols::create_value(builder.CreateCall(module->getFunction(className+"."+funcName), llvmArgs), func->returnType);

    if(className == "Array" && funcName == "at" && !llvmArgs.empty()) guardElementBox(ret, llvmArgs[0]);
    return ret;
}

NumericType getNumericType(const std::string & type) {
    if(type == "bool") return -1;
    else if(type == "char") return 0;
    else if(type == "byte") return 0;
    else if(type == "short") return 1;
    else if(type == "int") return 2;
    else if(type == "long") return 3;
    else if(type == "float") return 4;
    else if(type == "double") return 5;
    return -1;
}

std::string getNumericTypeStr(NumericType type) {
    switch(type) {
        case -1: return "bool";
        case 0: return "char";
        case 1: return "short";
        case 2: return "int";
        case 3: return "long";
        case 4: return "float";
        case 5: return "double";
    }
    return "";
}

}
