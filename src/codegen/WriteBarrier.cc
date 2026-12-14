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

#include <codegen/WriteBarrier.h>

#include <llvm/ADT/Twine.h>
#include <llvm/IR/BasicBlock.h>
#include <llvm/IR/CFG.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/Function.h>
#include <llvm/IR/IRBuilder.h>
#include <llvm/IR/InstIterator.h>
#include <llvm/IR/InstrTypes.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/IntrinsicInst.h>
#include <llvm/IR/Metadata.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/Operator.h>
#include <llvm/IR/Type.h>
#include <llvm/Support/ErrorHandling.h>
#include <llvm/Support/raw_ostream.h>

#include <string>
#include <vector>

namespace codegen {

namespace {

constexpr int64_t kFlagsFromPayload = -8;
constexpr uint32_t kFlagOld = 1u << 2;
constexpr uint32_t kFlagRemembered = 1u << 3;
constexpr uint32_t kInlineTestMask = kFlagOld | kFlagRemembered;

const char* kBarrierCall = "__cabbagelang_gc_barrier";
const char* kBarrierSpanCall = "__cabbagelang_gc_barrier_span";
const char* kContinuationLabel = "gcwb.cont";

const char* kInstrumentedMark = "gcwb.instrumented";

void markInstrumented(llvm::Instruction* instruction) {
    instruction->setMetadata(kInstrumentedMark,
                             llvm::MDNode::get(instruction->getContext(), llvm::ArrayRef<llvm::Metadata*>()));
}

llvm::Value* heapRoot(llvm::Value* pointer) {
    for(;;) {
        if(auto* gep = llvm::dyn_cast<llvm::GEPOperator>(pointer)) {
            pointer = gep->getPointerOperand();
            continue;
        }
        if(auto* bitcast = llvm::dyn_cast<llvm::BitCastOperator>(pointer)) {
            pointer = bitcast->getOperand(0);
            continue;
        }
        if(auto* cast = llvm::dyn_cast<llvm::AddrSpaceCastOperator>(pointer)) {
            pointer = cast->getPointerOperand();
            continue;
        }
        return pointer;
    }
}

bool isHeapDerived(llvm::Value* pointer) {
    llvm::Value* root = heapRoot(pointer);
    if(llvm::isa<llvm::AllocaInst>(root)) return false;
    if(llvm::isa<llvm::GlobalVariable>(root)) return false;
    if(llvm::isa<llvm::Constant>(root)) return false;
    return true;
}

void insertFieldBarrier(llvm::Instruction* at, llvm::Value* root, llvm::Value* value) {
    llvm::BasicBlock* block = at->getParent();
    llvm::Function* function = block->getParent();
    llvm::LLVMContext& context = block->getContext();

    llvm::BasicBlock* cont = llvm::BasicBlock::Create(context, kContinuationLabel, function, block->getNextNode());
    cont->splice(cont->begin(), block, at->getIterator(), block->end());

    for(llvm::BasicBlock* successor : llvm::successors(cont)) {
        for(llvm::PHINode& phi : successor->phis()) {
            for(int index = phi.getBasicBlockIndex(block); index >= 0; index = phi.getBasicBlockIndex(block))
                phi.setIncomingBlock(index, cont);
        }
    }

    llvm::IRBuilder<> builder(block);
    llvm::Type* ptrTy = llvm::PointerType::get(context, 0);
    llvm::Value* flagsSlot = builder.CreateGEP(builder.getInt8Ty(), root, builder.getInt64(kFlagsFromPayload));

    llvm::LoadInst* flags = builder.CreateLoad(builder.getInt32Ty(), flagsSlot, "gcwb.flags");
    flags->setAlignment(llvm::Align(4));
    flags->setAtomic(llvm::AtomicOrdering::Monotonic);
    llvm::Value* masked = builder.CreateAnd(flags, builder.getInt32(kInlineTestMask));
    llvm::Value* needsBarrier = builder.CreateICmpEQ(masked, builder.getInt32(kFlagOld));

    llvm::BasicBlock* slow = llvm::BasicBlock::Create(context, "gcwb.slow", function, cont);
    builder.CreateCondBr(needsBarrier, slow, cont);

    llvm::IRBuilder<> slowBuilder(slow);
    llvm::FunctionType* type = llvm::FunctionType::get(slowBuilder.getVoidTy(), {ptrTy, ptrTy}, false);
    llvm::FunctionCallee callee = slowBuilder.GetInsertBlock()->getModule()->getOrInsertFunction(kBarrierCall, type);
    slowBuilder.CreateCall(callee, {root, value});
    slowBuilder.CreateBr(cont);
}

void insertSpanBarrier(llvm::MemTransferInst* transfer, llvm::Value* root) {
    llvm::IRBuilder<> builder(transfer);
    llvm::LLVMContext& context = transfer->getContext();
    llvm::FunctionType* type = llvm::FunctionType::get(builder.getVoidTy(), {llvm::PointerType::get(context, 0)}, false);
    llvm::FunctionCallee callee = transfer->getModule()->getOrInsertFunction(kBarrierSpanCall, type);
    builder.CreateCall(callee, {root});
}

llvm::Instruction* missingBarrier(llvm::Instruction& instruction) {
    if(instruction.getMetadata(kInstrumentedMark)) return nullptr;
    if(auto* store = llvm::dyn_cast<llvm::StoreInst>(&instruction)) {
        if(!store->getValueOperand()->getType()->isPointerTy()) return nullptr;
        if(!isHeapDerived(store->getPointerOperand())) return nullptr;
        return store;
    }
    if(auto* transfer = llvm::dyn_cast<llvm::MemTransferInst>(&instruction)) {
        if(!isHeapDerived(transfer->getRawDest())) return nullptr;
        return transfer;
    }
    return nullptr;
}

}

size_t instrumentHeapWrites(llvm::Module& module) {
    std::vector<llvm::Instruction*> sites;
    size_t inserted = 0;

    for(llvm::Function& function : module) {
        if(function.isDeclaration()) continue;
        for(llvm::Instruction& instruction : llvm::instructions(function))
            if(llvm::Instruction* site = missingBarrier(instruction)) sites.push_back(site);
    }

    for(llvm::Instruction* site : sites) {
        if(auto* store = llvm::dyn_cast<llvm::StoreInst>(site)) {
            insertFieldBarrier(store, heapRoot(store->getPointerOperand()), store->getValueOperand());
            markInstrumented(store);
        } else if(auto* transfer = llvm::dyn_cast<llvm::MemTransferInst>(site)) {
            insertSpanBarrier(transfer, heapRoot(transfer->getRawDest()));
            markInstrumented(transfer);
        }
        inserted++;
    }

    size_t missed = 0;
    std::string detail;
    for(llvm::Function& function : module) {
        if(function.isDeclaration()) continue;
        for(llvm::Instruction& instruction : llvm::instructions(function)) {
            if(!missingBarrier(instruction)) continue;
            missed++;
            if(missed <= 5) {
                std::string text;
                llvm::raw_string_ostream os(text);
                instruction.print(os);
                detail += "  in " + function.getName().str() + ": " + os.str() + "\n";
            }
        }
    }
    if(missed != 0)
        llvm::report_fatal_error("write barrier: " + llvm::Twine(missed) +
                                 " heap pointer store(s) left uninstrumented, refusing to emit a "
                                 "program the GC would corrupt:\n" + detail);

    return inserted;
}

}
