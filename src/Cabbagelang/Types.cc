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

#include <Cabbagelang/Types.h>
#include <Cabbagelang/UnsafeABI.h>

namespace cabbagelang {

void defineTypesClass(llvm::Module* module,
                      llvm::LLVMContext& context,
                      std::unordered_map<std::string, std::vector<codegen::ClassMem*>>& classMemMap,
                      std::unordered_map<std::string, codegen::Function*>& functions,
                      std::unordered_map<std::string, llvm::Type*>& types,
                      std::unordered_map<std::string, std::vector<std::string>>& inhers) {
    (void)functions;
    types["Types"] = llvm::StructType::create(context, {}, "Types");
    inhers["Types"] = {};
    classMemMap["Types"].clear();

    auto add = [&](const std::string& name, uint64_t id) {
        codegen::ClassMem* member = new codegen::ClassMem(
            codegen::VARIABLE, codegen::STATIC_PUBLIC, name, "long");
        member->isConstant = true;
        classMemMap["Types"].push_back(member);
        new llvm::GlobalVariable(
            *module,
            llvm::Type::getInt64Ty(context),
            true,
            llvm::GlobalValue::ExternalLinkage,
            llvm::ConstantInt::get(llvm::Type::getInt64Ty(context), id),
            "Types." + name);
    };

    add("int", CBG_TYPE_ID_INT);
    add("short", CBG_TYPE_ID_SHORT);
    add("long", CBG_TYPE_ID_LONG);
    add("float", CBG_TYPE_ID_FLOAT);
    add("double", CBG_TYPE_ID_DOUBLE);
    add("char", CBG_TYPE_ID_CHAR);
    add("byte", CBG_TYPE_ID_BYTE);
    add("bool", CBG_TYPE_ID_BOOL);
    add("void", CBG_TYPE_ID_VOID);

    add("uint", CBG_TYPE_ID_UINT);
    add("ushort", CBG_TYPE_ID_USHORT);
    add("ulong", CBG_TYPE_ID_ULONG);

    add("ptr", CBG_CTYPE_POINTER);
    add("pointer", CBG_CTYPE_POINTER);
    add("struct", CBG_CTYPE_STRUCT);

    add("cLong", CBG_CTYPE_C_LONG);
    add("cULong", CBG_CTYPE_C_ULONG);
    add("size", CBG_CTYPE_SIZE);
    add("cChar", CBG_CTYPE_C_CHAR);

    add("varargs", CBG_CTYPE_VARARGS);
}

}
