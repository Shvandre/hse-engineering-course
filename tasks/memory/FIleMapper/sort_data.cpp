#include <iostream>
#include <vector>
#include <queue>
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <fcntl.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/stat.h>

struct ChunkReader {
    int fd;
    size_t chunk_start;      // начало чанка в файле (в байтах)
    size_t chunk_end;        // конец чанка в файле (в байтах)
    size_t window_size;      // размер окна mmap (в байтах)

    int64_t* mapped_data;    // указатель на отображённые данные
    size_t mapped_offset;    // текущее смещение отображения в файле
    size_t mapped_size;      // текущий размер отображения

    size_t current_pos;      // текущая позиция чтения (в байтах от начала файла)
    size_t local_idx;        // индекс в mapped_data

    ChunkReader(int fd, size_t start, size_t end, size_t win_size)
        : fd(fd), chunk_start(start), chunk_end(end), window_size(win_size),
          mapped_data(nullptr), mapped_offset(0), mapped_size(0),
          current_pos(start), local_idx(0) {}

    bool has_more() const {
        return current_pos < chunk_end;
    }

    void ensure_mapped() {
        if (mapped_data == nullptr ||
            current_pos < mapped_offset ||
            current_pos >= mapped_offset + mapped_size) {

            // Unmap previous
            if (mapped_data != nullptr) {
                munmap(mapped_data, mapped_size);
            }

            // Calculate new mapping
            mapped_offset = current_pos;
            mapped_size = std::min(window_size, chunk_end - current_pos);

            mapped_data = static_cast<int64_t*>(
                mmap(nullptr, mapped_size, PROT_READ, MAP_SHARED, fd, mapped_offset)
            );

            if (mapped_data == MAP_FAILED) {
                perror("mmap in ChunkReader");
                exit(1);
            }

            local_idx = 0;
        }
    }

    int64_t peek() {
        ensure_mapped();
        return mapped_data[local_idx];
    }

    int64_t read() {
        ensure_mapped();
        int64_t val = mapped_data[local_idx];
        local_idx++;
        current_pos += sizeof(int64_t);
        return val;
    }

    void cleanup() {
        if (mapped_data != nullptr && mapped_data != MAP_FAILED) {
            munmap(mapped_data, mapped_size);
            mapped_data = nullptr;
        }
    }
};

struct HeapEntry {
    int64_t value;
    size_t chunk_idx;

    bool operator>(const HeapEntry& other) const {
        return value > other.value;
    }
};

void print_usage(const char* prog) {
    std::cerr << "Usage: " << prog << " <data_file> [memory_limit_mb]\n";
    std::cerr << "  data_file        - path to binary file with int64 numbers\n";
    std::cerr << "  memory_limit_mb  - optional memory limit in MB (default: file_size / 10)\n";
}

