#ifndef MR_UTILS_H
#define MR_UTILS_H

#include <string>
#include <vector>
#include <cstdint>

struct Chunk {
    size_t start; // inclusive
    size_t end;   // exclusive
};

std::vector<Chunk> split_file_into_chunks(const std::string &filename, size_t m);
std::string read_chunk(const std::string &filename, size_t start, size_t end);

#endif // MR_UTILS_H