#pragma once
// Streaming SHA-1 (RFC 3174) for verifying Wii TMD content hashes (M35). Zero third-party dependencies.

#include <array>
#include <cstddef>
#include <span>

#include "core/types.hpp"

namespace nl {

class Sha1 {
public:
    Sha1();
    void update(std::span<const u8> data);
    std::array<u8, 20> finish();  // do not reuse after finish()

private:
    void block(const u8* p);

    std::array<u32, 5> h_;
    std::array<u8, 64> buf_{};
    std::size_t used_ = 0;
    u64 bytes_ = 0;
};

std::array<u8, 20> sha1(std::span<const u8> data);

}  // namespace nl
