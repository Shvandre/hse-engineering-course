#include <iostream>
#include <fstream>
#include <random>
#include <cstdint>
#include <cstring>

void print_usage(const char* prog) {
    std::cerr << "Usage: " << prog << " <output_file> <size_mb>\n";
    std::cerr << "  output_file - path to output binary file\n";
    std::cerr << "  size_mb     - size in megabytes\n";
    std::cerr << "\nExample: " << prog << " data.bin 1024\n";
}

int main(int argc, char* argv[]) {
    if (argc != 3) {
        print_usage(argv[0]);
        return 1;
    }

    const char* output_path = argv[1];
    size_t size_mb = std::stoull(argv[2]);
    size_t total_bytes = size_mb * 1024 * 1024;
    size_t num_elements = total_bytes / sizeof(int64_t);

    std::cout << "Generating " << size_mb << " MB (" << num_elements << " int64 elements)...\n";

    std::ofstream out(output_path, std::ios::binary);
    if (!out) {
        std::cerr << "Error: cannot open " << output_path << " for writing\n";
        return 1;
    }

    std::random_device rd;
    std::mt19937_64 gen(rd());
    std::uniform_int_distribution<int64_t> dist(INT64_MIN, INT64_MAX);

    const size_t buffer_size = 1024 * 1024 / sizeof(int64_t); // 1 MB buffer
    std::vector<int64_t> buffer(buffer_size);

    size_t written = 0;
    while (written < num_elements) {
        size_t chunk = std::min(buffer_size, num_elements - written);
        for (size_t i = 0; i < chunk; ++i) {
            buffer[i] = dist(gen);
        }
        out.write(reinterpret_cast<char*>(buffer.data()), chunk * sizeof(int64_t));
        written += chunk;

        // Progress
        size_t progress = (written * 100) / num_elements;
        std::cout << "\rProgress: " << progress << "%" << std::flush;
    }

    std::cout << "\nDone! Written " << written << " elements to " << output_path << "\n";
    return 0;
}
