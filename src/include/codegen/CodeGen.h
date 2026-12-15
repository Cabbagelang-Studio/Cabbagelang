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

#ifndef CODEGEN_CODEGEN_H
#define CODEGEN_CODEGEN_H

#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/IRBuilder.h>
#include <llvm/IR/Function.h>
#include <llvm/IR/Type.h>
#include <llvm/IR/Value.h>
#include <llvm/IR/BasicBlock.h>
#include <llvm/IR/GlobalVariable.h>
#include <parser/Ast.h>
#include <compiler/Compiler.h>
#include <utils/exceptions.h>
#include <utils/options.h>
#include <codegen/ClassMem.h>
#include <codegen/Function.h>
#include <string>
#include <unordered_map>
#include <stack>
#include <deque>
#include <functional>
#include <vector>
#include <cstdint>
#include <cstddef>

#include <Cabbagelang/Class.h>

namespace codegen{
class CodeGen;
}
namespace symbols{
class Value;
}
#include <symbols/Value.h>

namespace codegen {

enum ExceptionalFnType {
    SETJMP_FN,
    LONGJMP_FN
};

using aValue = std::shared_ptr<symbols::Value>;

#define retValue(value, type) aValue ret = symbols::create_value(value, type);

class CodeGen {
public:
    CodeGen(compiler::Compiler& compiler);
    ~CodeGen();
    llvm::Module* generate(const parser::aNode& ast);

private:

    compiler::Compiler& mainCompiler;
    llvm::LLVMContext context;
    std::unique_ptr<llvm::Module> module;
    llvm::DataLayout DL;
    llvm::IRBuilder<> builder;
    llvm::IRBuilder<> initBuilder;

    llvm::GlobalVariable* __exception_hanging = nullptr;
    llvm::GlobalVariable* __exception_hanging_type = nullptr;

    void initMainFunction();
    void generateMainFunction();
    llvm::Function* mainFunc;

    std::unordered_map<std::string, Function*> functions;
    std::unordered_map<std::string, std::vector<ClassMem*>> classes;
    std::unordered_map<std::string, llvm::Type*> types;
    std::unordered_map<std::string, aValue> values;
    std::unordered_map<std::string, std::vector<std::string>> inhers;
    std::unordered_map<std::string, std::pair<llvm::BasicBlock*, llvm::BranchInst*>> labels;

    std::vector<std::string> templateObjects;

    llvm::BasicBlock* LABEL_PLACEHOLDER = nullptr;
    llvm::BasicBlock* ENTRY_BLOCK_PLACEHOLDER = nullptr;
    llvm::BasicBlock* EXC_HANDLE_BLOCK_PLACEHOLDER = nullptr;

    std::string currentClass = "";
    int currentClassMemIndex = 1;
    Function* currentFunction = nullptr;

    llvm::Value* self = nullptr;

    llvm::Value* currentArgsBundle = nullptr;
    aValue getSystemArgsValue();
    aValue buildArgvArray();
    aValue packArgs(const std::vector<aValue>& extras);
    aValue newArray(int elemSize);
    aValue getStringFromCStr(llvm::Value* cstr);
    aValue boxValue(aValue value);

    aValue boxObject(aValue value, std::vector<std::string> genericMembers);

    aValue makeRefer(aValue value);

    aValue makeFunctionObject(aValue function);

    llvm::Value* functionSignature(const std::string& name, const std::vector<uint64_t>& descriptors);
    std::unordered_map<std::string, llvm::Value*> functionSignatures;

    llvm::Value* functionClassIds(const std::string& name, const std::vector<uint64_t>& classes);
    std::unordered_map<std::string, llvm::Value*> functionClassIdsCache;

    void emitClassTree();
    void emitFunctionArgumentRaise();
    void emitArrayRangeRaise();

    int uniqueId = 0;
    int lableId = 0;

    bool defineConst = false;
    bool defineVolatile = false;

    bool functionHasTry = false;

    std::stack<llvm::BasicBlock*> breakStack;
    std::stack<llvm::BasicBlock*> continueStack;

