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

#ifndef LEXER_LEXER_H
#define LEXER_LEXER_H

#include <lexer/Token.h>
#include <symbols/ClassNames.h>
#include <compiler/Compiler.h>
#include <string>
#include <cctype>
#include <vector>
#include <utility>
#include <log/log.h>

namespace lexer {

class Lexer {
public:
    std::vector<aToken> TokenList;
    compiler::Compiler& mainCompiler;

    Lexer(compiler::Compiler& compiler);

    void lex(const std::string& input);
    void free();

private:
    int current_line = 1;
    int current_column = 1;

    void add_token(TokenKind type, const std::string& value);
    void advance(const std::string& input, size_t& pos, size_t count);
    void comment(const std::string& input, size_t& pos);
    bool matchKeyword(const std::string& input, size_t& pos);
    bool matchLiteral(const std::string& input, size_t& pos);
    bool matchOperator(const std::string& input, size_t& pos);
    void readEscape(const std::string& input, size_t& pos, std::string& out);
};

}

#endif
