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

#include <linker/Linker.h>
#include <UnsafeFFI.h>
#include <utils/paths.h>

#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

#if defined(_WIN32)
#include <windows.h>
#endif

namespace linker {

namespace {

const char* const GC_LIB_FILE = "libcabbagelang_gc.a";

std::string findGcLibDir() {
    namespace fs = std::filesystem;
    std::vector<fs::path> candidates;
    if (const char* env = std::getenv("CABBAGELANG_LIB_DIR"))
        candidates.emplace_back(env);
    fs::path exeDir = utils::executable_dir();
    if (!exeDir.empty()) {
        candidates.push_back(exeDir);
        candidates.push_back(exeDir / "lib");
        candidates.push_back(exeDir / "build");
    }
    candidates.push_back(".");
    candidates.push_back("lib");
    candidates.push_back("build");

    for (const fs::path& dir : candidates) {
        std::error_code ec;
        if (fs::exists(dir / GC_LIB_FILE, ec))
            return utils::to_utf8(fs::absolute(dir, ec));
    }
    return "";
}

#if defined(_WIN32)

std::string quoted(const std::string& text) {
    return "\"" + text + "\"";
}

std::wstring widened(const std::string& text) {
    if (text.empty()) return std::wstring();
    const int size = ::MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
    if (size <= 0) return std::wstring();
    std::wstring result(static_cast<size_t>(size), L'\0');
    ::MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), result.data(), size);
    return result;
}

int runDriver(const std::string& command) {
    std::wstring line = widened(command);
    std::vector<wchar_t> mutableLine(line.begin(), line.end());
    mutableLine.push_back(L'\0');

    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    if (!::CreateProcessW(nullptr, mutableLine.data(), nullptr, nullptr, FALSE, 0,
                          nullptr, nullptr, &startup, &process))
        return -1;

    ::WaitForSingleObject(process.hProcess, INFINITE);
    DWORD status = 1;
    ::GetExitCodeProcess(process.hProcess, &status);
    ::CloseHandle(process.hThread);
    ::CloseHandle(process.hProcess);
    return status == 0 ? 0 : -1;
}

void linkWithDriver(const LibcPaths& paths,
                    const std::vector<std::string>& objects,
                    const std::string& output,
                    const std::string& gcLibDir) {
    if (paths.driver_path.empty())
        compiler_fatal("Cannot find the MinGW-w64 gcc driver. Install MinGW-w64, put gcc.exe on PATH, "
                       "or set CABBAGELANG_MINGW to the prefix that holds bin/gcc.exe.");

    std::string command = quoted(paths.driver_path);
    command += " -static -pthread -o " + quoted(output);
    for (const std::string& object : objects)
        command += " " + quoted(object);
    command += " -L" + quoted(gcLibDir) + " -lcabbagelang_gc";

    std::string ffiArchive;
    if (!paths.ffi_lib_dir.empty()) {
        std::error_code ec;
        for (const char* name : {"libffi.dll.a", "libffi.a"}) {
            std::filesystem::path candidate = std::filesystem::path(paths.ffi_lib_dir) / name;
            if (std::filesystem::exists(candidate, ec)) { ffiArchive = utils::to_utf8(candidate); break; }
        }
    }

    command += " " + quoted(ffiArchive.empty() ? std::string(CABBAGELANG_FFI_LIBRARY_PATH) : ffiArchive);
    command += " -lm";

    command += " -Wl,--image-base=0x10000000";

    if (runDriver(command) != 0)
        compiler_fatal("Linking failed: %s", command.c_str());

    if (paths.ffi_bin_dir.empty()) return;
    std::error_code ec;
    std::filesystem::path targetDir = utils::from_utf8(output).parent_path();
    if (targetDir.empty()) targetDir = utils::from_utf8(".");
    for (const auto& entry : std::filesystem::directory_iterator(paths.ffi_bin_dir, ec)) {
        if (ec) return;
        const std::string name = utils::to_utf8(entry.path().filename());
        if (name.rfind("libffi", 0) != 0 || entry.path().extension() != ".dll") continue;
        std::filesystem::copy_file(entry.path(), targetDir / name,
                                   std::filesystem::copy_options::overwrite_existing, ec);
    }
}

#endif

}

Linker::Linker() {
    libcPaths = libcDetector.detect();
}

void Linker::link(std::vector<std::string> objects, std::string output, bool dynamic) {
    std::string gcLibDir = findGcLibDir();
    if (gcLibDir.empty())
        compiler_fatal("Cannot find %s. Build the project with `make`, or set CABBAGELANG_LIB_DIR to the directory that contains it.", GC_LIB_FILE);

#if defined(_WIN32)
    (void)dynamic;
    linkWithDriver(libcPaths, objects, output, gcLibDir);
    return;
#else

    if (dynamic && libcPaths.dynamic_linker_path.empty())
        compiler_fatal("Cannot find the ELF dynamic loader (ld-linux*.so*) needed by --dynamic; "
                       "install the base C runtime for this distribution.");

    std::vector<const char*> args = {"ld.lld"};
    args.push_back("-o");
    args.push_back(output.data());
    if (dynamic) {
        // A static executable that dlopen()s a shared library maps a second
        // glibc into the process (Tk/Tcl does exactly that), and the two
        // allocators/locales then collide. -no-pie keeps crt1.o usable.
        args.push_back("-no-pie");
        args.push_back("-dynamic-linker");
        args.push_back(libcPaths.dynamic_linker_path.c_str());
    } else {
        args.push_back("-static");
    }

    for (const std::string& path : libcPaths.search_paths) {
        args.push_back("-L");
        args.push_back(path.c_str());
    }
    args.push_back("-L");
    args.push_back(gcLibDir.c_str());

    if (!libcPaths.crt1_path.empty()) {
        args.push_back(libcPaths.crt1_path.c_str());
    }
    if (!libcPaths.crti_path.empty()) {
        args.push_back(libcPaths.crti_path.c_str());
    }
    for (const std::string& obj : objects)
        args.push_back(obj.data());

    args.push_back("-lcabbagelang_gc");
    args.push_back("--start-group");
    args.push_back("-lc");
    args.push_back("-lgcc");
    args.push_back("-lgcc_eh");
    args.push_back(CABBAGELANG_FFI_LIBRARY_PATH);
    args.push_back("-lm");
#if defined(__linux__)
    args.push_back("-ldl");
#endif
    args.push_back("--end-group");

    if (!libcPaths.crtn_path.empty()) {
        args.push_back(libcPaths.crtn_path.c_str());
    }

    args.push_back(nullptr);

    lld::Result result = lld::lldMain(args, llvm::outs(), llvm::errs(), LLD_ALL_DRIVERS);
    if (result.retCode) {
        compiler_fatal("Linking failed [ERR %d].", result.retCode);
    }
#endif
}

}
