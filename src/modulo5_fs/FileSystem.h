#pragma once
// =============================================================================
//  MÓDULO 5 (compartido) - FileSystem.h
//  Sistema de archivos simulado dentro de UN archivo binario (disco virtual):
//
//   +------------+-------------------+-----------------------+-----------------+
//   | SuperBlock | Directorio (16    | FAT: int32 por bloque | Bloques de datos|
//   |            | entradas)         | (tabla de asignación) | (256 B c/u)     |
//   +------------+-------------------+-----------------------+-----------------+
//
//  Asignación ENCADENADA mediante tabla FAT: fat[b] = siguiente bloque del
//  archivo, FAT_EOF = último bloque, FAT_FREE = bloque libre.
// =============================================================================
#include <cstdint>
#include <fstream>
#include <mutex>
#include <string>
#include <vector>

constexpr int FS_BLOCK_SIZE = 256;
constexpr int FS_NUM_BLOCKS = 4096;  // 1 MiB de datos
constexpr int FS_MAX_FILES = 16;
constexpr int FS_NAME_LEN = 32;
constexpr int32_t FAT_FREE = -2;
constexpr int32_t FAT_EOF = -1;

#pragma pack(push, 1)
struct SuperBlock {
    char magic[8];
    int32_t blockSize;
    int32_t numBlocks;
    int32_t maxFiles;
    int32_t freeBlocks;
    int64_t formattedAt;
};

struct DirEntry {
    char name[FS_NAME_LEN];
    int32_t used;
    int32_t firstBlock;
    int32_t lastBlock;
    int32_t size;        // bytes
    int32_t blockCount;
    int64_t created;
    int64_t modified;
};
#pragma pack(pop)

class FileSystem {
public:
    static FileSystem& instance();

    bool mount(const std::string& path);
    void format();

    bool createFile(const std::string& name);
    bool removeFile(const std::string& name);
    bool exists(const std::string& name);
    bool append(const std::string& name, const std::string& data);  // bloquea m_
    std::string read(const std::string& name);

    std::vector<DirEntry> listDirectory();
    std::vector<int> blockChain(const std::string& name);

    void printDirectory();
    void printFAT(int maxBlocks);
    void printChain(const std::string& name);
    void printStats();
    std::string path() const { return path_; }

private:
    FileSystem() = default;
    int findEntry(const std::string& name) const;
    int allocateBlock();
    bool flushMetadata();
    bool appendUnlocked(const std::string& name, const std::string& data);
    std::string readUnlocked(const std::string& name);
    void initializeEmpty();
    long long dataOffset() const;

    std::mutex m_;
    std::fstream disk_;
    std::string path_;
    bool mounted_ = false;
    SuperBlock sb_{};
    DirEntry dir_[FS_MAX_FILES]{};
    std::vector<int32_t> fat_;
};