    llvm::StructType* exceptionFrameType = nullptr;
    llvm::GlobalVariable* exceptionHandler = nullptr;

    std::unordered_map<llvm::Function*, llvm::Value*> exceptionHandlerSaves;

    std::vector<llvm::Value*> exceptionFrames;
    std::stack<std::size_t> breakExceptionDepth;
    std::stack<std::size_t> continueExceptionDepth;

    llvm::Value* pushExceptionFrame(const std::string& name);
    llvm::Value* exceptionFramePrev(llvm::Value* frame);
    llvm::Value* exceptionFrameEnv(llvm::Value* frame);
    void popExceptionFrame(llvm::Value* frame);
    void popExceptionFramesTo(std::size_t depth);
    void emitLongjmpToHandler();

    static constexpr std::size_t catchThrowNone = static_cast<std::size_t>(-1);
    std::size_t catchThrowDepth = catchThrowNone;
    void emitThrowJump();
    void emitRestoreExceptionHandler(llvm::IRBuilder<>& irBuilder);
    void emitRestoreExceptionHandlerToDepth(llvm::IRBuilder<>& irBuilder, std::size_t depth);
    void pushBreakTarget(llvm::BasicBlock* target);
    void popBreakTarget();
    void pushContinueTarget(llvm::BasicBlock* target);
    void popContinueTarget();
    void emitBreak();
    void emitContinue();

    struct FinallyTarget {
        llvm::BasicBlock* block = nullptr;
        llvm::Value* tag = nullptr;
        std::vector<llvm::BasicBlock*> cases;

        std::size_t frameDepth = 0;
    };
    std::deque<FinallyTarget> finallyTargets;
    std::vector<FinallyTarget*> finallyStack;

    void branchIntoFinally(FinallyTarget* target, llvm::BasicBlock* resume);

    void emitExitThroughFinallys(std::size_t destinationDepth, const std::function<void()>& finish);

    void emit(const parser::aNode& ast);

    void collectPackages(const parser::aNode& ast, std::vector<const parser::aNode*>& units, std::vector<std::string>& filenames);
    void emitPackage(const parser::aNode& ast);
    void emitCastFunction(const parser::aNode& ast);
    void emitClass(const parser::aNode& ast);
    void emitFunctionDeclaration(const parser::aNode& ast);
    bool subtreeHasTry(const parser::aNode& ast);

    std::vector<std::string> parentsBuiltByBody(const parser::aNode& ast, const std::string& typeName);

    bool isFreshNewExpression(const parser::aNode& ast);
    void emitVariableDeclaration(const parser::aNode& ast);

        void emitCastFunctionHeader(const parser::aNode& ast);
        void emitClassHeader(const parser::aNode& ast);
        void emitFunctionHeader(const parser::aNode& ast, Access access);
        void emitVariableHeader(const parser::aNode& ast, Access access);

    aValue emitExpression(const parser::aNode& ast);
    aValue emitPrimaryExpression(const parser::aNode& ast);
    aValue emitNew(const parser::aNode& ast);
    aValue emitSuper(const parser::aNode& ast);
    aValue emitPostfixExpression(aValue lhs, const parser::aNode& ast);
    std::pair<aValue, const parser::aNode&> emitMemberAccess(const parser::aNode& ast, aValue lhs);
    aValue emitUnaryExpression(const parser::aNode& ast);
    aValue emitCastExpression(const parser::aNode& ast);
    aValue emitMultiplicativeExpression(const parser::aNode& ast);
    aValue emitAdditiveExpression(const parser::aNode& ast);
    aValue emitShiftExpression(const parser::aNode& ast);
    aValue emitRelationalExpression(const parser::aNode& ast);
    aValue emitEqualityExpression(const parser::aNode& ast);
    aValue emitBoxedEquality(aValue boxed, aValue plain, bool isEqual);
    aValue emitGenericEquality(aValue left, aValue right, bool isEqual);

