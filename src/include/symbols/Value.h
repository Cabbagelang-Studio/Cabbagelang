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

#ifndef SYMBOLS_SYMBOLVALUE_H
#define SYMBOLS_SYMBOLVALUE_H

#include <llvm/IR/Value.h>
#include <llvm/IR/Type.h>

#include <codegen/CodeGen.h>
#include <string>
#include <memory>

namespace symbols {

class Value{
    public:
        static codegen::CodeGen* gen;
        Value(llvm::Value* V, const std::string& typeName);
        Value(llvm::Value* V, const std::string& typeName, double constant);
        void set(bool isVariable, bool isConstant = false, bool isVolatile = false);
        llvm::Value* getValue();
        llvm::Value* getVariable();
        bool isVariable();
        bool isObject();
        bool notNull();
        bool isConstant();
        bool isVolatile();
        bool isNumeric();
        bool isSimple();

        void setElementSlot(llvm::Value* array, llvm::Value* index);
        bool isElementSlot();
        llvm::Value* getElementArray();
        llvm::Value* getElementIndex();

        void setStringSlot(llvm::Value* string, llvm::Value* index);
        bool isStringSlot();
        llvm::Value* getStringOwner();

        void setContainerElementSlot(llvm::Value* container, llvm::Value* index);
        bool isContainerElementSlot();
        std::string getTypeName();

        int id = -1;
        bool isMember = false;
        bool currentScope = true;
        int tryProtect = 0;
        bool isConstantValue = false;
        bool isSuper = false;
        bool isArgument = false;
        double constant = 0;
        std::vector<std::string> genericMem;
    private:
        llvm::Value* value;
        bool _isVariable = false;
        bool _isObject = false;
        std::string typeName = "";

        bool _isConstant = false;
        bool _isVolatile = false;
        bool _isElementSlot = false;
        llvm::Value* elementArray = nullptr;
        llvm::Value* elementIndex = nullptr;
        bool _isStringSlot = false;
        bool _isContainerElement = false;
        llvm::Value* stringOwner = nullptr;
};

struct constantParam {
    double constant;
    bool is_constant;
    constantParam(bool);
    constantParam(double);
    constantParam(int);
};

using aValue = std::shared_ptr<symbols::Value>;

aValue create_value(llvm::Value* value, const std::string& type, constantParam constant = false);

}

#endif
