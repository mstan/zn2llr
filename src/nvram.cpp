#include "zn2/nvram.h"
#include "atomic_file_write.h"
#include <algorithm>
#include <cstdio>
#include <fstream>
#include <vector>

extern "C" int zn2_nvram_load(const char *path, uint8_t *bytes, size_t size) {
    if (!path || !*path || !bytes || !size) return 0;
    try {
        const auto file = std::filesystem::u8path(path);
        std::error_code ec;
        const bool exists = std::filesystem::exists(file, ec);
        if (ec) return 0;
        if (!exists) return 1;
        std::ifstream in(file, std::ios::binary | std::ios::ate);
        if (!in || in.tellg() != static_cast<std::streamoff>(size)) return 0;
        std::vector<uint8_t> candidate(size);
        in.seekg(0);
        if (!in.read(reinterpret_cast<char *>(candidate.data()), size)) return 0;
        std::copy(candidate.begin(), candidate.end(), bytes);
        return 1;
    } catch (const std::exception &e) {
        std::fprintf(stderr, "[board] EEPROM load failed: %s\n", e.what());
        return 0;
    }
}
extern "C" int zn2_nvram_save(const char *path, const uint8_t *bytes, size_t size) {
    if (!path || !*path || !bytes || !size) return 0;
    try {
        std::string error;
        if (psx::atomic_write_file(std::filesystem::u8path(path),
                std::string_view(reinterpret_cast<const char *>(bytes), size), &error)) return 1;
        std::fprintf(stderr, "[board] EEPROM save failed: %s\n", error.c_str());
    } catch (const std::exception &e) {
        std::fprintf(stderr, "[board] EEPROM save failed: %s\n", e.what());
    }
    return 0;
}