    const char* errorFile(const parser::AstNode* node);
    aValue emitAndExpression(const parser::aNode& ast);
    aValue emitExclusiveOrExpression(const parser::aNode& ast);
    aValue emitInclusiveOrExpression(const parser::aNode& ast);
    aValue emitLogicalAndExpression(const parser::aNode& ast);
    aValue emitLogicalOrExpression(const parser::aNode& ast);
    aValue emitLogicalExpression(const parser::aNode& ast, bool isAnd);

    llvm::Value* materializeValue(const aValue& v);
    aValue emitConditionalExpression(const parser::aNode& ast);
    aValue emitAssignmentExpression(const parser::aNode& ast);

    aValue emitElementAssignment(const parser::aNode& ast, aValue left, aValue right);
    aValue emitStringElementAssignment(const parser::aNode& ast, aValue left, aValue right);
    void emitElementStore(aValue left, aValue stored);

    aValue emitElementIncrement(aValue left, bool isIncrement, bool isPrefix);

    aValue emitElementCompoundAssign(aValue left, aValue right, const std::string& op, bool bitwise);

    void emitDivisionGuard(const std::string& what, llvm::Value* lhsValue, llvm::Value* rhsValue);
    void emitShiftGuard(llvm::Value* lhsValue, llvm::Value* amountValue);

    void guardStringElement(aValue self, aValue index);

    void guardElementBox(aValue element, llvm::Value* owner = nullptr);

    void guardContainerElementBox(aValue element, llvm::Value* container, const std::string& containerType);

    void guardElementRefer(llvm::Value* instance);

    void emitRuntimeThrow(const std::string& message, const std::string& typeName = "Exception");
    llvm::Value* emitCompoundValue(const std::string& op, llvm::Value* lhsValue, llvm::Value* rhsValue, bool isInteger);
    void emitIfStatement(const parser::aNode& ast);
    void emitWhileStatement(const parser::aNode& ast);
    void emitDoWhileStatement(const parser::aNode& ast);
    void emitForStatement(const parser::aNode& ast);
    void emitForeachStatement(const parser::aNode& ast);
    void emitLabelStatement(const parser::aNode& ast);
    void emitGotoStatement(const parser::aNode& ast);
    void emitSwitchStatement(const parser::aNode& ast);
    void emitTryStatement(const parser::aNode& ast);
    void emitThrowStatement(const parser::aNode& ast);

    void emitReturn(const parser::aNode& ast);

    std::string getTypeStr(const parser::aNode& typeNode);
    llvm::Type* getType(const std::string& type, bool exact = false);
    llvm::Type* getType(const parser::aNode& typeNode);
    llvm::Type* getPtr();
    int getUniqueId();
    std::string getLabel();
    void Terminate(llvm::IRBuilder<>&);

    bool isExceptionType(const std::string& typeName);
    bool isSubclassOf(const std::string& child, const std::string& parent);
    llvm::Function* getExceptionalFunction(ExceptionalFnType type);

    llvm::CallInst* createSetjmp(llvm::IRBuilder<>& builder, llvm::Value* buffer);

    llvm::Value* makeString(llvm::Value* data, llvm::Value* length);
    aValue getString(const std::string& str);
    aValue getString(llvm::Value* srcPtr, int strSize);
    void defaultInitialiseFields(llvm::Value* instance, const std::string& typeName);

        bool canCast(const std::string& fromType, const std::string& toType, std::vector<std::string> genericMembers);
        aValue cast(aValue from, const std::string& toType, std::vector<std::string> genericMembers);

        llvm::Value* baseSubobject(llvm::Value* instance, const std::string& fromType, const std::string& toType);

        std::pair<std::string, codegen::ClassMem*> resolveMemberOrigin(const std::string& typeName, codegen::ClassMem* mem);

        bool funcExists(const std::string& className, const std::string& funcName);
        std::pair<std::string, std::string> getOptFunc(const std::string& lType, const std::string& rType, const std::string& op);
        std::pair<std::string, std::string> getOptFunc(const std::string& type, const std::string& op);
        aValue callFunc(const std::string& className, const std::string& funcName, std::vector<aValue> args);

    friend class symbols::Value;
};

typedef int NumericType;
NumericType getNumericType(const std::string& type);
std::string getNumericTypeStr(NumericType type);

}

#endif
