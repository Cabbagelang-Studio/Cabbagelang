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

#include <cache/Cache.h>
#include <utils/paths.h>

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <system_error>

namespace cache {

namespace {

namespace fs = std::filesystem;

const char* const MANIFEST_NAME = "entry.ini";
const char* const OBJECT_NAME = "out.o";
const char* const MANIFEST_MAGIC = "cbgcache";
const int MANIFEST_VERSION = 2;

const std::size_t ENTRY_LIMIT = 2048;

const uint64_t FNV_OFFSET = 14695981039346656037ULL;
const uint64_t FNV_PRIME = 1099511628211ULL;

void fnv_feed(uint64_t& hash, const void* data, std::size_t size) {
    const unsigned char* bytes = static_cast<const unsigned char*>(data);
    for (std::size_t index = 0; index < size; ++index) {
        hash ^= static_cast<uint64_t>(bytes[index]);
        hash *= FNV_PRIME;
    }
}

std::string to_hex(uint64_t value) {
    static const char* digits = "0123456789abcdef";
    std::string text(16, '0');
    for (int index = 15; index >= 0; --index) {
        text[index] = digits[value & 0xf];
        value >>= 4;
    }
    return text;
}

std::string lowercase(std::string text) {
    for (char& character : text)
        if (character >= 'A' && character <= 'Z')
            character = static_cast<char>(character - 'A' + 'a');
    return text;
}

std::string normalised_path(const fs::path& path) {
    std::error_code ec;
    fs::path canonical = fs::weakly_canonical(path, ec);
    if (ec) canonical = path;
    std::string text = utils::to_utf8(canonical.lexically_normal());
#if defined(_WIN32)
    text = lowercase(text);
#endif
    return text;
}

fs::path temporary_next_to(const fs::path& target) {
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    return target.parent_path() / (target.filename().string() + ".tmp" + std::to_string(stamp));
}

bool rename_over(const fs::path& from, const fs::path& to) {
    std::error_code ec;
    fs::rename(from, to, ec);
    if (ec) {
        fs::remove(to, ec);
        ec.clear();
        fs::rename(from, to, ec);
    }
    return !ec;
}

std::string read_line_value(const std::string& line, const std::string& prefix) {
    if (line.size() < prefix.size() || line.compare(0, prefix.size(), prefix) != 0)
        return std::string();
    return line.substr(prefix.size());
}

void prune_if_full(const fs::path& dir) {
    std::error_code ec;
    std::vector<std::pair<fs::file_time_type, fs::path>> entries;
    for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code inner;
        if (!fs::is_directory(it->path(), inner)) continue;
        const fs::path manifest = it->path() / MANIFEST_NAME;
        auto written = fs::last_write_time(manifest, inner);
        if (inner) written = fs::last_write_time(it->path(), inner);
        entries.emplace_back(written, it->path());
    }
    if (ec || entries.size() <= ENTRY_LIMIT) return;

    std::sort(entries.begin(), entries.end(),
              [](const auto& left, const auto& right) { return left.first < right.first; });

    const std::size_t target = ENTRY_LIMIT - ENTRY_LIMIT / 4;
    for (std::size_t index = 0; index < entries.size() - target; ++index) {
        std::error_code remove_ec;
        fs::remove_all(entries[index].second, remove_ec);
    }
}

}

std::string to_string(const Key& key) {
    std::string text = normalised_path(key.root_source);
    text += '\n';
    text += key.flags;
    text += '\n';
    text += key.build_stamp;
    return text;
}

std::string hash_text(const std::string& text) {
    uint64_t hash = FNV_OFFSET;
    fnv_feed(hash, text.data(), text.size());
    return to_hex(hash);
}

std::string hash_file(const fs::path& path, bool& ok) {
    ok = false;
    std::ifstream stream(path, std::ios::binary);
    if (!stream.is_open())
        return std::string();

    uint64_t hash = FNV_OFFSET;
    char buffer[65536];
    std::size_t total = 0;
    while (stream) {
        stream.read(buffer, sizeof(buffer));
        const std::streamsize got = stream.gcount();
        if (got <= 0) break;
        fnv_feed(hash, buffer, static_cast<std::size_t>(got));
        total += static_cast<std::size_t>(got);
    }
    if (stream.bad())
        return std::string();

    fnv_feed(hash, &total, sizeof(total));
    ok = true;
    return to_hex(hash);
}

