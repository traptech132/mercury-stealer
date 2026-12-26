#pragma once
// Small fixed-Huffman DEFLATE (RFC 1951) encoder for ZIP method 8.
// Single block, 32 KiB window, hash-chain match finder. No external dependencies.
#include <cstdint>
#include <string>
#include <vector>

namespace deflate {

class BitWriter {
public:
    explicit BitWriter(std::string& sink) : out(sink) {}

    void write_bits(uint32_t value, int count) {
        if (count <= 0) return;
        uint32_t mask = (count >= 32) ? 0xFFFFFFFFu : ((1u << count) - 1u);
        buffer |= (value & mask) << bit_count;
        bit_count += count;
        while (bit_count >= 8) {
            out.push_back((char)(buffer & 0xFF));
            buffer >>= 8;
            bit_count -= 8;
        }
    }

    void write_code(uint32_t code, int length) {
        uint32_t reversed = 0;
        for (int i = 0; i < length; i++) {
            reversed = (reversed << 1) | ((code >> i) & 1u);
        }
        write_bits(reversed, length);
    }

    void flush() {
        if (bit_count > 0) {
            out.push_back((char)(buffer & 0xFF));
            buffer = 0;
            bit_count = 0;
        }
    }

private:
    std::string& out;
    uint32_t buffer = 0;
    int bit_count = 0;
};

struct LenEntry { int base; int extra; };
struct DistEntry { int base; int extra; };

inline const LenEntry* length_table() {
    static const LenEntry table[29] = {
        {3, 0}, {4, 0}, {5, 0}, {6, 0}, {7, 0}, {8, 0}, {9, 0}, {10, 0},
        {11, 1}, {13, 1}, {15, 1}, {17, 1}, {19, 2}, {23, 2}, {27, 2}, {31, 2},
        {35, 3}, {43, 3}, {51, 3}, {59, 3}, {67, 4}, {83, 4}, {99, 4}, {115, 4},
        {131, 5}, {163, 5}, {195, 5}, {227, 5}, {258, 0},
    };
    return table;
}

inline const DistEntry* distance_table() {
    static const DistEntry table[30] = {
        {1, 0}, {2, 0}, {3, 0}, {4, 0}, {5, 1}, {7, 1}, {9, 2}, {13, 2},
        {17, 3}, {25, 3}, {33, 4}, {49, 4}, {65, 5}, {97, 5}, {129, 6}, {193, 6},
        {257, 7}, {385, 7}, {513, 8}, {769, 8}, {1025, 9}, {1537, 9}, {2049, 10},
        {3073, 10}, {4097, 11}, {6145, 11}, {8193, 12}, {12289, 12}, {16385, 13},
        {24577, 13},
    };
    return table;
}

inline void write_literal(BitWriter& w, int symbol) {
    if (symbol <= 143) {
        w.write_code(0x30u + (uint32_t)symbol, 8);
    } else if (symbol <= 255) {
        w.write_code(0x190u + (uint32_t)(symbol - 144), 9);
    } else if (symbol <= 279) {
        w.write_code((uint32_t)(symbol - 256), 7);
    } else {
        w.write_code(0xC0u + (uint32_t)(symbol - 280), 8);
    }
}

inline void write_match(BitWriter& w, int length, int distance) {
    const LenEntry* lens = length_table();
    int li = 28;
    if (length != 258) {
        li = 0;
        for (int i = 0; i < 28; i++) {
            int max_len = lens[i].base + ((1 << lens[i].extra) - 1);
            if (length >= lens[i].base && length <= max_len) { li = i; break; }
        }
    }
    write_literal(w, 257 + li);
    if (lens[li].extra > 0) w.write_bits((uint32_t)(length - lens[li].base), lens[li].extra);

    const DistEntry* dists = distance_table();
    int di = 29;
    for (int i = 0; i < 30; i++) {
        int max_dist = dists[i].base + ((1 << dists[i].extra) - 1);
        if (distance >= dists[i].base && distance <= max_dist) { di = i; break; }
    }
    w.write_code((uint32_t)di, 5);
    if (dists[di].extra > 0) w.write_bits((uint32_t)(distance - dists[di].base), dists[di].extra);
}

inline std::string raw_deflate(const std::string& input) {
    std::string out;
    out.reserve(input.size() / 2 + 16);
    BitWriter w(out);
    w.write_bits(3, 3); // BFINAL=1, BTYPE=01 (fixed Huffman)

    const size_t n = input.size();
    const unsigned char* data = (const unsigned char*)input.data();
    const int HASH_BITS = 15;
    const int HASH_SIZE = 1 << HASH_BITS;
    std::vector<int> head(HASH_SIZE, -1);
    std::vector<int> prev(32768, -1);

    auto hash_at = [&](size_t pos) -> int {
        if (pos + 2 >= n) return -1;
        uint32_t v = ((uint32_t)data[pos] << 16) | ((uint32_t)data[pos + 1] << 8) |
                     (uint32_t)data[pos + 2];
        return (int)(((v * 2654435761u) >> 17) & (HASH_SIZE - 1));
    };
    auto insert = [&](size_t pos) {
        int h = hash_at(pos);
        if (h < 0) return;
        prev[pos & 32767] = head[h];
        head[h] = (int)pos;
    };

    size_t i = 0;
    while (i < n) {
        int best_len = 0;
        int best_dist = 0;
        int h = hash_at(i);
        if (h >= 0) {
            int cur = head[h];
            int chain = 0;
            while (cur >= 0 && chain < 128) {
                size_t dist = i - (size_t)cur;
                if (dist == 0 || dist > 32768) break;
                size_t max_len = n - i;
                if (max_len > 258) max_len = 258;
                size_t len = 0;
                if (best_len < (int)max_len) {
                    while (len < max_len && data[cur + len] == data[i + len]) len++;
                }
                if ((int)len > best_len && len >= 3) {
                    best_len = (int)len;
                    best_dist = (int)dist;
                    if (best_len >= 258) break;
                }
                cur = prev[cur & 32767];
                chain++;
            }
        }
        if (best_len >= 3) {
            write_match(w, best_len, best_dist);
            for (int k = 0; k < best_len; k++) insert(i + (size_t)k);
            i += (size_t)best_len;
        } else {
            write_literal(w, data[i]);
            insert(i);
            i++;
        }
    }
    write_literal(w, 256);
    w.flush();
    return out;
}

} // namespace deflate
