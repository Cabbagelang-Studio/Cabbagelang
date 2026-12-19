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

#ifndef LINKER_LIBC_DETECTOR_H
#define LINKER_LIBC_DETECTOR_H

#include <string>
#include <vector>
#include <fstream>
#include <regex>
#include <unordered_set>
#include <algorithm>
#include <filesystem>

#ifdef __linux__
#include <unistd.h>
#include <limits.h>
#endif

namespace linker {

struct LibcPaths {
    std::string lib_dir;
    std::string crt1_path;
    std::string crti_path;
    std::string crtn_path;
    std::string dynamic_linker_path;
    std::vector<std::string> search_paths;

    std::string driver_path;
    std::string ffi_lib_dir;
    std::string ffi_bin_dir;
};

class LibcDetector {
    public:
        LibcPaths detect();
};

extern LibcDetector libcDetector;

}

#endif
