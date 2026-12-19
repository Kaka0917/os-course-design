#pragma once

#include <cstdint>
#include <string>

namespace osim {

// 估算 UTF-8 字符串在控制台里占多少列。
// 中文/全角字符算 2 列，ASCII 算 1 列，避免进程表、trace 表错位。
inline int getDisplayWidth(const std::string& text) {
    int displayWidth = 0;
    std::size_t index = 0;

    while (index < text.size()) {
        unsigned char byte = static_cast<unsigned char>(text[index]);
        std::uint32_t codePoint = 0;
        int byteLength = 1;

        if (byte < 0x80) {
            codePoint = byte;
            byteLength = 1;
        } else if ((byte & 0xE0) == 0xC0) {
            codePoint = byte & 0x1Fu;
            byteLength = 2;
        } else if ((byte & 0xF0) == 0xE0) {
            codePoint = byte & 0x0Fu;
            byteLength = 3;
        } else if ((byte & 0xF8) == 0xF0) {
            codePoint = byte & 0x07u;
            byteLength = 4;
        } else {
            codePoint = '?';
            byteLength = 1;
        }

        for (int offset = 1; offset < byteLength && index + offset < text.size(); ++offset) {
            codePoint = (codePoint << 6) |
                        (static_cast<unsigned char>(text[index + offset]) & 0x3Fu);
        }

        bool isWide =
            (codePoint >= 0x1100 && codePoint <= 0x115F) ||
            (codePoint >= 0x2E80 && codePoint <= 0xA4CF) ||
            (codePoint >= 0xAC00 && codePoint <= 0xD7A3) ||
            (codePoint >= 0xF900 && codePoint <= 0xFAFF) ||
            (codePoint >= 0xFE30 && codePoint <= 0xFE4F) ||
            (codePoint >= 0xFF00 && codePoint <= 0xFF60) ||
            (codePoint >= 0xFFE0 && codePoint <= 0xFFE6);

        displayWidth += isWide ? 2 : 1;
        index += static_cast<std::size_t>(byteLength);
    }

    return displayWidth;
}

inline std::string padToDisplayWidth(const std::string& text, int targetWidth) {
    int currentWidth = getDisplayWidth(text);
    if (currentWidth >= targetWidth) return text;
    return text + std::string(static_cast<std::size_t>(targetWidth - currentWidth), ' ');
}

} // namespace osim
