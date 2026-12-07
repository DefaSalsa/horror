// Decoder PNG mandiri (inflate sendiri, tanpa library eksternal). Hasil selalu RGBA 8-bit.
// Didukung: gray/RGB/palet/gray+alpha/RGBA, bit depth 1-16, tRNS. Interlaced (Adam7) didukung.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

struct Image { int w = 0, h = 0; std::vector<uint8_t> rgba; };

bool Inflate(const uint8_t* src, size_t n, std::vector<uint8_t>& out);  // aliran zlib (RFC 1950)
bool DecodePNG(const uint8_t* data, size_t n, Image& out, std::string* err = nullptr);
bool LoadPNGFile(const char* path, Image& out, std::string* err = nullptr);

// Decoder JPEG mandiri: baseline dan progressive (Huffman, 8-bit), gray atau YCbCr/RGB, subsampling apa pun, restart interval.
// Belum didukung: arithmetic coding, 12-bit, lossless, CMYK/YCCK. Hasil RGBA 8-bit (alpha 255).
bool DecodeJPEG(const uint8_t* data, size_t n, Image& out, std::string* err = nullptr);
bool LoadJPEGFile(const char* path, Image& out, std::string* err = nullptr);
