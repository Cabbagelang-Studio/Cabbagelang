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

#include <exception>
#include <filesystem>
#include <iostream>

namespace utils {

void init(int argc, char** argv){

    if(sizeof(void*) == 8)
        bit_size = BIT_64;
    else
        bit_size = BIT_32;
    args::init();
    try {
        args::cabbage.parse_args(argc, argv);
    } catch (const std::exception& err) {

        std::cerr << err.what() << std::endl << args::cabbage;
        compiler_exit(1);
    }

    namespace fs = std::filesystem;
    fs::path config_path = "config.ini";
    std::error_code ec;
    if (!fs::exists(config_path, ec)) {
        fs::path exe_dir = executable_dir();
        if (!exe_dir.empty() && fs::exists(exe_dir / "config.ini", ec))
            config_path = exe_dir / "config.ini";
    }
    iniFile = mINI::INIFile(utils::to_utf8(config_path));
    iniFile.read(ini);

    if (!utils::ini.has("TERMINAL") || !utils::ini["TERMINAL"].has("Lang")) {
        utils::ini["TERMINAL"]["Lang"] = "./lang/en_US.lang";

        if (!utils::iniFile.write(utils::ini)) {
            compiler_fatal("Failed to write to config file.");
        }
    }

    fs::path lang_path = utils::ini["TERMINAL"]["Lang"];
    if (lang_path.is_relative() && !fs::exists(lang_path, ec) && config_path.has_parent_path()) {
        fs::path candidate = config_path.parent_path() / lang_path;
        if (fs::exists(candidate, ec))
            lang_path = candidate;
    }
    load_lang_file(utils::to_utf8(lang_path).c_str());
}

}
