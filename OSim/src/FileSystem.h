#pragma once

#include "Types.h"

#include <string>
#include <vector>

namespace osim {

// ============================================================
// [L7] 第 7 层：文件系统 / 外存块 / 文件读写
// ============================================================

struct FileView {
    std::string name;
    int sizeBytes = 0;
    int firstBlock = -1;
    std::vector<int> blocks;
};

struct DiskBlockView {
    int index = -1;
    bool used = false;
    int next = -1;
    std::string owner;
};

struct FileSystemSnapshot {
    bool initialized = false;
    int blockCount = 0;
    int blockSize = 0;
    int freeBlocks = 0;
    std::vector<FileView> files;
    std::vector<DiskBlockView> blocks;
};

class FileManager {
public:
    static constexpr int kDefaultBlockCount = 32;
    static constexpr int kDefaultBlockSize = 1024;

    bool initialize(int blockCount = kDefaultBlockCount,
                    int blockSize = kDefaultBlockSize);
    bool isInitialized() const { return initialized_; }

    bool createFile(const std::string& name, int sizeBytes);
    bool appendFile(const std::string& name, int bytes);
    bool deleteFile(const std::string& name);
    bool readFile(const std::string& name, std::string* outContent) const;
    bool containsFile(const std::string& name) const;

    FileSystemSnapshot snapshot() const;

private:
    struct Block {
        bool used = false;
        int next = -1;
        std::string owner;
    };

    struct FileControlBlock {
        std::string name;
        std::string content;
        int firstBlock = -1;
        std::vector<int> blocks;
    };

    int findFile(const std::string& name) const;
    int countFreeBlocks() const;
    std::vector<int> allocateBlocks(int count);
    void linkBlocks(const std::vector<int>& blocks);
    void freeBlocks(const std::vector<int>& blocks);
    std::string makeContent(const std::string& name, int sizeBytes) const;
    std::string appendPattern(int bytes) const;

    bool initialized_ = false;
    int blockCount_ = 0;
    int blockSize_ = 0;
    std::vector<Block> blocks_;
    std::vector<FileControlBlock> files_;
};

} // namespace osim
