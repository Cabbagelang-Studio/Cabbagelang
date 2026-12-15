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

#include <compiler/Compiler.h>
#include <utils/paths.h>
#include <utils/options.h>
#include <llvm/Config/llvm-config.h>
#include <llvm/Transforms/IPO/GlobalDCE.h>
#include <llvm/Transforms/IPO/GlobalOpt.h>
#include <llvm/Transforms/IPO/Internalize.h>
#include <algorithm>
#include <sstream>
#include <vector>
symbols::ClassNames mainClassNames;

namespace {

std::vector<std::filesystem::path> compiling_stack;
std::vector<std::filesystem::path> imported_files;

bool mustStayExternal(const llvm::GlobalValue& value) {
    const llvm::StringRef name = value.getName();
    if (name == "main") return true;
    if (name.starts_with("llvm.")) return true;
    return name.size() >= 2 && name[0] == '_' && name[1] == '_';
}

void pruneUnreachable(llvm::Module& module, llvm::ModuleAnalysisManager& MAM) {
    llvm::ModulePassManager MPM;
    MPM.addPass(llvm::InternalizePass(mustStayExternal));
    MPM.addPass(llvm::GlobalDCEPass());
    MPM.addPass(llvm::GlobalOptPass());
    MPM.run(module, MAM);
}

}

