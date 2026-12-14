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

#ifndef CODEGEN_FUNCTION_H
#define CODEGEN_FUNCTION_H

#include <string>
#include <algorithm>
#include <limits>
#include <llvm/IR/Value.h>
#include <llvm/IR/Type.h>
#include <utils/exceptions.h>

namespace codegen {

struct Argument {
    Argument(std::string name, std::string type, llvm::Value* defaultValue = nullptr);
    std::string name;
    std::string type;
    std::vector<std::string> genericMem;
    bool defaulted = false;
    llvm::Value* defaultValue = nullptr;
};

class Function {
    public:
        Function(std::string name, std::string returnType, bool hasEllipsis = false);
        ~Function();
        void addArgument(std::string name, std::string type);
        void addArgument(std::string name, std::string type, llvm::Value* defaultValue);
        std::string name;
        std::string returnType;
        std::vector<Argument*> arguments;
        std::vector<std::string> genericMem;
        bool hasEllipsis = false;

        int minArgumentCount = 0;
        int maxArgumentCount = 0;
};

}

#endif
