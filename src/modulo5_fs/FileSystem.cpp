#include "FileSystem.h"

#include <algorithm>
#include <cstring>
#include <ctime>
#include <iomanip>
#include <iostream>

#include "../common/Console.h"

FileSystem& FileSystem::instance() {
    static FileSystem fs;
    return fs;
}

long long FileSystem::dataOffset() const {
    return static_cast<long long>(sizeof(SuperBlock)) +
           static_cast<long long>(sizeof(DirEntry)) * FS_MAX_FILES +
           static_cast<long long>(sizeof(int32_t)) * FS_NUM_BLOCKS;
}

bool FileSystem::mount(const std::string& path) {
    std::lock_guard<std::mutex> lk(m_);
    path_ = path;
    disk_.close();
    disk_.open(path_, std::ios::in | std::ios::out | std::ios::binary);
    if (!disk_.is_open()) {
        // Crear archivo nuevo y formatear
        std::ofstream create(path_, std::ios::binary | std::ios::trunc);
        if (!create.is_open()) return false;
        create.close();
        disk_.open(path_, std::ios::in | std::ios::out | std::ios::binary);
        if (!disk_.is_open()) return false;
        mounted_ = true;
        // Formatear sin volver a bloquear m_
        std::memset(&sb_, 0, sizeof(sb_));
        std::memcpy(sb_.magic, "MCPFS10", 8);
        sb_.blockSize = FS_BLOCK_SIZE;
        sb_.numBlocks = FS_NUM_BLOCKS;
        sb_.maxFiles = FS_MAX_FILES;
        sb_.freeBlocks = FS_NUM_BLOCKS;
        sb_.formattedAt = static_cast<int64_t>(std::time(nullptr));

        std::memset(dir_, 0, sizeof(dir_));
        fat_.assign(FS_NUM_BLOCKS, FAT_FREE);
        flushMetadata();

        // Reservar espacio de bloques de datos en disco
        std::vector<char> zero(FS_BLOCK_SIZE, 0);
        disk_.seekp(dataOffset(), std::ios::beg);
        for (int i = 0; i < FS_NUM_BLOCKS; ++i) {
            disk_.write(zero.data(), FS_BLOCK_SIZE);
        }
        disk_.flush();
        return true;
    }

    // Leer metadatos existentes
    disk_.seekg(0, std::ios::beg);
    disk_.read(reinterpret_cast<char*>(&sb_), sizeof(sb_));
    if (!disk_.good() || std::memcmp(sb_.magic, "MCPFS10", 7) != 0 || sb_.numBlocks != FS_NUM_BLOCKS) {
        disk_.clear();
        mounted_ = true;
        std::memset(&sb_, 0, sizeof(sb_));
        std::memcpy(sb_.magic, "MCPFS10", 8);
        sb_.blockSize = FS_BLOCK_SIZE;
        sb_.numBlocks = FS_NUM_BLOCKS;
        sb_.maxFiles = FS_MAX_FILES;
        sb_.freeBlocks = FS_NUM_BLOCKS;
        sb_.formattedAt = static_cast<int64_t>(std::time(nullptr));
        std::memset(dir_, 0, sizeof(dir_));
        fat_.assign(FS_NUM_BLOCKS, FAT_FREE);
        flushMetadata();
        std::vector<char> zero(FS_BLOCK_SIZE, 0);
        disk_.seekp(dataOffset(), std::ios::beg);
        for (int i = 0; i < FS_NUM_BLOCKS; ++i) disk_.write(zero.data(), FS_BLOCK_SIZE);
        disk_.flush();
        return true;
    }

    disk_.read(reinterpret_cast<char*>(dir_), sizeof(dir_));
    fat_.resize(FS_NUM_BLOCKS);
    disk_.read(reinterpret_cast<char*>(fat_.data()), static_cast<std::streamsize>(sizeof(int32_t) * FS_NUM_BLOCKS));
    mounted_ = true;
    return true;
}

void FileSystem::format() {
    std::lock_guard<std::mutex> lk(m_);
    if (!mounted_) return;
    std::memset(&sb_, 0, sizeof(sb_));
    std::memcpy(sb_.magic, "MCPFS10", 8);
    sb_.blockSize = FS_BLOCK_SIZE;
    sb_.numBlocks = FS_NUM_BLOCKS;
    sb_.maxFiles = FS_MAX_FILES;
    sb_.freeBlocks = FS_NUM_BLOCKS;
    sb_.formattedAt = static_cast<int64_t>(std::time(nullptr));

    std::memset(dir_, 0, sizeof(dir_));
    fat_.assign(FS_NUM_BLOCKS, FAT_FREE);
    flushMetadata();

    std::vector<char> zero(FS_BLOCK_SIZE, 0);
    disk_.seekp(dataOffset(), std::ios::beg);
    for (int i = 0; i < FS_NUM_BLOCKS; ++i) {
        disk_.write(zero.data(), FS_BLOCK_SIZE);
    }
    disk_.flush();
}