namespace compiler {

const std::vector<std::filesystem::path>& Compiler::compiled_files() {
    return imported_files;
}

std::string Compiler::resolve_source_path(const std::string& name) {
    std::string relative = name;
    if (relative.size() < 4 || relative.compare(relative.size() - 4, 4, ".cbg") != 0)
        relative += ".cbg";

    std::error_code ec;
    if (std::filesystem::exists(utils::from_utf8(relative), ec))
        return relative;

    std::filesystem::path exe_dir = utils::executable_dir();
    if (!exe_dir.empty()) {
        std::filesystem::path candidate = exe_dir / utils::from_utf8(relative);
        if (std::filesystem::exists(candidate, ec))
            return utils::to_utf8(candidate);
        candidate = exe_dir / "cbg" / utils::from_utf8(relative);
        if (std::filesystem::exists(candidate, ec))
            return utils::to_utf8(candidate);
    }

    return relative;
}

parser::aNode Compiler::compile(const char* source_file, const char* output_file, bool importation) {
    std::filesystem::path current_path = std::filesystem::current_path();

    current_filename = source_file;
    lexer::Lexer lexer(*this);

    std::error_code abs_ec;
    std::filesystem::path source_abs = std::filesystem::absolute(utils::from_utf8(source_file), abs_ec);
    if (abs_ec) source_abs = utils::from_utf8(source_file);

    std::ifstream source(utils::from_utf8(source_file));
    if(!source.is_open()) {
        compiler_fatal("Failed to open source file: %s.", source_file);
    }

    if (!importation) imported_files.clear();
    std::error_code canonical_ec;
    std::filesystem::path canonical_source = std::filesystem::weakly_canonical(source_abs, canonical_ec);
    if (std::find(compiling_stack.begin(), compiling_stack.end(), canonical_source) != compiling_stack.end())
        compiler_fatal("Circular import detected: %s.", source_file);
    if (std::find(imported_files.begin(), imported_files.end(), canonical_source) != imported_files.end())
        return nullptr;
    imported_files.push_back(canonical_source);
    compiling_stack.push_back(canonical_source);

    std::filesystem::current_path(source_abs.parent_path());

    std::ostringstream source_buffer;
    source_buffer << source.rdbuf();
    std::string source_str = source_buffer.str();
    source.close();

    lexer.lex(source_str);

    std::string token_filename = utils::to_utf8(source_abs.lexically_normal());
    for (lexer::aToken token : lexer.TokenList)
        if (token) token->filename = token_filename;

    std::vector<lexer::aToken> tokens = lexer.TokenList;

    parser::Parser parser(tokens, *this, mainClassNames);
    parser::aNode parse_result = parser.parse();
    lexer.free();

    std::filesystem::current_path(current_path);
    compiling_stack.pop_back();

    if(importation){
        return parse_result;
    }

    if(args::cabbage["--parse-only"] == true){
        utils::printAst(std::move(parse_result), 0);
        return nullptr;
    }

    codegen::CodeGen codegen(*this);
    symbols::Value::gen = &codegen;
    llvm::Module* module = codegen.generate(parse_result);

    const bool optimize = args::cabbage["--optimize"] == true;
    const bool verify = args::cabbage["--verify"] == true || optimize;

    if(!module) {
        compiler_fatal("Failed to generate IR.");
    } else if (verify && llvm::verifyModule(*module, &llvm::errs())) {
        module->print(llvm::outs(), nullptr);
        compiler_fatal("IR verification failed.");
    }

    llvm::PassBuilder PB;
    llvm::ModuleAnalysisManager MAM;
    llvm::FunctionAnalysisManager FAM;
    llvm::LoopAnalysisManager LAM;
    llvm::CGSCCAnalysisManager CGAM;

    PB.registerModuleAnalyses(MAM);
    PB.registerFunctionAnalyses(FAM);
    PB.registerLoopAnalyses(LAM);
    PB.registerCGSCCAnalyses(CGAM);
    PB.crossRegisterProxies(LAM, FAM, CGAM, MAM);

    if (optimize) {
        llvm::ModulePassManager MPM;
        if (auto Err = PB.parsePassPipeline(MPM, "default<O3>")) {
            compiler_fatal("Failed to build pipeline: %s.", llvm::toString(std::move(Err)).c_str());
        }

        MPM.run(*module, MAM);
        if (llvm::verifyModule(*module, &llvm::errs())) {
            module->print(llvm::errs(), nullptr);
            compiler_fatal("Optimization broke the module.");
        }
    }

    if (args::cabbage["--ir"] == true) {
        module->print(llvm::outs(), nullptr);
        MAM.clear();
        FAM.clear();
        LAM.clear();
        CGAM.clear();
        return nullptr;
    }

    pruneUnreachable(*module, MAM);

    std::string TargetTriple = llvm::sys::getDefaultTargetTriple();
#if defined(_WIN32)

    if (TargetTriple.find("windows") != std::string::npos)
        TargetTriple = utils::bit_size == utils::BIT_32 ? "i686-w64-windows-gnu" : "x86_64-w64-windows-gnu";
#endif

    #define init(x) llvm::Initialize##x##TargetInfos(), \
                    llvm::Initialize##x##Targets(), \
                    llvm::Initialize##x##TargetMCs(), \
                    llvm::Initialize##x##AsmParsers(), \
                    llvm::Initialize##x##AsmPrinters();

#ifdef CBG_HOST_TARGET_ONLY
    LLVMInitializeX86TargetInfo();
    LLVMInitializeX86Target();
    LLVMInitializeX86TargetMC();
    LLVMInitializeX86AsmParser();
    LLVMInitializeX86AsmPrinter();
#else
    init(All);
#endif

    llvm::Triple TargetTripleObject(TargetTriple);
#if LLVM_VERSION_MAJOR >= 21
    module->setTargetTriple(TargetTripleObject);
#else
    module->setTargetTriple(TargetTriple);
#endif

    std::string Error;
    auto Target = llvm::TargetRegistry::lookupTarget(TargetTriple, Error);
    if (!Target) {
        compiler_fatal("Failed to lookup target: %s", Error.c_str());
    }

    auto CPU = "generic";
    auto Features = "";
    llvm::TargetOptions opt;
    auto RM = std::optional<llvm::Reloc::Model>();
#if defined(_WIN32)

    RM = llvm::Reloc::Static;
#endif
#if LLVM_VERSION_MAJOR >= 21
    auto TargetMachine = Target->createTargetMachine(TargetTripleObject, CPU, Features, opt, RM);
#else
    auto TargetMachine = Target->createTargetMachine(TargetTriple, CPU, Features, opt, RM);
#endif

    std::error_code EC;
    llvm::raw_fd_ostream dest(output_file, EC, llvm::sys::fs::OF_None);
    if (EC) {
        compiler_fatal("Failed to save object file: %s.", output_file);
    }

    llvm::legacy::PassManager pass;
    auto FileType = llvm::CodeGenFileType::ObjectFile;
    if (args::cabbage["--asm"] == true)
        FileType = llvm::CodeGenFileType::AssemblyFile;
    if (TargetMachine->addPassesToEmitFile(pass, dest, nullptr, FileType)) {
        compiler_fatal("TargetMachine can't emit a file of this type");
    }
    pass.run(*module);
    dest.flush();

    MAM.clear();
    FAM.clear();
    LAM.clear();
    CGAM.clear();

    return nullptr;
}

}
