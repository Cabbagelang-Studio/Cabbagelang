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

#ifndef PARSER_PARSER_H
#define PARSER_PARSER_H

#include <compiler/Compiler.h>
#include <lexer/Token.h>
#include <parser/Ast.h>
#include <log/log.h>
#include <utils/exceptions.h>

#define IS_TYPE_NAME (match(lexer::TokenKind::TOKEN_INT) || match(lexer::TokenKind::TOKEN_CHAR) || match(lexer::TokenKind::TOKEN_SHORT) || \
        match(lexer::TokenKind::TOKEN_LONG) || match(lexer::TokenKind::TOKEN_FLOAT) || match(lexer::TokenKind::TOKEN_DOUBLE) ||\
        match(lexer::TokenKind::TOKEN_BOOL) || match(lexer::TokenKind::TOKEN_BYTE) || match(lexer::TokenKind::TOKEN_VOID) ||\
        (match(lexer::TokenKind::TOKEN_IDENTIFIER) && mainClassNames.lookup(current_token()->data)))

namespace parser{

class Parser{
    public:
        Parser(const std::vector<lexer::aToken>& tokens, compiler::Compiler& compiler, symbols::ClassNames& classNames);
        ~Parser();
        aNode parse();

    private:
        compiler::Compiler& mainCompiler;
        symbols::ClassNames& mainClassNames;

        std::vector<lexer::aToken> tokens;
        size_t current_position = 0;

        int loopDepth = 0, switchDepth = 0;

        aNode parse_package();

        aNode parse_import();
        aNode parse_quote();
        aNode parse_cast_function_declaration();
        aNode parse_class_declaration();

        aNode parse_variable_declaration();
        aNode parse_function_declaration();

        aNode parse_compound_statement();
        aNode parse_statement();
        aNode parse_statement_body();
        aNode parse_condition();

        aNode parse_return_statement();
        aNode parse_if_statement();
        aNode parse_try_statement();
        aNode parse_throw_statement();
        aNode parse_while_statement();
        aNode parse_do_while_statement();
        aNode parse_for_statement();
        aNode parse_foreach_statement();
        aNode parse_label_statement();
        aNode parse_goto_statement();
        aNode parse_switch_statement();

        aNode parse_primary_expression(bool constant = false, bool typeClass = false);
        aNode parse_expression();
        aNode parse_assignment_expression();
        aNode parse_conditional_expression();
        aNode parse_logical_or_expression();
        aNode parse_logical_and_expression();
        aNode parse_inclusive_or_expression();
        aNode parse_exclusive_or_expression();
        aNode parse_and_expression();
        aNode parse_equality_expression();
        aNode parse_relational_expression();
        aNode parse_shift_expression();
        aNode parse_additive_expression();
        aNode parse_multiplicative_expression();
        aNode parse_cast_expression();
        aNode parse_unary_expression();
        aNode parse_postfix_expression();
        aNode parse_postfix_tail(aNode left);

        aNode parse_type_name();

        aNode add_node(AstKind kind);
        aNode add_node(AstKind kind, lexer::aToken token);
        const char* error_file();
        void consume();
        lexer::aToken current_token();
        lexer::aToken current_token(int offset);
        bool match(lexer::TokenKind kind);
        bool match(lexer::TokenKind kind, int offset);
};

}

#endif
