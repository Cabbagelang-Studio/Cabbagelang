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

#ifndef UTILS_EXCEPTIONS_H
#define UTILS_EXCEPTIONS_H

#include <stdexcept>
#include <string>
#include <vector>

namespace utils {

class CompilationException : public std::runtime_error {
    public:
        explicit CompilationException(int outID, std::vector<std::string> format);
        virtual ~CompilationException() = default;

        int getID() const noexcept;
        const std::vector<std::string>& getFormat() const noexcept;

    private:
        int error_id_;
        std::vector<std::string> format_args_;
};

class InvalidExpressionException : public CompilationException {
public:
    explicit InvalidExpressionException(int outID, std::vector<std::string> format);
};

class NotClassDefinitionException : public CompilationException {
public:
    explicit NotClassDefinitionException(int outID, std::vector<std::string> format);
};

class NotImportException : public CompilationException {
public:
    explicit NotImportException(int outID, std::vector<std::string> format);
};

class NotQuoteException : public CompilationException {
public:
    explicit NotQuoteException(int outID, std::vector<std::string> format);
};

class NotCastException : public CompilationException {
public:
    explicit NotCastException(int outID, std::vector<std::string> format);
};

class NotVariableException : public CompilationException {
public:
    explicit NotVariableException(int outID, std::vector<std::string> format);
};

class NotFunctionException : public CompilationException {
public:
    explicit NotFunctionException(int outID, std::vector<std::string> format);
};

class SyntaxErrorException : public CompilationException {
public:
    explicit SyntaxErrorException(int outID, std::vector<std::string> format);
};

}

#endif
