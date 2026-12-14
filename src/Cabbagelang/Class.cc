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

#include <Cabbagelang/Class.h>

namespace cabbagelang {

llvm::Type* getPtr(llvm::LLVMContext &context){
    return llvm::PointerType::get(context, 0);
}

void defineBuiltinClasses(llvm::Module* module, llvm::LLVMContext &context, std::unordered_map<std::string, std::vector<codegen::ClassMem*>>& classMemMap, std::unordered_map<std::string, codegen::Function*>& functions, std::unordered_map<std::string, llvm::Type*>& types, std::unordered_map<std::string, std::vector<std::string>>& inhers){
    cabbagelang::defineCastClass(context, classMemMap, types, inhers);
    cabbagelang::defineStringClass(module, context, classMemMap, functions, types, inhers);
    cabbagelang::defineExceptionClass(module, context, classMemMap, functions, types, inhers);
    cabbagelang::defineReferClass(module, context, classMemMap, functions, types, inhers);
    cabbagelang::defineArrayClass(module, context, classMemMap, functions, types, inhers);
    cabbagelang::defineGenericClass(module, context, classMemMap, functions, types, inhers);
    cabbagelang::defineFunctionClass(module, context, classMemMap, functions, types, inhers);
    cabbagelang::defineTypesClass(module, context, classMemMap, functions, types, inhers);

    cabbagelang::defineIteratorClasses(module, context, classMemMap, functions, types, inhers);
    cabbagelang::defineSystemClass(module, context, classMemMap, functions, types, inhers);
    cabbagelang::defineUnsafeClass(module, context, classMemMap, functions, types, inhers);
}

}
