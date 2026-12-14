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

#include <symbols/Value.h>

namespace symbols {

codegen::CodeGen* Value::gen = nullptr;

Value::Value(llvm::Value* V, const std::string& typeName) : value(V) {
    this->typeName = typeName;
    if (!(typeName == "int" || typeName == "short" || typeName == "long" ||
        typeName == "char" || typeName == "void" || typeName == "float" ||
        typeName == "double" || typeName == "bool" || typeName == "byte")) {
        _isObject = true;
        id = gen->getUniqueId();
        genericMem.clear();
    }
}

Value::Value(llvm::Value* V, const std::string& typeName, double constant) : value(V), isConstantValue(true), constant(constant) {
    this->typeName = typeName;
    if (!(typeName == "int" || typeName == "short" || typeName == "long" ||
        typeName == "char" || typeName == "void" || typeName == "float" ||
        typeName == "double" || typeName == "bool" || typeName == "byte")) {
        _isObject = true;
        id = gen->getUniqueId();
        genericMem.clear();
    }
}

void Value::set(bool isVariable, bool isConstant, bool isVolatile) {
    this->_isVariable = isVariable;
    this->_isConstant = isConstant;
    this->_isVolatile = isVolatile;
}

llvm::Value* Value::getValue() {
    return _isVariable?gen->builder.CreateLoad(gen->getType(typeName), value, _isVolatile):value;
}

llvm::Value* Value::getVariable() {
    if(!_isVariable)
        throw utils::SyntaxErrorException(601, {"Trying to fetch variable from non-variable value"});
    return value;
}

std::string Value::getTypeName() {
    return typeName;
}

bool Value::isConstant() {
    return _isConstant;
}

bool Value::isVolatile() {
    return _isVolatile;
}

bool Value::isObject() {
    return _isObject;
}

bool Value::notNull() {
    return typeName != "null";
}

bool Value::isVariable() {
    return _isVariable;
}

bool Value::isNumeric() {
    return typeName == "int" || typeName == "short" || typeName == "long" || typeName == "float" || typeName == "double";
}

bool Value::isSimple() {
    return typeName == "int" || typeName == "short" || typeName == "long" || typeName == "float" || typeName == "double" || typeName == "char" || typeName == "bool" || typeName == "byte";
}

void Value::setElementSlot(llvm::Value* array, llvm::Value* index) {
    this->_isElementSlot = true;
    this->elementArray = array;
    this->elementIndex = index;
}

bool Value::isElementSlot() {
    return _isElementSlot;
}

llvm::Value* Value::getElementArray() {
    return elementArray;
}

llvm::Value* Value::getElementIndex() {
    return elementIndex;
}

void Value::setContainerElementSlot(llvm::Value* container, llvm::Value* index) {
    this->_isElementSlot = true;
    this->_isContainerElement = true;
    this->elementArray = container;
    this->elementIndex = index;
}

bool Value::isContainerElementSlot() {
    return _isContainerElement;
}

void Value::setStringSlot(llvm::Value* string, llvm::Value* index) {
    this->_isStringSlot = true;
    this->stringOwner = string;
    this->elementIndex = index;
}

bool Value::isStringSlot() {
    return _isStringSlot;
}

llvm::Value* Value::getStringOwner() {
    return stringOwner;
}

constantParam::constantParam(bool is_constant) {
    this->is_constant = is_constant;
}

constantParam::constantParam(double constant) {
    this->constant = constant;
    this->is_constant = true;
}

constantParam::constantParam(int constant) {
    this->constant = constant;
    this->is_constant = true;
}

aValue create_value(llvm::Value* V, const std::string& typeName, constantParam constant){
    if(!constant.is_constant)
        return std::make_shared<Value>(V, typeName);
    else
        return std::make_shared<Value>(V, typeName, constant.constant);
}

}
