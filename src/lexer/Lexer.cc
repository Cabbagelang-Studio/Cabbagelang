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

#include <lexer/Lexer.h>

namespace lexer {

namespace {

inline bool is_ident_start(unsigned char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

inline bool is_ident_char(unsigned char c) {
    return is_ident_start(c) || (c >= '0' && c <= '9');
}

inline bool is_digit(unsigned char c) { return c >= '0' && c <= '9'; }

inline int hex_value(unsigned char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

void append_utf8(std::string& out, unsigned int code) {
    if (code < 0x80) {
        out.push_back((char)code);
    } else if (code < 0x800) {
        out.push_back((char)(0xC0 | (code >> 6)));
        out.push_back((char)(0x80 | (code & 0x3F)));
    } else if (code < 0x10000) {
        out.push_back((char)(0xE0 | (code >> 12)));
        out.push_back((char)(0x80 | ((code >> 6) & 0x3F)));
        out.push_back((char)(0x80 | (code & 0x3F)));
    } else {
        out.push_back((char)(0xF0 | (code >> 18)));
        out.push_back((char)(0x80 | ((code >> 12) & 0x3F)));
        out.push_back((char)(0x80 | ((code >> 6) & 0x3F)));
        out.push_back((char)(0x80 | (code & 0x3F)));
    }
}

}

Lexer::Lexer(compiler::Compiler& compiler)
    : mainCompiler(compiler), current_line(1), current_column(1) {
    TokenList.resize(0);
}

void Lexer::advance(const std::string& input, size_t& pos, size_t count) {
    size_t end = pos + count;
    if (end > input.size()) end = input.size();
    for (; pos < end; ++pos) {
        if (input[pos] == '\n') {
            current_line++;
            current_column = 1;
        } else if (input[pos] == '\t') {
            current_column += 8 - ((current_column - 1) % 8);
        } else {
            current_column++;
        }
    }
}

void Lexer::lex(const std::string& input) {
    size_t pos = 0;

    if (input.size() >= 3 && (unsigned char)input[0] == 0xEF && (unsigned char)input[1] == 0xBB &&
        (unsigned char)input[2] == 0xBF)
        pos = 3;

    while (pos < input.size()) {
        unsigned char currentChar = (unsigned char)input[pos];
        if (std::isspace(currentChar)) {
            advance(input, pos, 1);
            continue;
        }

        if (currentChar == '/' && pos + 1 < input.size() && input[pos + 1] == '*') {
            comment(input, pos);
            continue;
        }

        if (currentChar == '/' && pos + 1 < input.size() && input[pos + 1] == '/') {
            while (pos < input.size() && input[pos] != '\n') advance(input, pos, 1);
            continue;
        }

        if (currentChar >= 0x80) {
            compilation_error(mainCompiler.current_filename.data(), current_line, current_column, 101);
            size_t skip = 1;
            if ((currentChar & 0xE0) == 0xC0) skip = 2;
            else if ((currentChar & 0xF0) == 0xE0) skip = 3;
            else if ((currentChar & 0xF8) == 0xF0) skip = 4;
            if (pos + skip > input.size()) skip = 1;
            advance(input, pos, skip);
            continue;
        }

        if (matchKeyword(input, pos)) continue;

        if (matchLiteral(input, pos)) continue;

        if (matchOperator(input, pos)) continue;

        compilation_error(mainCompiler.current_filename.data(), current_line, current_column, 101);
        advance(input, pos, 1);
    }

    warning_error_summary();
}

void Lexer::add_token(TokenKind type, const std::string& value) {
    TokenList.push_back(create_token(type, value, current_line, current_column));
}

void Lexer::comment(const std::string& input, size_t& pos) {

    int line = current_line;
    int column = current_column;
    advance(input, pos, 2);
    while (pos + 1 < input.size()) {
        if (input[pos] == '*' && input[pos + 1] == '/') {
            advance(input, pos, 2);
            return;
        }
        advance(input, pos, 1);
    }
    compilation_error(mainCompiler.current_filename.data(), line, column, 102);

    advance(input, pos, input.size() - pos);
}

bool Lexer::matchKeyword(const std::string& input, size_t& pos) {
    static const std::unordered_map<std::string, TokenKind> keywords = {
        {"int", TOKEN_INT}, {"short", TOKEN_SHORT}, {"long", TOKEN_LONG},
        {"float", TOKEN_FLOAT}, {"double", TOKEN_DOUBLE}, {"char", TOKEN_CHAR},
        {"void", TOKEN_VOID}, {"bool", TOKEN_BOOL}, {"byte", TOKEN_BYTE},
        {"true", TOKEN_TRUE}, {"false", TOKEN_FALSE}, {"null", TOKEN_NULL},
        {"and", TOKEN_AND}, {"or", TOKEN_OR}, {"not", TOKEN_NOT},
        {"const", TOKEN_CONST}, {"volatile", TOKEN_VOLATILE}, {"static", TOKEN_STATIC}, {"cast", TOKEN_CAST}, {"inline", TOKEN_INLINE},
        {"break", TOKEN_BREAK}, {"case", TOKEN_CASE}, {"switch", TOKEN_SWITCH},
        {"continue", TOKEN_CONTINUE}, {"default", TOKEN_DEFAULT}, {"label", TOKEN_LABEL},
        {"goto", TOKEN_GOTO}, {"return", TOKEN_RETURN}, {"if", TOKEN_IF}, {"else", TOKEN_ELSE},
        {"for", TOKEN_FOR}, {"foreach", TOKEN_FOREACH}, {"while", TOKEN_WHILE}, {"do", TOKEN_DO},
        {"import", TOKEN_IMPORT}, {"package", TOKEN_PACKAGE}, {"quote", TOKEN_QUOTE},
        {"class", TOKEN_CLASS}, {"public", TOKEN_PUBLIC}, {"protected", TOKEN_PROTECTED}, {"shared", TOKEN_SHARED},
        {"private", TOKEN_PRIVATE}, {"new", TOKEN_NEW}, {"self", TOKEN_SELF}, {"super", TOKEN_SUPER}, {"operator", TOKEN_OPERATOR},
        {"try", TOKEN_TRY}, {"catch", TOKEN_CATCH}, {"throw", TOKEN_THROW}, {"finally", TOKEN_FINALLY}
    };

    if (!is_ident_start((unsigned char)input[pos])) return false;
    size_t end = pos;
    while (end < input.size() && is_ident_char((unsigned char)input[end])) ++end;
    if (end < input.size() && (unsigned char)input[end] >= 0x80) return false;
    std::string identifier = input.substr(pos, end - pos);
    auto it = keywords.find(identifier);
    if (it == keywords.end()) return false;

    std::string data = identifier;
    if (identifier == "and") data = "&&";
    else if (identifier == "or") data = "||";
    else if (identifier == "not") data = "!";

    add_token(it->second, data);
    advance(input, pos, end - pos);
    return true;
}

bool Lexer::matchLiteral(const std::string& input, size_t& pos) {
    size_t start = pos;
    unsigned char c = (unsigned char)input[pos];

    if (is_digit(c) || (c == '.' && pos + 1 < input.size() && is_digit((unsigned char)input[pos + 1]))) {
        size_t p = pos;
        bool isFloat = false;
        bool valid = true;

        if (input[p] == '0' && p + 1 < input.size() && (input[p + 1] == 'x' || input[p + 1] == 'X')) {
            p += 2;
            size_t digits = 0;
            while (p < input.size() && hex_value((unsigned char)input[p]) >= 0) { ++p; ++digits; }
            if (digits == 0) valid = false;
        } else if (input[p] == '0' && p + 1 < input.size() && (input[p + 1] == 'b' || input[p + 1] == 'B')) {
            p += 2;
            size_t digits = 0;
            while (p < input.size() && (input[p] == '0' || input[p] == '1')) { ++p; ++digits; }
            if (digits == 0) valid = false;
        } else {
            while (p < input.size() && is_digit((unsigned char)input[p])) ++p;
            if (p < input.size() && input[p] == '.') {
                if (p + 1 >= input.size() || input[p + 1] != '.') {

                    isFloat = true;
                    ++p;
                    while (p < input.size() && is_digit((unsigned char)input[p])) ++p;
                }

            }
            if (p < input.size() && (input[p] == 'e' || input[p] == 'E')) {
                isFloat = true;
                ++p;
                if (p < input.size() && (input[p] == '+' || input[p] == '-')) ++p;
                size_t digits = 0;
                while (p < input.size() && is_digit((unsigned char)input[p])) { ++p; ++digits; }
                if (digits == 0) valid = false;
            }
        }

        while (p < input.size() && std::isalpha((unsigned char)input[p])) {
            unsigned char s = (unsigned char)input[p];
            if (isFloat && (s == 'f' || s == 'F')) { ++p; continue; }
            if (isFloat && (s == 'l' || s == 'L')) { ++p; continue; }
            if (!isFloat && (s == 'u' || s == 'U' || s == 'l' || s == 'L')) { ++p; continue; }
            valid = false;
            ++p;
        }

        if (p < input.size() && (is_ident_char((unsigned char)input[p]) || input[p] == '.')) {
            valid = false;
            while (p < input.size() && (is_ident_char((unsigned char)input[p]) || input[p] == '.')) ++p;
        }

        if (!valid) {
            compilation_error(mainCompiler.current_filename.data(), current_line, current_column, 105,
                             input.substr(start, p - start).data());
            advance(input, pos, p - pos);
            return true;
        }

        add_token(isFloat ? TOKEN_FLOAT_LITERAL : TOKEN_INT_LITERAL, input.substr(start, p - start));
        advance(input, pos, p - pos);
        return true;
    }

    if (c == '"') {
        size_t p = pos + 1;
        std::string decoded;
        bool terminated = false;
        while (p < input.size()) {
            unsigned char ch = (unsigned char)input[p];
            if (ch == '"') { ++p; terminated = true; break; }
            if (ch == '\n') break;
            if (ch == '\\') {
                if (p + 1 >= input.size()) break;
                std::string bytes;
                readEscape(input, p, bytes);
                decoded += bytes;
                continue;
            }
            decoded.push_back((char)ch);
            ++p;
        }
        if (!terminated) {
            compilation_error(mainCompiler.current_filename.data(), current_line, current_column, 103);
            advance(input, pos, p - pos);
            return true;
        }
        add_token(TOKEN_STRING_LITERAL, "\"" + decoded + "\"");
        advance(input, pos, p - pos);
        return true;
    }

    if (c == '\'') {
        size_t p = pos + 1;
        std::string decoded;
        bool terminated = false;
        bool valid = true;
        while (p < input.size()) {
            unsigned char ch = (unsigned char)input[p];
            if (ch == '\'') { ++p; terminated = true; break; }
            if (ch == '\n') break;
            if (ch == '\\') {
                if (p + 1 >= input.size()) break;
                std::string bytes;
                readEscape(input, p, bytes);
                decoded += bytes;
                continue;
            }
            decoded.push_back((char)ch);
            ++p;
        }
        if (decoded.size() != 1) valid = false;
        if (!terminated) {
            compilation_error(mainCompiler.current_filename.data(), current_line, current_column, 104);
            advance(input, pos, p - pos);
            return true;
        }
        if (!valid) {
            compilation_error(mainCompiler.current_filename.data(), current_line, current_column, 106,
                             input.substr(start, p - start).data());
            advance(input, pos, p - pos);
            return true;
        }
        add_token(TOKEN_CHAR_LITERAL, "'" + decoded + "'");
        advance(input, pos, p - pos);
        return true;
    }

    if (is_ident_start(c)) {
        size_t p = pos;
        while (p < input.size() && is_ident_char((unsigned char)input[p])) ++p;
        add_token(TOKEN_IDENTIFIER, input.substr(start, p - start));
        advance(input, pos, p - pos);
        return true;
    }

    return false;
}

void Lexer::readEscape(const std::string& input, size_t& p, std::string& out) {
    ++p;
    if (p >= input.size()) return;
    char e = input[p++];
    switch (e) {
        case 'a': out.push_back('\a'); break;
        case 'b': out.push_back('\b'); break;
        case 'f': out.push_back('\f'); break;
        case 'n': out.push_back('\n'); break;
        case 'r': out.push_back('\r'); break;
        case 't': out.push_back('\t'); break;
        case 'v': out.push_back('\v'); break;
        case '\\': out.push_back('\\'); break;
        case '\'': out.push_back('\''); break;
        case '"': out.push_back('"'); break;
        case '?': out.push_back('?'); break;
        case 'x': {
            int value = 0;
            int digits = 0;
            while (p < input.size() && digits < 2 && hex_value((unsigned char)input[p]) >= 0) {
                value = value * 16 + hex_value((unsigned char)input[p]);
                ++p;
                ++digits;
            }
            if (digits == 0) {
                out.push_back('x');
            } else {
                out.push_back((char)(value & 0xFF));
            }
            break;
        }
        case 'u':
        case 'U': {
            unsigned int value = 0;
            size_t digits = (e == 'u') ? 4 : 8;
            size_t read = 0;
            while (p < input.size() && read < digits && hex_value((unsigned char)input[p]) >= 0) {
                value = value * 16 + (unsigned int)hex_value((unsigned char)input[p]);
                ++p;
                ++read;
            }
            if (read != digits) {
                compilation_error(mainCompiler.current_filename.data(), current_line, current_column, 107, "\\");
            } else {
                append_utf8(out, value);
            }
            break;
        }
        default:
            if (e >= '0' && e <= '7') {
                int value = e - '0';
                int digits = 1;
                while (p < input.size() && digits < 3 && input[p] >= '0' && input[p] <= '7') {
                    value = value * 8 + (input[p] - '0');
                    ++p;
                    ++digits;
                }
                out.push_back((char)(value & 0xFF));
            } else {
                out.push_back(e);
            }
            break;
    }
}

bool Lexer::matchOperator(const std::string& input, size_t& pos) {
    static const std::vector<std::pair<std::string, TokenKind>> operators = {
        {"...", TOKEN_ELLIPSIS}, {">>=", TOKEN_SHIFT_RIGHT_ASSIGN}, {"<<=", TOKEN_SHIFT_LEFT_ASSIGN},
        {"+=", TOKEN_ADD_ASSIGN}, {"-=", TOKEN_SUB_ASSIGN}, {"*=", TOKEN_MUL_ASSIGN},
        {"/=", TOKEN_DIV_ASSIGN}, {"%=", TOKEN_MOD_ASSIGN}, {"&=", TOKEN_BIT_AND_ASSIGN},
        {"^=", TOKEN_BIT_XOR_ASSIGN}, {"|=", TOKEN_BIT_OR_ASSIGN}, {"~=", TOKEN_BIT_NOT_ASSIGN},
        {">>", TOKEN_SHIFT_RIGHT}, {"<<", TOKEN_SHIFT_LEFT}, {"++", TOKEN_INC}, {"--", TOKEN_DEC},
        {"&&", TOKEN_AND}, {"||", TOKEN_OR}, {"<=", TOKEN_LTE}, {">=", TOKEN_GTE},
        {"==", TOKEN_EQ}, {"!=", TOKEN_NEQ}, {";", TOKEN_SEMICOLON}, {"{", TOKEN_LBRACE}, {"}", TOKEN_RBRACE},
        {",", TOKEN_COMMA}, {":", TOKEN_COLON}, {"=", TOKEN_ASSIGN}, {"(", TOKEN_LPAREN}, {")", TOKEN_RPAREN},
        {"[", TOKEN_LBRACKET}, {"]", TOKEN_RBRACKET}, {".", TOKEN_DOT}, {"&", TOKEN_BIT_AND}, {"!", TOKEN_NOT},
        {"~", TOKEN_BIT_NOT}, {"-", TOKEN_SUB}, {"+", TOKEN_ADD}, {"*", TOKEN_MUL}, {"/", TOKEN_DIV},
        {"%", TOKEN_MOD}, {"<", TOKEN_LT}, {">", TOKEN_GT}, {"^", TOKEN_BIT_XOR}, {"|", TOKEN_BIT_OR},
        {"?", TOKEN_QUESTION}
    };

    for (const auto& [op, tokenType] : operators) {
        if (input.size() >= pos + op.size() && input.compare(pos, op.size(), op) == 0) {
            add_token(tokenType, op);
            advance(input, pos, op.size());
            return true;
        }
    }
    return false;
}

void Lexer::free(){
    for (auto& token : TokenList)
        delete token;
}

}
