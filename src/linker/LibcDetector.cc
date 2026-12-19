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

#include <linker/LibcDetector.h>

#include <cstdlib>

namespace linker {

namespace {

bool fileExists(const std::string& path) {
    return std::filesystem::exists(path) && std::filesystem::is_regular_file(path);
}

bool findFileInDirs(const std::vector<std::string>& dirs,
                    const std::string& filename,
                    std::string& outPath) {
    for (const auto& dir : dirs) {
        std::filesystem::path full = std::filesystem::path(dir) / filename;
        if (fileExists(full.string())) {
            outPath = full.string();
            return true;
        }
    }
    return false;
}

std::string getLibcSoPath() {
#ifdef __linux__
    std::ifstream maps("/proc/self/maps");
    if (!maps.is_open())
        return {};
    std::string line;
    while (std::getline(maps, line)) {
        if (line.find("libc.so") != std::string::npos ||
            line.find("libc-") != std::string::npos) {
            size_t lastSpace = line.find_last_of(" \t");
            if (lastSpace != std::string::npos) {
                std::string path = line.substr(lastSpace + 1);
                path.erase(std::remove_if(path.begin(), path.end(),
                                          [](unsigned char ch) { return std::isspace(ch); }),
                           path.end());
                if (!path.empty() && std::filesystem::exists(path)) {
                    return path;
                }
            }
        }
    }
#endif
    return {};
}

#ifdef __linux__
// The ELF interpreter a dynamic executable needs (-dynamic-linker). It is
// mapped into the running compiler, so /proc/self/maps names the exact file the
// host uses; the candidate list is the fallback for a statically built one.
std::string getDynamicLinkerPath() {
    std::ifstream maps("/proc/self/maps");
    if (maps.is_open()) {
        std::string line;
        while (std::getline(maps, line)) {
            size_t lastSpace = line.find_last_of(" \t");
            if (lastSpace == std::string::npos)
                continue;
            std::string path = line.substr(lastSpace + 1);
            path.erase(std::remove_if(path.begin(), path.end(),
                                      [](unsigned char ch) { return std::isspace(ch); }),
                       path.end());
            if (path.empty() || path[0] != '/')
                continue;
            std::string name = std::filesystem::path(path).filename().string();
            if (name.rfind("ld-", 0) == 0 && name.find(".so") != std::string::npos &&
                fileExists(path))
                return path;
        }
    }

    const std::vector<std::string> candidates = {
        "/lib64/ld-linux-x86-64.so.2",
        "/lib/x86_64-linux-gnu/ld-linux-x86-64.so.2",
        "/lib/aarch64-linux-gnu/ld-linux-aarch64.so.1",
        "/lib/ld-linux-aarch64.so.1",
        "/lib/arm-linux-gnueabihf/ld-linux-armhf.so.3",
        "/lib/ld-linux-armhf.so.3",
        "/lib/i386-linux-gnu/ld-linux.so.2",
        "/lib/ld-linux.so.2",
        "/lib/riscv64-linux-gnu/ld-linux-riscv64-lp64d.so.1",
        "/lib/powerpc64le-linux-gnu/ld64.so.2",
        "/lib/s390x-linux-gnu/ld64.so.1"
    };
    for (const std::string& candidate : candidates) {
        if (std::filesystem::exists(candidate))
            return candidate;
    }
    return {};
}
#endif

std::vector<std::string> buildCandidateDirs(const std::string& libcSoDir) {
    std::unordered_set<std::string> dirSet;
    if (!libcSoDir.empty())
        dirSet.insert(libcSoDir);

    const std::vector<std::string> commonDirs = {
        "/usr/lib", "/usr/lib64", "/lib", "/lib64",
        "/usr/local/lib", "/usr/local/lib64",
        "/usr/lib/x86_64-linux-gnu",
        "/usr/lib/aarch64-linux-gnu",
        "/usr/lib/arm-linux-gnueabihf",
        "/usr/lib/i386-linux-gnu",
        "/usr/lib/powerpc64le-linux-gnu",
        "/usr/lib/riscv64-linux-gnu",
        "/usr/lib/s390x-linux-gnu"
    };

    for (const auto& base : commonDirs) {
        dirSet.insert(base);

        std::filesystem::path gccPath = std::filesystem::path(base) / "gcc";
        if (!std::filesystem::exists(gccPath) || !std::filesystem::is_directory(gccPath))
            continue;

        try {
            for (const auto& entry : std::filesystem::directory_iterator(gccPath)) {
                if (!entry.is_directory())
                    continue;
                std::string name = entry.path().filename().string();

                bool isArch = (name.find("-linux-gnu") != std::string::npos);

                if (isArch) {
                    for (const auto& subEntry : std::filesystem::directory_iterator(entry.path())) {
                        if (!subEntry.is_directory())
                            continue;
                        std::string subName = subEntry.path().filename().string();
                        bool isVersion = std::all_of(subName.begin(), subName.end(),
                            [](char c) { return std::isdigit(c) || c == '.'; });
                        if (isVersion) {
                            dirSet.insert(subEntry.path().string());
                        }
                    }
                } else {
                    if (std::all_of(name.begin(), name.end(),
                        [](char c) { return std::isdigit(c) || c == '.'; })) {
                        dirSet.insert(entry.path().string());
                    }
                }
            }
        } catch (...) {

        }
    }

#ifdef __linux__
    std::ifstream maps("/proc/self/maps");
    if (maps.is_open()) {
        std::string line;
        while (std::getline(maps, line)) {
            size_t lastSpace = line.find_last_of(" \t");
            if (lastSpace != std::string::npos) {
                std::string path = line.substr(lastSpace + 1);
                path.erase(std::remove_if(path.begin(), path.end(),
                                          [](unsigned char ch) { return std::isspace(ch); }),
                           path.end());
                if (!path.empty() && path[0] == '/') {
                    std::filesystem::path p(path);
                    dirSet.insert(p.parent_path().string());
                }
            }
        }
    }
#endif

    std::vector<std::string> result(dirSet.begin(), dirSet.end());
    return result;
}

#ifdef _WIN32

std::string envValue(const char* name) {
    const char* value = std::getenv(name);
    return value ? std::string(value) : std::string();
}

std::vector<std::string> splitList(const std::string& value, char separator) {
    std::vector<std::string> items;
    std::string current;
    for (char ch : value) {
        if (ch == separator) {
            if (!current.empty()) items.push_back(current);
            current.clear();
        } else {
            current.push_back(ch);
        }
    }
    if (!current.empty()) items.push_back(current);
    return items;
}

std::string findGnuDriver() {
    const std::string configured = envValue("CABBAGELANG_MINGW");
    if (!configured.empty()) {
        std::filesystem::path p(configured);
        if (p.filename() == "gcc.exe" && fileExists(p.string())) return p.string();
        if (fileExists((p / "bin" / "gcc.exe").string())) return (p / "bin" / "gcc.exe").string();
        if (fileExists((p / "gcc.exe").string())) return (p / "gcc.exe").string();
    }
    for (const std::string& dir : splitList(envValue("PATH"), ';')) {
        if (dir.empty()) continue;
        std::filesystem::path candidate = std::filesystem::path(dir) / "gcc.exe";
        if (fileExists(candidate.string())) return candidate.string();
    }
    const std::vector<std::string> prefixes = {
        "C:/msys64/mingw64", "C:/MinGW64", "C:/mingw64", "C:/mingw", "C:/mingw-w64",
        "D:/MinGW64", "D:/msys64/mingw64", "D:/mingw64"
    };
    for (const std::string& prefix : prefixes) {
        std::filesystem::path candidate = std::filesystem::path(prefix) / "bin" / "gcc.exe";
        if (fileExists(candidate.string())) return candidate.string();
    }
    return {};
}

void findFfi(const std::filesystem::path& prefix, LibcPaths& paths) {
    std::vector<std::filesystem::path> roots;
    const std::string configured = envValue("CABBAGELANG_FFI_DIR");
    if (!configured.empty()) roots.emplace_back(configured);
    roots.push_back(prefix / "opt");
    roots.push_back(prefix);

    for (const std::filesystem::path& root : roots) {
        std::vector<std::filesystem::path> libDirs = {root / "lib", root};
        for (const std::filesystem::path& libDir : libDirs) {
            if (!fileExists((libDir / "libffi.dll.a").string()) &&
                !fileExists((libDir / "libffi.a").string()))
                continue;
            paths.ffi_lib_dir = libDir.string();
            std::filesystem::path binDir = root / "bin";
            std::error_code ec;
            if (std::filesystem::is_directory(binDir, ec))
                paths.ffi_bin_dir = binDir.string();
            return;
        }
    }
}

#endif

}

LibcPaths LibcDetector::detect() {
    LibcPaths paths;

#ifdef _WIN32

    const std::string driver = findGnuDriver();
    if (!driver.empty()) {
        paths.driver_path = driver;
        findFfi(std::filesystem::path(driver).parent_path().parent_path(), paths);
    }
#endif

#ifdef __linux__
    paths.dynamic_linker_path = getDynamicLinkerPath();
    std::string libcSo = getLibcSoPath();
    std::string libcSoDir;
    if (!libcSo.empty()) {
        std::filesystem::path p(libcSo);
        libcSoDir = p.parent_path().string();
    }
    std::vector<std::string> candidates = buildCandidateDirs(libcSoDir);

    std::string crt1, crti, crtn;
    bool foundCrt1 = findFileInDirs(candidates, "crt1.o", crt1);
    if (foundCrt1) {
        paths.crt1_path = crt1;
        std::filesystem::path p(crt1);
        paths.lib_dir = p.parent_path().string();
        std::string dir = paths.lib_dir;
        std::vector<std::string> singleDir = {dir};
        if (!findFileInDirs(singleDir, "crti.o", crti))
            crti.clear();
        else
            paths.crti_path = crti;
        if (!findFileInDirs(singleDir, "crtn.o", crtn))
            crtn.clear();
        else
            paths.crtn_path = crtn;
    } else {
        if (!libcSoDir.empty())
            paths.lib_dir = libcSoDir;
        else
            paths.lib_dir = "/usr/lib";
        std::string dummy;
        if (findFileInDirs(candidates, "crti.o", dummy))
            paths.crti_path = dummy;
        if (findFileInDirs(candidates, "crtn.o", dummy))
            paths.crtn_path = dummy;
    }

    paths.search_paths.push_back(paths.lib_dir);
    if (paths.lib_dir != "/usr/lib" && paths.lib_dir != "/usr/lib64" &&
        paths.lib_dir != "/lib" && paths.lib_dir != "/lib64") {
        paths.search_paths.push_back("/usr/lib");
        paths.search_paths.push_back("/usr/lib64");
        paths.search_paths.push_back("/lib");
        paths.search_paths.push_back("/lib64");
    }

    std::string gccPath;
    if (findFileInDirs(candidates, "libgcc.a", gccPath)) {
        std::filesystem::path p(gccPath);
        std::string gccDir = p.parent_path().string();
        if (std::find(paths.search_paths.begin(), paths.search_paths.end(), gccDir) == paths.search_paths.end())
            paths.search_paths.push_back(gccDir);
    }

    std::sort(paths.search_paths.begin(), paths.search_paths.end());
    paths.search_paths.erase(std::unique(paths.search_paths.begin(), paths.search_paths.end()),
                             paths.search_paths.end());
#endif

    return paths;
}

LibcDetector libcDetector;

}
