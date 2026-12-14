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

#ifndef CODEGEN_CLASSMEM_H
#define CODEGEN_CLASSMEM_H

#include <string>
#include <vector>

namespace codegen {

enum MemberType {
    VARIABLE, FUNCTION
};

enum Access {
    PUBLIC, PRIVATE, PROTECTED, SHARED,
    STATIC_PUBLIC, STATIC_PRIVATE, STATIC_PROTECTED, STATIC_SHARED
};

const Access STATIC = (Access)4;

class ClassMem {
    public:
        ClassMem(MemberType type, Access access, std::string name, std::string typeName);
        ClassMem(const ClassMem& other);
        MemberType type;
        Access access;
        std::string name;
        std::string typeName;
        std::vector<std::string> genericMem;
        int from=0;
        int varIndex=0;

        bool isConstant = false;
        bool isVolatile = false;

        bool selfMayBeNull = false;
};

}

#endif
