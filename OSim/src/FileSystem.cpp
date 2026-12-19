#include "FileSystem.h"

#include <algorithm>
#include <utility>

namespace osim {

bool FileManager::initialize(int blockCount, int blockSize) {
    if (blockCount <= 0 || blockSize <= 0) return false;

    initialized_ = true;
    blockCount_ = blockCount;
    blockSize_ = blockSize;
    blocks_.assign(static_cast<std::size_t>(blockCount), Block{});
    files_.clear();
    return true;
}

bool FileManager::createFile(const std::string& name, int sizeBytes) {
    if (!initialized_ || name.empty() || sizeBytes <= 0) return false;
    if (containsFile(name)) return false;

    const int blocksNeeded = (sizeBytes + blockSize_ - 1) / blockSize_;
    if (countFreeBlocks() < blocksNeeded) return false;

    const std::vector<int> blocks = allocateBlocks(blocksNeeded);
    if (static_cast<int>(blocks.size()) != blocksNeeded) return false;

    for (int block : blocks) {
        blocks_[block].owner = name;
    }
    linkBlocks(blocks);

    FileControlBlock file;
    file.name = name;
    file.content = makeContent(name, sizeBytes);
    file.firstBlock = blocks.front();
    file.blocks = blocks;
    files_.push_back(std::move(file));
    return true;
}

bool FileManager::appendFile(const std::string& name, int bytes) {
    if (!initialized_ || bytes <= 0) return false;

    const int index = findFile(name);
    if (index < 0) return false;

    FileControlBlock& file = files_[index];
    const int oldSize = static_cast<int>(file.content.size());
    const int newSize = oldSize + bytes;
    const int totalBlocks = (newSize + blockSize_ - 1) / blockSize_;
    const int additional = totalBlocks - static_cast<int>(file.blocks.size());
    if (additional > 0 && countFreeBlocks() < additional) return false;

    if (additional > 0) {
        const std::vector<int> newBlocks = allocateBlocks(additional);
        if (static_cast<int>(newBlocks.size()) != additional) return false;
        for (int block : newBlocks) {
            blocks_[block].owner = name;
            file.blocks.push_back(block);
        }
        linkBlocks(file.blocks);
    }

    file.content += appendPattern(bytes);
    return true;
}

bool FileManager::deleteFile(const std::string& name) {
    const int index = findFile(name);
    if (index < 0) return false;

    freeBlocks(files_[index].blocks);
    files_.erase(files_.begin() + index);
    return true;
}

bool FileManager::readFile(const std::string& name, std::string* outContent) const {
    const int index = findFile(name);
    if (index < 0) return false;
    if (outContent) *outContent = files_[index].content;
    return true;
}

bool FileManager::containsFile(const std::string& name) const {
    return findFile(name) >= 0;
}

FileSystemSnapshot FileManager::snapshot() const {
    FileSystemSnapshot view;
    view.initialized = initialized_;
    view.blockCount = blockCount_;
    view.blockSize = blockSize_;
    view.freeBlocks = countFreeBlocks();

    for (const FileControlBlock& file : files_) {
        FileView item;
        item.name = file.name;
        item.sizeBytes = static_cast<int>(file.content.size());
        item.firstBlock = file.firstBlock;
        item.blocks = file.blocks;
        view.files.push_back(std::move(item));
    }

    for (int index = 0; index < blockCount_; ++index) {
        const Block& block = blocks_[index];
        DiskBlockView item;
        item.index = index;
        item.used = block.used;
        item.next = block.next;
        item.owner = block.owner;
        view.blocks.push_back(std::move(item));
    }
    return view;
}

int FileManager::findFile(const std::string& name) const {
    for (int index = 0; index < static_cast<int>(files_.size()); ++index) {
        if (files_[index].name == name) return index;
    }
    return -1;
}

int FileManager::countFreeBlocks() const {
    int freeCount = 0;
    for (const Block& block : blocks_) {
        if (!block.used) ++freeCount;
    }
    return freeCount;
}

std::vector<int> FileManager::allocateBlocks(int count) {
    std::vector<int> allocated;
    if (count <= 0) return allocated;

    for (int index = 0; index < blockCount_ && static_cast<int>(allocated.size()) < count;
         ++index) {
        if (blocks_[index].used) continue;
        blocks_[index].used = true;
        blocks_[index].next = -1;
        allocated.push_back(index);
    }
    return allocated;
}

void FileManager::linkBlocks(const std::vector<int>& blocks) {
    for (std::size_t index = 0; index < blocks.size(); ++index) {
        blocks_[blocks[index]].next =
            index + 1 < blocks.size() ? blocks[index + 1] : -1;
    }
}

void FileManager::freeBlocks(const std::vector<int>& blocks) {
    for (int index : blocks) {
        if (index < 0 || index >= static_cast<int>(blocks_.size())) continue;
        blocks_[index].used = false;
        blocks_[index].next = -1;
        blocks_[index].owner.clear();
    }
}

std::string FileManager::makeContent(const std::string& name, int sizeBytes) const {
    std::string content = "File: " + name + "\n";
    if (static_cast<int>(content.size()) > sizeBytes) {
        content.resize(static_cast<std::size_t>(sizeBytes));
        return content;
    }
    content += appendPattern(sizeBytes - static_cast<int>(content.size()));
    return content;
}

std::string FileManager::appendPattern(int bytes) const {
    const std::string pattern = "0123456789abcdefghijklmnopqrstuvwxyz";
    std::string data;
    data.reserve(static_cast<std::size_t>(bytes));
    for (int index = 0; index < bytes; ++index) {
        data.push_back(pattern[static_cast<std::size_t>(index) % pattern.size()]);
    }
    return data;
}

} // namespace osim
