#include "core/sha1.hpp"

#include <cstring>

namespace nl {

namespace {

inline u32 rotl(u32 v, unsigned n) { return (v << n) | (v >> (32u - n)); }

inline u32 be32(const u8* p) {
    return (static_cast<u32>(p[0]) << 24) | (static_cast<u32>(p[1]) << 16) | (static_cast<u32>(p[2]) << 8) | p[3];
}

inline void putBe32(u8* p, u32 v) {
    p[0] = static_cast<u8>(v >> 24);
    p[1] = static_cast<u8>(v >> 16);
    p[2] = static_cast<u8>(v >> 8);
    p[3] = static_cast<u8>(v);
}

}  // namespace

Sha1::Sha1() : h_{0x67452301u, 0xEFCDAB89u, 0x98BADCFEu, 0x10325476u, 0xC3D2E1F0u} {}

void Sha1::block(const u8* p) {
    u32 w[80];
    for (int i = 0; i < 16; ++i) w[i] = be32(p + i * 4);
    for (int i = 16; i < 80; ++i) w[i] = rotl(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);

    u32 a = h_[0], b = h_[1], c = h_[2], d = h_[3], e = h_[4];
    for (int i = 0; i < 80; ++i) {
        u32 f = 0, k = 0;
        if (i < 20) {
            f = (b & c) | ((~b) & d);
            k = 0x5A827999u;
        } else if (i < 40) {
            f = b ^ c ^ d;
            k = 0x6ED9EBA1u;
        } else if (i < 60) {
            f = (b & c) | (b & d) | (c & d);
            k = 0x8F1BBCDCu;
        } else {
            f = b ^ c ^ d;
            k = 0xCA62C1D6u;
        }
        const u32 tmp = rotl(a, 5) + f + e + k + w[i];
        e = d;
        d = c;
        c = rotl(b, 30);
        b = a;
        a = tmp;
    }

    h_[0] += a;
    h_[1] += b;
    h_[2] += c;
    h_[3] += d;
    h_[4] += e;
}

void Sha1::update(std::span<const u8> data) {
    const u8* p = data.data();
    std::size_t n = data.size();
    bytes_ += n;
    if (used_ > 0) {
        const std::size_t take = (64 - used_ < n) ? (64 - used_) : n;
        std::memcpy(buf_.data() + used_, p, take);
        used_ += take;
        p += take;
        n -= take;
        if (used_ == 64) {
            block(buf_.data());
            used_ = 0;
        }
    }
    while (n >= 64) {
        block(p);
        p += 64;
        n -= 64;
    }
    if (n > 0) {
        std::memcpy(buf_.data(), p, n);
        used_ = n;
    }
}

std::array<u8, 20> Sha1::finish() {
    const u64 bits = bytes_ * 8;
    buf_[used_++] = 0x80u;
    if (used_ > 56) {
        std::memset(buf_.data() + used_, 0, 64 - used_);
        block(buf_.data());
        used_ = 0;
    }
    std::memset(buf_.data() + used_, 0, 56 - used_);
    putBe32(buf_.data() + 56, static_cast<u32>(bits >> 32));
    putBe32(buf_.data() + 60, static_cast<u32>(bits));
    block(buf_.data());

    std::array<u8, 20> out{};
    for (int i = 0; i < 5; ++i) putBe32(out.data() + i * 4, h_[i]);
    return out;
}

std::array<u8, 20> sha1(std::span<const u8> data) {
    Sha1 s;
    s.update(data);
    return s.finish();
}

}  // namespace nl
