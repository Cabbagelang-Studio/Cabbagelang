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

#ifndef COMPILER_COMPILER_H
#define COMPILER_COMPILER_H

#include <symbols/ClassNames.h>
#include <lexer/Token.h>
#include <parser/Ast.h>
#include <utils/debug.h>
#include <args/Args.h>
#include <utils/ini.h>
#include <fstream>
#include <string>
#include <filesystem>
#include <vector>
#include <stdio.h>
#include <llvm/IR/Verifier.h>
#include <llvm/Passes/PassBuilder.h>
#include <llvm/Target/TargetMachine.h>
#include <llvm/TargetParser/Host.h>
#include <llvm/MC/TargetRegistry.h>
#include <llvm/Support/FileSystem.h>
#include <llvm/Support/raw_ostream.h>
#include <llvm/Support/TargetSelect.h>
#include <llvm/IR/LegacyPassManager.h>

extern symbols::ClassNames mainClassNames;

namespace compiler {

class Compiler {
    public:
        parser::aNode compile(const char *source_file, const char *output_file, bool importation);

        static std::string resolve_source_path(const std::string &name);
        std::string current_filename="";
        std::string current_package="";
        static const std::vector<std::filesystem::path>& compiled_files();
    private:
};

}

#include <lexer/Lexer.h>
#include <parser/Parser.h>
#include <codegen/CodeGen.h>

#endif
