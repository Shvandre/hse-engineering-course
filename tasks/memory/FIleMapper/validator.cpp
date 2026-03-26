#include <iostream>
#include <cstdint>
#include <fcntl.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/stat.h>

void print_usage(const char* prog) {
    std::cerr << "Usage: " << prog << " <data_file>\n";
    std::cerr << "  Validates that the file is sorted in ascending order\n";
}

int main(int argc, char* argv[]) {
    if (argc != 2) {
        print_usage(argv[0]);
        return 1;
    }

    const char* data_path = argv[1];

    int fd = open(data_path, O_RDONLY);
    if (fd < 0) {
        perror("open");
        return 1;
    }

    struct stat st;
    if (fstat(fd, &st) < 0) {
        perror("fstat");
        close(fd);
        return 1;
    }

    size_t file_size = st.st_size;
    size_t num_elements = file_size / sizeof(int64_t);

    std::cout << "Validating " << file_size / (1024 * 1024) << " MB ("
              << num_elements << " elements)...\n";

    // Map file in chunks to avoid huge memory usage
    size_t page_size = getpagesize();
    size_t window_size = 100 * 1024 * 1024; // 100 MB window
    window_size = (window_size / page_size) * page_size;

    int64_t prev_value = INT64_MIN;
    size_t offset = 0;
    size_t elements_checked = 0;
    size_t last_progress = 0;

    while (offset < file_size) {
        size_t map_size = std::min(window_size, file_size - offset);

        int64_t* data = static_cast<int64_t*>(
            mmap(nullptr, map_size, PROT_READ, MAP_SHARED, fd, offset)
        );

        if (data == MAP_FAILED) {
            perror("mmap");
            close(fd);
            return 1;
        }

        size_t count = map_size / sizeof(int64_t);

        for (size_t i = 0; i < count; ++i) {
            if (data[i] < prev_value) {
                std::cerr << "\nERROR: File is NOT sorted!\n";
                std::cerr << "Position: " << (elements_checked + i) << "\n";
                std::cerr << "Previous value: " << prev_value << "\n";
                std::cerr << "Current value:  " << data[i] << "\n";
                munmap(data, map_size);
                close(fd);
                return 1;
            }
            prev_value = data[i];
        }

        elements_checked += count;
        munmap(data, map_size);
        offset += map_size;

        size_t progress = (elements_checked * 100) / num_elements;
        if (progress != last_progress) {
            std::cout << "\rProgress: " << progress << "%" << std::flush;
            last_progress = progress;
        }
    }

    std::cout << "\n\nSUCCESS: File is correctly sorted!\n";
    std::cout << "Checked " << elements_checked << " elements.\n";

    close(fd);
    return 0;
}