void FileSystem::flushMetadata() {
    disk_.clear();
    disk_.seekp(0, std::ios::beg);
    disk_.write(reinterpret_cast<const char*>(&sb_), sizeof(sb_));
    disk_.write(reinterpret_cast<const char*>(dir_), sizeof(dir_));
    disk_.write(reinterpret_cast<const char*>(fat_.data()),
                static_cast<std::streamsize>(sizeof(int32_t) * FS_NUM_BLOCKS));
    disk_.flush();
}

int FileSystem::findEntry(const std::string& name) const {
    for (int i = 0; i < FS_MAX_FILES; ++i) {
        if (dir_[i].used && std::strncmp(dir_[i].name, name.c_str(), FS_NAME_LEN) == 0) {
            return i;
        }
    }
    return -1;
}

int FileSystem::allocateBlock() {
    for (int i = 0; i < FS_NUM_BLOCKS; ++i) {
        if (fat_[i] == FAT_FREE) {
            fat_[i] = FAT_EOF;
            sb_.freeBlocks--;
            return i;
        }
    }
    return -1;
}

bool FileSystem::createFile(const std::string& name) {
    std::lock_guard<std::mutex> lk(m_);
    if (!mounted_ || name.empty() || name.size() >= FS_NAME_LEN) return false;
    if (findEntry(name) >= 0) return true;

    for (int i = 0; i < FS_MAX_FILES; ++i) {
        if (!dir_[i].used) {
            std::memset(&dir_[i], 0, sizeof(DirEntry));
            std::strncpy(dir_[i].name, name.c_str(), FS_NAME_LEN - 1);
            dir_[i].used = 1;
            dir_[i].firstBlock = -1;
            dir_[i].lastBlock = -1;
            dir_[i].size = 0;
            dir_[i].blockCount = 0;
            dir_[i].created = static_cast<int64_t>(std::time(nullptr));
            dir_[i].modified = dir_[i].created;
            flushMetadata();
            return true;
        }
    }
    return false;
}

bool FileSystem::removeFile(const std::string& name) {
    std::lock_guard<std::mutex> lk(m_);
    if (!mounted_) return false;
    int idx = findEntry(name);
    if (idx < 0) return false;

    int32_t b = dir_[idx].firstBlock;
    while (b >= 0 && b < FS_NUM_BLOCKS) {
        int32_t next = fat_[b];
        fat_[b] = FAT_FREE;
        sb_.freeBlocks++;
        if (next == FAT_EOF) break;
        b = next;
    }
    std::memset(&dir_[idx], 0, sizeof(DirEntry));
    flushMetadata();
    return true;
}

bool FileSystem::exists(const std::string& name) {
    std::lock_guard<std::mutex> lk(m_);
    return findEntry(name) >= 0;
}

bool FileSystem::append(const std::string& name, const std::string& data) {
    std::lock_guard<std::mutex> lk(m_);
    if (!mounted_ || data.empty()) return mounted_;

    int idx = findEntry(name);
    if (idx < 0) {
        // Crear automáticamente si hay espacio en el directorio
        for (int i = 0; i < FS_MAX_FILES; ++i) {
            if (!dir_[i].used) {
                std::memset(&dir_[i], 0, sizeof(DirEntry));
                std::strncpy(dir_[i].name, name.c_str(), FS_NAME_LEN - 1);
                dir_[i].used = 1;
                dir_[i].firstBlock = -1;
                dir_[i].lastBlock = -1;
                dir_[i].created = static_cast<int64_t>(std::time(nullptr));
                idx = i;
                break;
            }
        }
        if (idx < 0) return false;
    }

    size_t offset = 0;
    while (offset < data.size()) {
        int32_t curBlock = dir_[idx].lastBlock;
        int usedInLast = (dir_[idx].size == 0) ? 0 : ((dir_[idx].size - 1) % FS_BLOCK_SIZE + 1);
        if (curBlock < 0 || usedInLast >= FS_BLOCK_SIZE) {
            int nb = allocateBlock();
            if (nb < 0) {
                flushMetadata();
                return false;  // Disco lleno
            }
            if (dir_[idx].firstBlock < 0) {
                dir_[idx].firstBlock = nb;
            } else {
                fat_[dir_[idx].lastBlock] = nb;
            }
            dir_[idx].lastBlock = nb;
            dir_[idx].blockCount++;
            curBlock = nb;
            usedInLast = 0;
        }

        int space = FS_BLOCK_SIZE - usedInLast;
        int chunk = static_cast<int>(std::min<size_t>(space, data.size() - offset));

        disk_.clear();
        long long pos = dataOffset() + static_cast<long long>(curBlock) * FS_BLOCK_SIZE + usedInLast;
        disk_.seekp(pos, std::ios::beg);
        disk_.write(data.data() + offset, chunk);

        dir_[idx].size += chunk;
        offset += chunk;
    }

    dir_[idx].modified = static_cast<int64_t>(std::time(nullptr));
    flushMetadata();
    return true;
}

