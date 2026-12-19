#pragma once
#include <cstdint>
#include <fstream>
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <string>

/// @brief GLB（3Dモデル）の先頭に入っている、材質などの説明（JSON）だけを読む。
/// @note 読めないときは std::runtime_error を投げる。
inline nlohmann::json ReadGlbMetadata(const char* path)
{
    constexpr uint32_t kGlbMagic = 0x46546c67;  // "glTF"
    constexpr uint32_t kJsonChunk = 0x4e4f534a; // "JSON"
    constexpr uint32_t kGlbVersion = 2;
    constexpr uint32_t kMaxJsonBytes = 8 * 1024 * 1024;

    struct Header {
        uint32_t magic, version, fileBytes, jsonBytes, chunkType;
    } header{};

    std::ifstream stream(path, std::ios::binary);
    if (!stream.read(reinterpret_cast<char*>(&header), sizeof(header)) || header.magic != kGlbMagic || header.version != kGlbVersion ||
        header.chunkType != kJsonChunk || header.jsonBytes > kMaxJsonBytes) {
        throw std::runtime_error(std::string("GLB の説明を読めない形です: ") + path);
    }
    std::string text(header.jsonBytes, '\0');
    if (!stream.read(text.data(), static_cast<std::streamsize>(text.size()))) {
        throw std::runtime_error(std::string("GLB の説明が途中で切れています: ") + path);
    }
    return nlohmann::json::parse(text);
}
