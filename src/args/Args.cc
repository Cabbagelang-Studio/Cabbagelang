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

#include <args/Args.h>

namespace args {

argparse::ArgumentParser cabbage(PROGRAM_NAME, VERSION);

void init() {
    cabbage.add_argument("input")
        .help("The source file to compile (.cbg).");
    cabbage.add_argument("-o", "--output")
        .help("Output file. An executable by default; an object/assembly file with -c/--asm.");
    cabbage.add_argument("-O", "--optimize")
        .help("Run the LLVM O3 optimization pipeline before emitting code.")
        .flag();
    cabbage.add_argument("-p", "--parse-only")
        .help("Only parse the file, getting the AST.")
        .flag();
    cabbage.add_argument("--ir")
        .help("Only generate the IR.")
        .flag();
    cabbage.add_argument("-c", "--compile-only")
        .help("Only compile the file, getting the object file.")
        .flag();
    cabbage.add_argument("--asm")
        .help("Only generate the assembly file.")
        .flag();
    cabbage.add_argument("--dynamic")
        .help("Link against the shared C library instead of a static executable; required for Tk and anything else that dlopen()s on Linux.")
        .flag();
    cabbage.add_argument("--no-cache")
        .help("Ignore .__cbg_cache and rebuild from scratch.")
        .flag();
    cabbage.add_argument("--verify")
        .help("Verify the generated IR (slower).")
        .flag();
}

}
