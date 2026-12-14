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

#include <utils/exceptions.h>
namespace utils {

CompilationException::CompilationException(int outID, std::vector<std::string> format)
    : std::runtime_error("Error"),
      error_id_(outID),
      format_args_(std::move(format)) {}

int CompilationException::getID() const noexcept {
    return error_id_;
}

const std::vector<std::string>& CompilationException::getFormat() const noexcept {
    return format_args_;
}

InvalidExpressionException::InvalidExpressionException(int outID, std::vector<std::string> format)
    : CompilationException(outID, std::move(format)) {}

NotClassDefinitionException::NotClassDefinitionException(int outID, std::vector<std::string> format)
    : CompilationException(outID, std::move(format)) {}

NotImportException::NotImportException(int outID, std::vector<std::string> format)
    : CompilationException(outID, std::move(format)) {}

NotQuoteException::NotQuoteException(int outID, std::vector<std::string> format)
    : CompilationException(outID, std::move(format)) {}

NotCastException::NotCastException(int outID, std::vector<std::string> format)
    : CompilationException(outID, std::move(format)) {}

NotVariableException::NotVariableException(int outID, std::vector<std::string> format)
    : CompilationException(outID, std::move(format)) {}

NotFunctionException::NotFunctionException(int outID, std::vector<std::string> format)
    : CompilationException(outID, std::move(format)) {}

SyntaxErrorException::SyntaxErrorException(int outID, std::vector<std::string> format)
    : CompilationException(outID, std::move(format)) {}

}
