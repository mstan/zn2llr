#ifdef NDEBUG
#undef NDEBUG
#endif
#include "zn2/nvram.h"
#include <array>
#include <cassert>
#include <filesystem>
#include <fstream>
#include <iostream>

int main(int argc, char **argv) {
    assert(argc == 2);
    /* Test-owned path supplied by CTest, never a player's save directory. */
    const auto root = std::filesystem::u8path(argv[1]);
    assert(!std::filesystem::exists(root));
    std::filesystem::create_directory(root);
    const auto path = (root / "eeprom.nv").u8string();
    std::array<uint8_t, 2048> original{}, loaded;
    loaded.fill(0xff);
    assert(zn2_nvram_load(path.c_str(), loaded.data(), loaded.size()));
    assert(loaded[0] == 0xff && loaded[2047] == 0xff);
    original[0] = 0x31; original[1024] = 0xa9; original[2047] = 0x7f;
    assert(zn2_nvram_save(path.c_str(), original.data(), original.size()));
    assert(zn2_nvram_load(path.c_str(), loaded.data(), loaded.size()) && loaded == original);
    /* Invalid input is rejected before publication; prior native save survives. */
    assert(!zn2_nvram_save(path.c_str(), nullptr, original.size()));
    loaded.fill(0xff);
    assert(zn2_nvram_load(path.c_str(), loaded.data(), loaded.size()) && loaded == original);
    { std::ofstream truncated(root / "bad.nv", std::ios::binary); truncated << "bad"; }
    const auto bad = (root / "bad.nv").u8string();
    loaded.fill(0x55);
    assert(!zn2_nvram_load(bad.c_str(), loaded.data(), loaded.size()));
    for (auto byte : loaded) assert(byte == 0x55);
    const auto missing = (root / "missing" / "eeprom.nv").u8string();
    assert(!zn2_nvram_save(missing.c_str(), original.data(), original.size()));
    assert(std::filesystem::remove(root / "eeprom.nv"));
    assert(std::filesystem::remove(root / "bad.nv"));
    assert(std::filesystem::remove(root));
    std::cout << "Native EEPROM file round trip, invalid-file refusal and atomic publication passed\n";
}
