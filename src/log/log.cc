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

#include <log/log.h>
#include <utils/paths.h>
#include <fstream>
#include <sstream>
#include <lld/Common/ErrorHandler.h>
#include <llvm/Support/raw_ostream.h>

static int warnings_count = 0;
static int errors_count = 0;
static std::unordered_map<int, std::string> lang_table;

static int extract_id(const std::string& key) {
    int num = 0;
    for (char c : key) {
        if (c >= '0' && c <= '9') num = num * 10 + (c - '0');
    }
    return num;
}

static std::string format_message(const std::string& tmpl, const std::vector<std::string>& args) {
    std::string result;
    size_t pos = 0;
    size_t arg_idx = 0;

    while (pos < tmpl.size()) {
        size_t pct = tmpl.find('%', pos);
        if (pct == std::string::npos) {
            result.append(tmpl, pos);
            break;
        }
        result.append(tmpl, pos, pct - pos);

        if (pct + 1 < tmpl.size()) {
            char next = tmpl[pct + 1];
            if (next == 's') {
                if (arg_idx < args.size()) {
                    result.append(args[arg_idx]);
                    ++arg_idx;
                } else {
                    result.append("%s");
                }
                pos = pct + 2;
            } else if (next == '%') {
                result.append("%");
                pos = pct + 2;
            } else {
                result.append("%");
                result.append(1, next);
                pos = pct + 2;
            }
        } else {
            result.append("%");
            pos = pct + 1;
        }
    }
    return result;
}

void load_lang_file(const char* path) {
    std::ifstream file(utils::from_utf8(path));
    if (!file.is_open()) {
        compiler_fatal("Failed to open lang file: %s\n", path);
        return;
    }

    std::string line;
    std::string current_key;
    std::string current_msg;
    bool first_line = true;

    while (std::getline(file, line)) {

        if (first_line) {
            if (line.rfind("\xEF\xBB\xBF", 0) == 0) line.erase(0, 3);
            first_line = false;
        }

        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;

        if (line[0] == '[') {
            if (!current_key.empty()) {
                lang_table[extract_id(current_key)] = current_msg;
                current_msg.clear();
            }
            size_t end = line.find(']');
            if (end != std::string::npos)
                current_key = line.substr(1, end - 1);
        } else {
            if (!current_msg.empty()) current_msg += "\n";
            current_msg += line;
        }
    }
    if (!current_key.empty())
        lang_table[extract_id(current_key)] = current_msg;
}

const char* get_lang_message(int id) {
    auto it = lang_table.find(id);
    if (it != lang_table.end()) return it->second.c_str();
    return "Unknown error/warning/info ID.";
}

static void print_code_snippet(const char* filename, int line, int column) {
    std::ifstream file(utils::from_utf8(filename));
    if (!file.is_open()) return;

    std::string code_line;
    int lineno = 1;
    while (std::getline(file, code_line)) {
        if (lineno == line) {

            printf("    %s\n", code_line.c_str());

            printf("    ");
            for (int i = 1; i < column; ++i) {
                if (i <= code_line.length() && code_line[i-1] == '\t')
                    printf("\t");
                else
                    printf(" ");
            }
            printf("^\n");
            break;
        }
        lineno++;
    }
}

void compilation_info(const char* filename, int line, int column, int outID, ...) {
    va_list args;
    va_start(args, outID);

    const char* msg = get_lang_message(outID);

    colorized_printf(LOG_CYAN, "[INFO] %s %d:%d (CINFO%d): ", filename, line, column, outID);
    vprintf(msg, args);
    va_end(args);
    printf("\n");

    print_code_snippet(filename, line, column);
}

void compilation_warning(const char* filename, int line, int column, int outID, ...) {
    va_list args;
    va_start(args, outID);

    const char* msg = get_lang_message(outID);

    colorized_printf(LOG_YELLOW, "[WARNING] %s %d:%d (CWARN%d): ", filename, line, column, outID);
    vprintf(msg, args);
    va_end(args);
    printf("\n");

    print_code_snippet(filename, line, column);
    warnings_count++;
}

void compilation_error(const char* filename, int line, int column, int outID, ...) {
    va_list args;
    va_start(args, outID);

    const char* msg = get_lang_message(outID);

    colorized_printf(LOG_RED, "[ERROR] %s %d:%d (CERR%d): ", filename, line, column, outID);
    vprintf(msg, args);
    va_end(args);
    printf("\n");

    print_code_snippet(filename, line, column);
    errors_count++;
}

void compilation_error(const char* filename, int line, int column, int outID, const std::vector<std::string>& args) {
    const char* msg_template = get_lang_message(outID);
    std::string full_msg = format_message(msg_template, args);

    colorized_printf(LOG_RED, "[ERROR] %s %d:%d (CERR%d): ", filename, line, column, outID);
    printf("%s", full_msg.c_str());
    printf("\n");

    print_code_snippet(filename, line, column);
    errors_count++;
}

void compilation_warning(const char* filename, int line, int column, int outID, const std::vector<std::string>& args) {
    const char* msg_template = get_lang_message(outID);
    std::string full_msg = format_message(msg_template, args);

    colorized_printf(LOG_YELLOW, "[WARNING] %s %d:%d (CWARN%d): ", filename, line, column, outID);
    printf("%s", full_msg.c_str());
    printf("\n");

    print_code_snippet(filename, line, column);
    warnings_count++;
}

void compilation_info(const char* filename, int line, int column, int outID, const std::vector<std::string>& args) {
    const char* msg_template = get_lang_message(outID);
    std::string full_msg = format_message(msg_template, args);

    colorized_printf(LOG_CYAN, "[INFO] %s %d:%d (CINFO%d): ", filename, line, column, outID);
    printf("%s", full_msg.c_str());
    printf("\n");

    print_code_snippet(filename, line, column);
}

void compiler_fatal(const char* msg, ...) {
    va_list args;
    va_start(args, msg);
    colorized_printf(LOG_RED, "[FATAL] ");
    vprintf(msg, args);
    va_end(args);
    printf("\n");
    compiler_exit(1);
}

void compiler_exit(int code) {
    fflush(stdout);
    fflush(stderr);
    llvm::outs().flush();
    llvm::errs().flush();
    lld::exitLld(code);
}

void warning_error_summary() {
    if (warnings_count > 0)
        colorized_printf(LOG_YELLOW, "%d warning(s) detected\n", warnings_count);
    if (errors_count > 0) {
        colorized_printf(LOG_RED, "%d error(s) detected\n", errors_count);
        compiler_exit(1);
    }
}