std::string build_stamp() {
    fs::path exe = utils::executable_path();
    if (exe.empty())
        return "unknown";

    std::error_code ec;
    const auto size = fs::file_size(exe, ec);
    if (ec) return "unknown";
    const auto written = fs::last_write_time(exe, ec);
    if (ec) return "unknown";

    std::string stamp = std::to_string(static_cast<unsigned long long>(size));
    stamp += '/';
    stamp += std::to_string(static_cast<long long>(written.time_since_epoch().count()));
    return stamp;
}

Cache::Cache(fs::path directory) : dir(std::move(directory)) {}

fs::path Cache::default_directory() {
    if (const char* env = std::getenv("CABBAGELANG_CACHE_DIR"))
        if (*env) return fs::path(utils::from_utf8(env));

    std::error_code ec;
    fs::path cwd = fs::current_path(ec);
    if (ec) return fs::path(".__cbg_cache");
    return cwd / ".__cbg_cache";
}

fs::path Cache::entry_of(const Key& key) const {
    return dir / hash_text(to_string(key));
}

bool Cache::lookup(const Key& key, fs::path& object) const {
    const fs::path entry = entry_of(key);
    const fs::path manifest = entry / MANIFEST_NAME;

    std::error_code ec;
    if (!fs::exists(manifest, ec)) return false;

    std::ifstream stream(manifest, std::ios::binary);
    if (!stream.is_open()) return false;

    const std::string expected_key = hash_text(to_string(key));
    bool matched_key = false;
    std::vector<std::pair<std::string, std::string>> inputs;

    std::string line;
    bool first = true;
    while (std::getline(stream, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (first) {
            first = false;
            if (line != std::string(MANIFEST_MAGIC) + " " + std::to_string(MANIFEST_VERSION))
                return false;
            continue;
        }
        if (line.empty()) continue;

        if (line.compare(0, 4, "key ") == 0) {
            matched_key = read_line_value(line, "key ") == expected_key;
            if (!matched_key) return false;
            continue;
        }
        if (line.compare(0, 6, "input ") == 0) {
            const std::string rest = line.substr(6);
            const std::size_t space = rest.find(' ');
            if (space == std::string::npos) return false;
            inputs.emplace_back(rest.substr(0, space), rest.substr(space + 1));
            continue;
        }
    }

    if (!matched_key || inputs.empty()) return false;

    for (const auto& [recorded, path] : inputs) {
        std::error_code exists_ec;
        if (!fs::exists(utils::from_utf8(path), exists_ec)) return false;
        bool ok = false;
        if (hash_file(utils::from_utf8(path), ok) != recorded) return false;
        if (!ok) return false;
    }

    const fs::path stored = entry / OBJECT_NAME;
    if (!fs::exists(stored, ec)) return false;
    object = stored;
    return true;
}

void Cache::commit(const Key& key,
                   const fs::path& object,
                   const std::vector<fs::path>& inputs) const {
    std::error_code ec;
    const fs::path entry = entry_of(key);
    fs::create_directories(entry, ec);
    if (ec) return;

    const fs::path stored = entry / OBJECT_NAME;
    const fs::path staged = temporary_next_to(stored);
    fs::copy_file(object, staged, fs::copy_options::overwrite_existing, ec);
    if (ec) return;
    if (!rename_over(staged, stored)) return;

    std::string text = std::string(MANIFEST_MAGIC) + " " + std::to_string(MANIFEST_VERSION) + "\n";
    text += "key " + hash_text(to_string(key)) + "\n";
    text += "build " + key.build_stamp + "\n";
    text += "flags " + key.flags + "\n";
    for (const fs::path& input : inputs) {
        bool ok = false;
        const std::string digest = hash_file(input, ok);
        if (!ok) continue;
        text += "input " + digest + " " + normalised_path(input) + "\n";
    }

    const fs::path manifest = entry / MANIFEST_NAME;
    const fs::path manifest_staged = temporary_next_to(manifest);
    {
        std::ofstream stream(manifest_staged, std::ios::binary);
        if (!stream.is_open()) return;
        stream << text;
        stream.flush();
        if (!stream.good()) {
            stream.close();
            fs::remove(manifest_staged, ec);
            return;
        }
    }
    rename_over(manifest_staged, manifest);
    prune_if_full(dir);
}

}
