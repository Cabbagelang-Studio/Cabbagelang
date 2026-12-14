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

#ifndef SYMBOLS_CLASSNAMES_H
#define SYMBOLS_CLASSNAMES_H

#include <log/log.h>

#include <string>
#include <unordered_map>
#include <unordered_set>

namespace symbols{

struct classInfo {
    std::string package;
    int access;
};

class ClassNames {
    public:
        ClassNames();
        void insert(const std::string& className, const std::string& package, const char* filename, int line, int column, int access);
        void quote(const std::string& className);
        bool lookup(const std::string& className);

        void check_quoted(const char* filename);
        std::unordered_set<std::string> quotedClassNames;
        std::unordered_map<std::string, classInfo> classNames;
};

}

#endif