std::string FileSystem::read(const std::string& name) {
    std::lock_guard<std::mutex> lk(m_);
    if (!mounted_) return "";
    int idx = findEntry(name);
    if (idx < 0 || dir_[idx].size == 0) return "";

    std::string out;
    out.reserve(dir_[idx].size);
    int32_t b = dir_[idx].firstBlock;
    int remaining = dir_[idx].size;

    std::vector<char> buf(FS_BLOCK_SIZE);
    while (b >= 0 && b < FS_NUM_BLOCKS && remaining > 0) {
        int toRead = std::min(FS_BLOCK_SIZE, remaining);
        disk_.clear();
        long long pos = dataOffset() + static_cast<long long>(b) * FS_BLOCK_SIZE;
        disk_.seekg(pos, std::ios::beg);
        disk_.read(buf.data(), toRead);
        out.append(buf.data(), toRead);
        remaining -= toRead;
        b = fat_[b];
        if (b == FAT_EOF) break;
    }
    return out;
}

std::vector<DirEntry> FileSystem::listDirectory() {
    std::lock_guard<std::mutex> lk(m_);
    std::vector<DirEntry> res;
    for (int i = 0; i < FS_MAX_FILES; ++i) {
        if (dir_[i].used) res.push_back(dir_[i]);
    }
    return res;
}

std::vector<int> FileSystem::blockChain(const std::string& name) {
    std::lock_guard<std::mutex> lk(m_);
    std::vector<int> chain;
    int idx = findEntry(name);
    if (idx < 0) return chain;
    int32_t b = dir_[idx].firstBlock;
    while (b >= 0 && b < FS_NUM_BLOCKS) {
        chain.push_back(b);
        b = fat_[b];
        if (b == FAT_EOF) break;
    }
    return chain;
}

void FileSystem::printDirectory() {
    auto entries = listDirectory();
    std::lock_guard<std::mutex> lk(Console::mutex());
    std::cout << Color::BOLD << std::left << std::setw(24) << "Archivo" << std::setw(10) << "Tam(B)"
              << std::setw(10) << "Bloques" << std::setw(12) << "1er Bloque" << "Ult. Bloque" << Color::RESET
              << "\n";
    std::cout << std::string(66, '-') << "\n";
    for (const auto& e : entries) {
        std::cout << std::left << std::setw(24) << e.name << std::setw(10) << e.size << std::setw(10)
                  << e.blockCount << std::setw(12) << e.firstBlock << e.lastBlock << "\n";
    }
    if (entries.empty()) std::cout << Color::GRAY << "(Directorio vacio)\n" << Color::RESET;
    std::cout << std::flush;
}

void FileSystem::printFAT(int maxBlocks) {
    std::lock_guard<std::mutex> lk(m_);
    std::lock_guard<std::mutex> clk(Console::mutex());
    int n = std::min(maxBlocks, FS_NUM_BLOCKS);
    std::cout << Color::CYAN << "Tabla de Asignacion (FAT) - Primeros " << n << " bloques:\n" << Color::RESET;
    for (int i = 0; i < n; ++i) {
        std::cout << "[" << std::setw(3) << i << ":";
        if (fat_[i] == FAT_FREE) std::cout << Color::GRAY << "FREE" << Color::RESET;
        else if (fat_[i] == FAT_EOF) std::cout << Color::GREEN << " EOF" << Color::RESET;
        else std::cout << Color::YELLOW << std::setw(4) << fat_[i] << Color::RESET;
        std::cout << "] ";
        if ((i + 1) % 8 == 0) std::cout << "\n";
    }
    std::cout << std::endl;
}

void FileSystem::printChain(const std::string& name) {
    auto chain = blockChain(name);
    std::lock_guard<std::mutex> lk(Console::mutex());
    if (chain.empty()) {
        std::cout << Color::GRAY << "El archivo '" << name << "' no tiene bloques asignados o no existe."
                  << Color::RESET << std::endl;
        return;
    }
    std::cout << Color::CYAN << "Cadena de bloques de '" << name << "': " << Color::RESET;
    for (size_t i = 0; i < chain.size(); ++i) {
        std::cout << chain[i] << (i + 1 < chain.size() ? " -> " : " -> EOF\n");
    }
    std::cout << std::flush;
}

void FileSystem::printStats() {
    std::lock_guard<std::mutex> lk(m_);
    std::lock_guard<std::mutex> clk(Console::mutex());
    int used = sb_.numBlocks - sb_.freeBlocks;
    std::cout << "Disco virtual : " << path_ << "\n"
              << "Bloque        : " << sb_.blockSize << " bytes\n"
              << "Total bloques : " << sb_.numBlocks << " (" << (sb_.numBlocks * sb_.blockSize / 1024) << " KiB)\n"
              << "Usados/Libres : " << used << " / " << sb_.freeBlocks << "\n";
}
