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

#include <symbols/ClassNames.h>

namespace symbols{

ClassNames::ClassNames(){
    insert("String", "builtin", "<builtin>", 0, 0, 0);
    insert("Exception", "builtin", "<builtin>", 0, 0, 0);
    insert("Generic", "builtin", "<builtin>", 0, 0, 0);
    insert("Array", "builtin", "<builtin>", 0, 0, 0);

    insert("Iterator", "builtin", "<builtin>", 0, 0, 0);
    insert("Refer", "builtin", "<builtin>", 0, 0, 0);

    insert("Function", "builtin", "<builtin>", 0, 0, 0);
    insert("System", "builtin", "<builtin>", 0, 0, 0);

    insert("NullPointerException", "builtin", "<builtin>", 0, 0, 0);
    insert("TypeException", "builtin", "<builtin>", 0, 0, 0);
    insert("RangeException", "builtin", "<builtin>", 0, 0, 0);
    insert("ArgumentException", "builtin", "<builtin>", 0, 0, 0);
    insert("SystemException", "builtin", "<builtin>", 0, 0, 0);
    insert("ArithmeticException", "builtin", "<builtin>", 0, 0, 0);
}

void ClassNames::insert(const std::string& className, const std::string& package, const char* filename, int line, int column, int access) {
    if (classNames.find(className) != classNames.end()) {
        compilation_error(filename, line, column, 501, className.data());
    } else {
        classInfo info = {package, access};
        classNames.insert({className, info});
    }
}

void ClassNames::quote(const std::string& className) {
    if(classNames.find(className) == classNames.end())
        quotedClassNames.insert(className);
}

bool ClassNames::lookup(const std::string& className) {
    if(classNames.find(className) != classNames.end()) return true;
    return quotedClassNames.find(className) != quotedClassNames.end();
}

void ClassNames::check_quoted(const char* filename){
    for(std::string elem : quotedClassNames)
        if(classNames.find(elem) == classNames.end())
            compilation_error(filename, 0, 0, 502, elem.data());
}

}
