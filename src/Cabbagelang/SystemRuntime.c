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

#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct CBGString {
    uint64_t serial;
    char* data;
    int32_t length;
} CBGString;

void* __cabbagelang_gc_new_raw(size_t size);

static CBGString* cbg_string(const char* text) {
    size_t length = strlen(text);

    char* data = (char*)__cabbagelang_gc_new_raw(length + 1);
    memcpy(data, text, length + 1);

    CBGString* string = (CBGString*)__cabbagelang_gc_new_raw(sizeof(CBGString));
    string->serial = 0;
    string->data = data;
    string->length = (int32_t)length;
    return string;
}

#if defined(_WIN32)
#include <io.h>
#include <windows.h>

static UINT cbg_saved_output_cp;
static UINT cbg_saved_input_cp;
static int cbg_console_cp_saved = 0;

static void cbg_console_cp_restore(void) {
    if (!cbg_console_cp_saved) return;
    SetConsoleOutputCP(cbg_saved_output_cp);
    SetConsoleCP(cbg_saved_input_cp);
    cbg_console_cp_saved = 0;
}

void __cabbagelang_system_console_init(void) {
    if (!_isatty(_fileno(stdout))) return;
    cbg_saved_output_cp = GetConsoleOutputCP();
    cbg_saved_input_cp = GetConsoleCP();
    if (cbg_saved_output_cp == CP_UTF8 && cbg_saved_input_cp == CP_UTF8) return;
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
    cbg_console_cp_saved = 1;
    atexit(cbg_console_cp_restore);
}
#else
void __cabbagelang_system_console_init(void) {

}
#endif

CBGString* __cabbagelang_system_platform(void) {
#if defined(_WIN32)
    return cbg_string("win32");
#elif defined(__APPLE__)
    return cbg_string("darwin");
#else
    return cbg_string("linux");
#endif
}

CBGString* __cabbagelang_system_getenv(const char* name) {
    const char* value = getenv(name);
    if (!value) return NULL;
    return cbg_string(value);
}

int32_t __cabbagelang_system_system(const char* command) {
    return (int32_t)system(command);
}

int32_t __cabbagelang_system_setenv(const char* name, const char* value, int32_t overwrite) {
#if defined(_WIN32)

    if (!overwrite && getenv(name)) return 0;
    return _putenv_s(name, value) == 0 ? 0 : -1;
#else
    return (int32_t)setenv(name, value, overwrite);
#endif
}

void __cabbagelang_system_exit(int32_t status) {
    exit((int)status);
}

void __cabbagelang_report_uncaught(const char* message, int32_t length) {
    if (message && length > 0) {
        fprintf(stderr, "Cabbagelang Runtime Panic, aborted: %.*s\n", (int)length, message);
        return;
    }
    fputs("Cabbagelang Runtime Panic, aborted\n", stderr);
}
