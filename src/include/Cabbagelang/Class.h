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

#ifndef CABBAGELANG_CLASS_H
#define CABBAGELANG_CLASS_H

#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Type.h>
#include <llvm/IR/IRBuilder.h>
#include <codegen/ClassMem.h>
#include <codegen/Function.h>
#include <unordered_map>
#include <utils/options.h>
#include <Cabbagelang/Class.h>
namespace cabbagelang {

llvm::Type* getPtr(llvm::LLVMContext &context);
void defineBuiltinClasses(llvm::Module* module, llvm::LLVMContext &context, std::unordered_map<std::string, std::vector<codegen::ClassMem*>>& classMemMap, std::unordered_map<std::string, codegen::Function*>& functions, std::unordered_map<std::string, llvm::Type*>& types, std::unordered_map<std::string, std::vector<std::string>>& inhers);

}

#include <Cabbagelang/cast.h>
#include <Cabbagelang/String.h>
#include <Cabbagelang/Exception.h>
#include <Cabbagelang/Unsafe.h>
#include <Cabbagelang/Refer.h>
#include <Cabbagelang/Array.h>
#include <Cabbagelang/Iterator.h>
#include <Cabbagelang/Generic.h>
#include <Cabbagelang/Function.h>
#include <Cabbagelang/Types.h>
#include <Cabbagelang/System.h>

#endif
