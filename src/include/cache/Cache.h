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

#ifndef CACHE_CACHE_H
#define CACHE_CACHE_H

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace cache {

struct Key {
    std::filesystem::path root_source;
    std::string flags;
    std::string build_stamp;
};

std::string to_string(const Key& key);

std::string hash_text(const std::string& text);

std::string hash_file(const std::filesystem::path& path, bool& ok);

std::string build_stamp();

class Cache {
    public:
        explicit Cache(std::filesystem::path directory);

        static std::filesystem::path default_directory();

        bool lookup(const Key& key, std::filesystem::path& object) const;

        void commit(const Key& key,
                    const std::filesystem::path& object,
                    const std::vector<std::filesystem::path>& inputs) const;

        const std::filesystem::path& directory() const { return dir; }

    private:
        std::filesystem::path entry_of(const Key& key) const;
        std::filesystem::path dir;
};

}

#endif
