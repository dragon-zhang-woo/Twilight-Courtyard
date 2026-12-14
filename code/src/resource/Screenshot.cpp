#include "resource/Screenshot.h"
#include <glad/glad.h>
#include <algorithm>
#include <cstring>
#include <cstdint>
#include <fstream>
#include <iostream>

namespace Screenshot {
std::vector<unsigned char> readFramebufferRgb(int w, int h) {
    std::vector<unsigned char> rgb((size_t)w * h * 3);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, w, h, GL_RGB, GL_UNSIGNED_BYTE, rgb.data());
    return rgb;
}

bool saveRgbPng(const std::string& path, int w, int h, const std::vector<unsigned char>& rgbBottomUp) {
    auto writeBe32 = [](std::vector<unsigned char>& dst, uint32_t v) {
        dst.push_back((unsigned char)((v >> 24) & 0xFF));
        dst.push_back((unsigned char)((v >> 16) & 0xFF));
        dst.push_back((unsigned char)((v >> 8) & 0xFF));
        dst.push_back((unsigned char)(v & 0xFF));
    };
    auto crc32 = [](const unsigned char* data, size_t len) -> uint32_t {
        uint32_t c = 0xFFFFFFFFu;
        for (size_t i = 0; i < len; ++i) {
            c ^= data[i];
            for (int k = 0; k < 8; ++k) c = (c & 1u) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
        }
        return c ^ 0xFFFFFFFFu;
    };
    auto appendChunk = [&](std::vector<unsigned char>& out, const char tag[4], const std::vector<unsigned char>& payload) {
        writeBe32(out, (uint32_t)payload.size());
        const size_t tagPos = out.size();
        out.insert(out.end(), tag, tag + 4);
        out.insert(out.end(), payload.begin(), payload.end());
        writeBe32(out, crc32(out.data() + tagPos, 4 + payload.size()));
    };

    const size_t rowBytes = (size_t)w * 3 + 1;
    std::vector<unsigned char> raw(rowBytes * (size_t)h);
    for (int y = 0; y < h; ++y) {
        const int srcY = h - 1 - y;
        unsigned char* dst = raw.data() + (size_t)y * rowBytes;
        dst[0] = 0;  // PNG filter type 0 (None)
        std::memcpy(dst + 1, rgbBottomUp.data() + (size_t)srcY * w * 3, (size_t)w * 3);
    }

    // Wrap scanlines in RFC 1950 zlib stream with uncompressed DEFLATE stored blocks.
    uint32_t s1 = 1, s2 = 0;
    for (unsigned char b : raw) {
        s1 = (s1 + b) % 65521u;
        s2 = (s2 + s1) % 65521u;
    }
    const uint32_t adler = (s2 << 16) | s1;

    std::vector<unsigned char> zdata;
    zdata.reserve(raw.size() + (raw.size() / 65535 + 1) * 5 + 6);
    zdata.push_back(0x78);
    zdata.push_back(0x01);
    size_t off = 0;
    while (off < raw.size()) {
        const size_t chunk = std::min<size_t>(65535, raw.size() - off);
        const bool last = (off + chunk == raw.size());
        zdata.push_back(last ? 0x01 : 0x00);
        const uint16_t len = (uint16_t)chunk;
        const uint16_t nlen = (uint16_t)(~len);
        zdata.push_back((unsigned char)(len & 0xFF));
        zdata.push_back((unsigned char)((len >> 8) & 0xFF));
        zdata.push_back((unsigned char)(nlen & 0xFF));
        zdata.push_back((unsigned char)((nlen >> 8) & 0xFF));
        zdata.insert(zdata.end(), raw.begin() + (ptrdiff_t)off, raw.begin() + (ptrdiff_t)(off + chunk));
        off += chunk;
    }
    writeBe32(zdata, adler);

    std::vector<unsigned char> png = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
    std::vector<unsigned char> ihdr;
    writeBe32(ihdr, (uint32_t)w);
    writeBe32(ihdr, (uint32_t)h);
    ihdr.insert(ihdr.end(), {8, 2, 0, 0, 0});  // 8-bit RGB
    appendChunk(png, "IHDR", ihdr);
    appendChunk(png, "IDAT", zdata);
    appendChunk(png, "IEND", {});

    std::ofstream out(path, std::ios::binary);
    if (!out) return false;
    out.write(reinterpret_cast<const char*>(png.data()), (std::streamsize)png.size());
    return (bool)out;
}