int main(int argc, char* argv[]) {
    if (argc < 2 || argc > 3) {
        print_usage(argv[0]);
        return 1;
    }

    const char* data_path = argv[1];

    // Open file
    int fd = open(data_path, O_RDWR);
    if (fd < 0) {
        perror("open");
        return 1;
    }

    // Get file size
    struct stat st;
    if (fstat(fd, &st) < 0) {
        perror("fstat");
        close(fd);
        return 1;
    }

    size_t file_size = st.st_size;
    size_t num_elements = file_size / sizeof(int64_t);

    std::cout << "File size: " << file_size / (1024 * 1024) << " MB ("
              << num_elements << " elements)\n";

    // Calculate memory limit
    size_t memory_limit;
    if (argc == 3) {
        memory_limit = std::stoull(argv[2]) * 1024 * 1024;
    } else {
        memory_limit = file_size / 10;
    }

    // Align to page size and int64_t
    size_t page_size = getpagesize();
    memory_limit = (memory_limit / page_size) * page_size;
    memory_limit = (memory_limit / sizeof(int64_t)) * sizeof(int64_t);

    std::cout << "Memory limit: " << memory_limit / (1024 * 1024) << " MB\n";

    // Calculate chunks
    size_t chunk_size = memory_limit;
    size_t num_chunks = (file_size + chunk_size - 1) / chunk_size;

    std::cout << "Number of chunks: " << num_chunks << "\n";

    // ==================== PHASE 1: Sort each chunk ====================
    std::cout << "\n=== Phase 1: Sorting chunks ===\n";

    for (size_t i = 0; i < num_chunks; ++i) {
        size_t offset = i * chunk_size;
        size_t size = std::min(chunk_size, file_size - offset);

        // Align size to int64_t
        size = (size / sizeof(int64_t)) * sizeof(int64_t);

        int64_t* data = static_cast<int64_t*>(
            mmap(nullptr, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, offset)
        );

        if (data == MAP_FAILED) {
            perror("mmap phase 1");
            close(fd);
            return 1;
        }

        size_t count = size / sizeof(int64_t);
        std::sort(data, data + count);

        // Sync to disk
        msync(data, size, MS_SYNC);
        munmap(data, size);

        std::cout << "Chunk " << (i + 1) << "/" << num_chunks << " sorted\n";
    }

    // ==================== PHASE 2: K-way merge ====================
    std::cout << "\n=== Phase 2: K-way merge ===\n";

    // Create temp file
    std::string temp_path = std::string(data_path) + ".tmp";
    int temp_fd = open(temp_path.c_str(), O_RDWR | O_CREAT | O_TRUNC, 0644);
    if (temp_fd < 0) {
        perror("open temp file");
        close(fd);
        return 1;
    }

    // Set temp file size
    if (ftruncate(temp_fd, file_size) < 0) {
        perror("ftruncate");
        close(fd);
        close(temp_fd);
        return 1;
    }

    // Calculate window size for each chunk reader
    // We need: num_chunks readers + 1 writer, all fit in memory_limit
    size_t window_per_chunk = memory_limit / (num_chunks + 1);
    window_per_chunk = (window_per_chunk / page_size) * page_size;
    window_per_chunk = std::max(window_per_chunk, page_size);

    std::cout << "Window per chunk: " << window_per_chunk / 1024 << " KB\n";

    // Initialize chunk readers
    std::vector<ChunkReader> readers;
    for (size_t i = 0; i < num_chunks; ++i) {
        size_t start = i * chunk_size;
        size_t end = std::min(start + chunk_size, file_size);
        readers.emplace_back(fd, start, end, window_per_chunk);
    }

    // Initialize min-heap
    std::priority_queue<HeapEntry, std::vector<HeapEntry>, std::greater<HeapEntry>> heap;

    for (size_t i = 0; i < readers.size(); ++i) {
        if (readers[i].has_more()) {
            heap.push({readers[i].peek(), i});
            readers[i].read(); // advance
        }
    }

    // Output mapping
    size_t write_window_size = window_per_chunk;
    size_t write_offset = 0;
    size_t write_local_idx = 0;
    size_t write_mapped_size = std::min(write_window_size, file_size);

    int64_t* write_data = static_cast<int64_t*>(
        mmap(nullptr, write_mapped_size, PROT_READ | PROT_WRITE, MAP_SHARED, temp_fd, 0)
    );

    if (write_data == MAP_FAILED) {
        perror("mmap write");
        close(fd);
        close(temp_fd);
        return 1;
    }

    size_t elements_written = 0;
    size_t last_progress = 0;

    while (!heap.empty()) {
        HeapEntry entry = heap.top();
        heap.pop();

        // Write to output
        write_data[write_local_idx++] = entry.value;
        elements_written++;

        // Check if need to remap write buffer
        if (write_local_idx * sizeof(int64_t) >= write_mapped_size) {
            msync(write_data, write_mapped_size, MS_SYNC);
            munmap(write_data, write_mapped_size);

            write_offset += write_mapped_size;
            write_mapped_size = std::min(write_window_size, file_size - write_offset);

            if (write_mapped_size > 0) {
                write_data = static_cast<int64_t*>(
                    mmap(nullptr, write_mapped_size, PROT_READ | PROT_WRITE, MAP_SHARED, temp_fd, write_offset)
                );

                if (write_data == MAP_FAILED) {
                    perror("mmap write remap");
                    close(fd);
                    close(temp_fd);
                    return 1;
                }
            }
            write_local_idx = 0;
        }

        // Add next element from the same chunk
        ChunkReader& reader = readers[entry.chunk_idx];
        if (reader.has_more()) {
            heap.push({reader.peek(), entry.chunk_idx});
            reader.read();
        }

        // Progress
        size_t progress = (elements_written * 100) / num_elements;
        if (progress != last_progress) {
            std::cout << "\rMerge progress: " << progress << "%" << std::flush;
            last_progress = progress;
        }
    }

    // Final sync
    if (write_local_idx > 0) {
        msync(write_data, write_local_idx * sizeof(int64_t), MS_SYNC);
        munmap(write_data, write_mapped_size);
    }

    // Cleanup readers
    for (auto& reader : readers) {
        reader.cleanup();
    }

    std::cout << "\nMerge complete!\n";

    // ==================== PHASE 3: Replace original file ====================
    std::cout << "\n=== Phase 3: Replacing original file ===\n";

    close(fd);
    close(temp_fd);

    if (rename(temp_path.c_str(), data_path) < 0) {
        perror("rename");
        return 1;
    }

    std::cout << "Done! File sorted successfully.\n";
    return 0;
}
