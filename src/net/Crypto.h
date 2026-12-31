#pragma once
// SHA-256, PBKDF2-HMAC-SHA256 and AES-256-GCM (12-byte nonce, 16-byte tag) for
// the systems where the game has no Windows cryptography. Room codes made with
// this file and with BCrypt are interchangeable: RoomTest compares them.
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
namespace ac::net::portable {

class Sha256 {
public:
    void Add(const uint8_t* data, size_t size) {
        total_ += size;
        while (size) {
            const size_t n = std::min(size, 64 - used_);
            std::memcpy(block_ + used_, data, n); used_ += n; data += n; size -= n;
            if (used_ == 64) { Turn(); used_ = 0; }
        }
    }
    std::array<uint8_t, 32> End() {
        const uint64_t bits = total_ * 8; const uint8_t one = 0x80, zero = 0; uint8_t length[8];
        Add(&one, 1); while (used_ != 56) Add(&zero, 1);
        for (int i = 0; i < 8; ++i) length[i] = static_cast<uint8_t>(bits >> (56 - 8 * i));
        Add(length, 8);
        std::array<uint8_t, 32> out{};
        for (int i = 0; i < 32; ++i) out[i] = static_cast<uint8_t>(h_[i / 4] >> (24 - 8 * (i % 4)));
        return out;
    }
private:
    static uint32_t Rot(uint32_t v, int n) { return v >> n | v << (32 - n); }
    void Turn() {
        static constexpr uint32_t k[64] = {
            0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
            0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
            0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
            0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
        uint32_t w[64];
        for (int i = 0; i < 16; ++i) w[i] = uint32_t{block_[i * 4]} << 24 | uint32_t{block_[i * 4 + 1]} << 16 | uint32_t{block_[i * 4 + 2]} << 8 | block_[i * 4 + 3];
        for (int i = 16; i < 64; ++i) w[i] = w[i - 16] + (Rot(w[i - 15], 7) ^ Rot(w[i - 15], 18) ^ w[i - 15] >> 3) + w[i - 7] + (Rot(w[i - 2], 17) ^ Rot(w[i - 2], 19) ^ w[i - 2] >> 10);
        uint32_t s[8]; std::memcpy(s, h_, sizeof(s));
        for (int i = 0; i < 64; ++i) {
            const uint32_t a = s[7] + (Rot(s[4], 6) ^ Rot(s[4], 11) ^ Rot(s[4], 25)) + ((s[4] & s[5]) ^ (~s[4] & s[6])) + k[i] + w[i];
            const uint32_t b = (Rot(s[0], 2) ^ Rot(s[0], 13) ^ Rot(s[0], 22)) + ((s[0] & s[1]) ^ (s[0] & s[2]) ^ (s[1] & s[2]));
            s[7] = s[6]; s[6] = s[5]; s[5] = s[4]; s[4] = s[3] + a; s[3] = s[2]; s[2] = s[1]; s[1] = s[0]; s[0] = a + b;
        }
        for (int i = 0; i < 8; ++i) h_[i] += s[i];
    }
    uint32_t h_[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    uint8_t block_[64]{}; size_t used_{0}; uint64_t total_{0};
};

inline std::vector<uint8_t> Pbkdf2(const std::string& password, const std::string& salt, int rounds, size_t size) {
    uint8_t key[64]{};
    if (password.size() > 64) { Sha256 h; h.Add(reinterpret_cast<const uint8_t*>(password.data()), password.size()); const auto d = h.End(); std::memcpy(key, d.data(), 32); }
    else std::memcpy(key, password.data(), password.size());
    uint8_t in[64], out[64]; for (int i = 0; i < 64; ++i) { in[i] = key[i] ^ 0x36; out[i] = key[i] ^ 0x5c; }
    Sha256 inner, outer; inner.Add(in, 64); outer.Add(out, 64);  // shared by every round
    auto mac = [&](const uint8_t* data, size_t n) { Sha256 a = inner; a.Add(data, n); const auto d = a.End(); Sha256 b = outer; b.Add(d.data(), 32); return b.End(); };
    std::vector<uint8_t> result;
    for (uint32_t block = 1; result.size() < size; ++block) {
        std::vector<uint8_t> first(salt.begin(), salt.end()); for (int i = 3; i >= 0; --i) first.push_back(static_cast<uint8_t>(block >> (8 * i)));
        auto u = mac(first.data(), first.size()), t = u;
        for (int r = 1; r < rounds; ++r) { u = mac(u.data(), 32); for (int i = 0; i < 32; ++i) t[i] ^= u[i]; }
        result.insert(result.end(), t.begin(), t.end());
    }
    result.resize(size);
    return result;
}

class Aes256 {
public:
    explicit Aes256(const uint8_t* key) {
        // The S-box, from its definition: inverse in GF(256) and an affine step.
        uint8_t p = 1, q = 1;
        do {
            p = static_cast<uint8_t>(p ^ p << 1 ^ (p & 0x80 ? 0x1B : 0));
            q ^= static_cast<uint8_t>(q << 1); q ^= static_cast<uint8_t>(q << 2); q ^= static_cast<uint8_t>(q << 4); if (q & 0x80) q ^= 0x09;
            auto rot = [&](int n) { return static_cast<uint8_t>(q << n | q >> (8 - n)); };
            sbox_[p] = static_cast<uint8_t>(q ^ rot(1) ^ rot(2) ^ rot(3) ^ rot(4) ^ 0x63);
        } while (p != 1);
        sbox_[0] = 0x63;
        std::memcpy(round_, key, 32); uint8_t rcon = 1;
        for (int i = 32; i < 240; i += 4) {
            uint8_t t[4]; std::memcpy(t, round_ + i - 4, 4);
            if (i % 32 == 0) { const uint8_t f = t[0]; t[0] = sbox_[t[1]] ^ rcon; t[1] = sbox_[t[2]]; t[2] = sbox_[t[3]]; t[3] = sbox_[f]; rcon = Twice(rcon); }
            else if (i % 32 == 16) for (uint8_t& b : t) b = sbox_[b];
            for (int k = 0; k < 4; ++k) round_[i + k] = round_[i + k - 32] ^ t[k];
        }
    }
    void Block(const uint8_t in[16], uint8_t out[16]) const {
        uint8_t s[16]; for (int i = 0; i < 16; ++i) s[i] = in[i] ^ round_[i];
        for (int r = 1; r <= 14; ++r) {
            uint8_t t[16]; for (int c = 0; c < 4; ++c) for (int k = 0; k < 4; ++k) t[c * 4 + k] = sbox_[s[(c + k) % 4 * 4 + k]];
            if (r < 14) for (int c = 0; c < 4; ++c) {
                uint8_t* a = t + c * 4; const uint8_t all = a[0] ^ a[1] ^ a[2] ^ a[3], first = a[0];
                for (int k = 0; k < 4; ++k) a[k] ^= all ^ Twice(static_cast<uint8_t>(a[k] ^ (k == 3 ? first : a[k + 1])));
            }
            for (int i = 0; i < 16; ++i) s[i] = t[i] ^ round_[r * 16 + i];
        }
        std::memcpy(out, s, 16);
    }
private:
    static uint8_t Twice(uint8_t v) { return static_cast<uint8_t>(v << 1 ^ (v & 0x80 ? 0x1B : 0)); }
    uint8_t sbox_[256]{}, round_[240]{};
};

// Encrypts or decrypts `text` in place (counter mode) and returns the tag of the encrypted form.
inline std::array<uint8_t, 16> Gcm(const uint8_t key[32], const uint8_t nonce[12], std::vector<uint8_t>& text, bool seal) {
    const Aes256 aes(key); uint8_t zero[16]{}, h[16], counter[16]{}, pad[16], first[16];
    aes.Block(zero, h); std::memcpy(counter, nonce, 12); counter[15] = 1; aes.Block(counter, first);
    uint8_t y[16]{};
    auto mix = [&](const uint8_t* data, size_t n) {  // y = (y ^ data) * h in GF(2^128)
        for (size_t i = 0; i < n; ++i) y[i] ^= data[i];
        uint8_t z[16]{}, v[16]; std::memcpy(v, h, 16);
        for (int bit = 0; bit < 128; ++bit) {
            if (y[bit / 8] >> (7 - bit % 8) & 1) for (int i = 0; i < 16; ++i) z[i] ^= v[i];
            const bool low = v[15] & 1; for (int i = 15; i > 0; --i) v[i] = static_cast<uint8_t>(v[i] >> 1 | v[i - 1] << 7); v[0] >>= 1; if (low) v[0] ^= 0xE1;
        }
        std::memcpy(y, z, 16);
    };
    for (size_t at = 0; at < text.size(); at += 16) {
        const size_t n = std::min<size_t>(16, text.size() - at);
        for (int i = 15; i > 11 && ++counter[i] == 0; --i) {}
        aes.Block(counter, pad); if (!seal) mix(&text[at], n);
        for (size_t i = 0; i < n; ++i) text[at + i] ^= pad[i];
        if (seal) mix(&text[at], n);
    }
    uint8_t lengths[16]{}; const uint64_t bits = text.size() * 8; for (int i = 0; i < 8; ++i) lengths[8 + i] = static_cast<uint8_t>(bits >> (56 - 8 * i));
    mix(lengths, 16);
    std::array<uint8_t, 16> tag{}; for (int i = 0; i < 16; ++i) tag[i] = y[i] ^ first[i];
    return tag;
}

// Sealed layout: nonce, text, tag.
inline std::vector<uint8_t> Seal(const uint8_t key[32], const uint8_t nonce[12], std::vector<uint8_t> text) {
    const auto tag = Gcm(key, nonce, text, true); std::vector<uint8_t> out(nonce, nonce + 12);
    out.insert(out.end(), text.begin(), text.end()); out.insert(out.end(), tag.begin(), tag.end());
    return out;
}
inline bool Open(const uint8_t key[32], const std::vector<uint8_t>& sealed, std::vector<uint8_t>& out) {
    if (sealed.size() < 28) return false;
    std::vector<uint8_t> text(sealed.begin() + 12, sealed.end() - 16);
    const auto tag = Gcm(key, sealed.data(), text, false); uint8_t wrong = 0;
    for (int i = 0; i < 16; ++i) wrong |= static_cast<uint8_t>(tag[i] ^ sealed[sealed.size() - 16 + i]);
    if (wrong) return false;
    out = std::move(text); return true;
}
}  // namespace ac::net::portable