bool saveFramebufferPng(const std::string& path, int w, int h) {
    return saveRgbPng(path, w, h, readFramebufferRgb(w, h));
}

std::vector<unsigned char> composeQuad2x2(int w, int h,
                                          const std::vector<unsigned char>& tl,
                                          const std::vector<unsigned char>& tr,
                                          const std::vector<unsigned char>& bl,
                                          const std::vector<unsigned char>& br) {
    const int hw = w / 2, hh = h / 2;
    std::vector<unsigned char> out((size_t)w * h * 3, 0);
    auto blitHalf = [&](const std::vector<unsigned char>& src, int ox, int oy) {
        for (int y = 0; y < hh; ++y) {
            for (int x = 0; x < hw; ++x) {
                int sx = x * 2, sy = y * 2;
                int sum[3] = {0, 0, 0};
                for (int dy = 0; dy < 2; ++dy) {
                    for (int dx = 0; dx < 2; ++dx) {
                        size_t si = ((size_t)(sy + dy) * w + (sx + dx)) * 3;
                        sum[0] += src[si + 0];
                        sum[1] += src[si + 1];
                        sum[2] += src[si + 2];
                    }
                }
                size_t di = ((size_t)(oy + y) * w + (ox + x)) * 3;
                out[di + 0] = (unsigned char)(sum[0] / 4);
                out[di + 1] = (unsigned char)(sum[1] / 4);
                out[di + 2] = (unsigned char)(sum[2] / 4);
            }
        }
    };
    // Bottom-up framebuffer coordinates: top row sits at oy = hh, bottom row at oy = 0.
    blitHalf(tl, 0, hh);
    blitHalf(tr, hw, hh);
    blitHalf(bl, 0, 0);
    blitHalf(br, hw, 0);
    return out;
}

std::vector<unsigned char> composeSplitLR(int w, int h,
                                          const std::vector<unsigned char>& left,
                                          const std::vector<unsigned char>& right) {
    std::vector<unsigned char> out((size_t)w * h * 3, 0);
    const int mid = w / 2;
    for (int y = 0; y < h; ++y) {
        const size_t row = (size_t)y * w * 3;
        std::memcpy(out.data() + row, left.data() + row, (size_t)mid * 3);
        std::memcpy(out.data() + row + (size_t)mid * 3, right.data() + row + (size_t)mid * 3, (size_t)(w - mid) * 3);
        for (int dx = -1; dx <= 1; ++dx) {
            int cx = std::clamp(mid + dx, 0, w - 1);
            out[row + (size_t)cx * 3 + 0] = 245;
            out[row + (size_t)cx * 3 + 1] = 245;
            out[row + (size_t)cx * 3 + 2] = 245;
        }
    }
    return out;
}

bool saveFramebufferBmp(const std::string& path, int w, int h) {
    std::vector<unsigned char> rgb = readFramebufferRgb(w, h);

    const int rowStride = (w * 3 + 3) & ~3;
    const uint32_t imgSize = (uint32_t)rowStride * (uint32_t)h;
    const uint32_t fileSize = 54 + imgSize;

    unsigned char hdr[54] = {};
    hdr[0] = 'B'; hdr[1] = 'M';
    std::memcpy(hdr + 2, &fileSize, 4);
    uint32_t dataOff = 54, dibSize = 40;
    uint16_t planes = 1, bpp = 24;
    std::memcpy(hdr + 10, &dataOff, 4);
    std::memcpy(hdr + 14, &dibSize, 4);
    std::memcpy(hdr + 18, &w, 4);
    std::memcpy(hdr + 22, &h, 4);
    std::memcpy(hdr + 26, &planes, 2);
    std::memcpy(hdr + 28, &bpp, 2);
    std::memcpy(hdr + 34, &imgSize, 4);

    std::ofstream out(path, std::ios::binary);
    if (!out) return false;
    out.write(reinterpret_cast<const char*>(hdr), 54);
    std::vector<unsigned char> row(rowStride, 0);
    for (int y = 0; y < h; ++y) {
        const unsigned char* src = rgb.data() + (size_t)y * w * 3;
        for (int x = 0; x < w; ++x) {
            row[x * 3 + 0] = src[x * 3 + 2];
            row[x * 3 + 1] = src[x * 3 + 1];
            row[x * 3 + 2] = src[x * 3 + 0];
        }
        out.write(reinterpret_cast<const char*>(row.data()), rowStride);
    }
    return true;
}
}
