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

#include <utils/init.h>
#include <utils/paths.h>
#include <compiler/Compiler.h>
#include <linker/Linker.h>
#include <cache/Cache.h>
#include <CompilerInfo.h>

#include <exception>
#include <filesystem>
#include <string>
#include <system_error>
#include <vector>

#if defined(_WIN32)
#include <windows.h>
#include <shellapi.h>

static std::string toUtf8(const wchar_t* text);
#endif

compiler::Compiler mainCompiler;
linker::Linker mainLinker;

namespace {

namespace fs = std::filesystem;

std::string build_flags() {
    std::string flags = "v=";
    flags += VERSION;
    flags += ";opt=";
    flags += args::cabbage["--optimize"] == true ? "1" : "0";
    flags += ";bits=";
    flags += utils::bit_size == utils::BIT_64 ? "64" : "32";
#if defined(_WIN32)
    flags += ";os=windows-gnu";
#else
    flags += ";os=linux";
#endif
    return flags;
}

int run() {
    const std::string input = args::cabbage.get<std::string>("input");
    const bool parseOnly = args::cabbage["--parse-only"] == true;
    const bool irOnly = args::cabbage["--ir"] == true;
    const bool asmOnly = args::cabbage["--asm"] == true;
    const bool compileOnly = args::cabbage["--compile-only"] == true;

    const std::string stem = utils::to_utf8(utils::from_utf8(input).stem());
    if (stem.empty())
        compiler_fatal("Invalid input file name: %s.", input.c_str());

    std::string output = args::cabbage.present<std::string>("--output").value_or("");

    if (parseOnly || irOnly) {
        mainCompiler.compile(input.c_str(), "", false);
        return 0;
    }

    if (asmOnly || compileOnly) {
        if (output.empty())
            output = stem + (asmOnly ? ".s" : ".o");
        mainCompiler.compile(input.c_str(), output.c_str(), false);
        return 0;
    }

    if (output.empty())
        output = stem;

    const bool useCache = args::cabbage["--no-cache"] != true;
    cache::Cache buildCache(cache::Cache::default_directory());
    cache::Key cacheKey;
    cacheKey.root_source = std::filesystem::path(utils::from_utf8(compiler::Compiler::resolve_source_path(input)));
    cacheKey.flags = build_flags();
    cacheKey.build_stamp = cache::build_stamp();

    fs::path object = utils::from_utf8(output + ".o");
    bool cached = false;
    if (useCache) cached = buildCache.lookup(cacheKey, object);

    if (!cached) {
        object = utils::from_utf8(output + ".o");
        mainCompiler.compile(input.c_str(), utils::to_utf8(object).c_str(), false);
        if (useCache) buildCache.commit(cacheKey, object, compiler::Compiler::compiled_files());
    }

    mainLinker.link({utils::to_utf8(object)}, output, args::cabbage["--dynamic"] == true);

    if (!cached) {
        std::error_code ec;
        fs::remove(object, ec);
    }
    return 0;
}

}

class Main{
    public:
    Main(int argc, char** argv){
        utils::init(argc, argv);

        int status = 0;
        try {
            status = run();
        } catch (const std::exception& e) {
            compiler_fatal("Internal compiler error: %s.", e.what());
        }

        compiler_exit(status);
    }
};

int main(int argc, char** argv){
#if defined(_WIN32)

    int wide_argc = 0;
    LPWSTR* wide_argv = ::CommandLineToArgvW(::GetCommandLineW(), &wide_argc);
    if (wide_argv && wide_argc > 0) {

        std::vector<std::string> storage;
        storage.reserve(static_cast<size_t>(wide_argc));
        for (int i = 0; i < wide_argc; ++i) storage.push_back(toUtf8(wide_argv[i]));
        ::LocalFree(wide_argv);

        std::vector<char*> utf8_argv;
        utf8_argv.reserve(storage.size() + 1);
        for (std::string& argument : storage) utf8_argv.push_back(argument.data());
        utf8_argv.push_back(nullptr);

        Main main(wide_argc, utf8_argv.data());
        return 0;
    }
#endif
    Main main(argc, argv);
    return 0;
}

#if defined(_WIN32)

static std::string toUtf8(const wchar_t* text) {
    if (!text) return {};
    const int size = ::WideCharToMultiByte(CP_UTF8, 0, text, -1, nullptr, 0, nullptr, nullptr);
    if (size <= 0) return {};
    std::string result(static_cast<size_t>(size - 1), '\0');
    ::WideCharToMultiByte(CP_UTF8, 0, text, -1, result.data(), size, nullptr, nullptr);
    return result;
}

#endif
