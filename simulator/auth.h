#pragma once
#include <openssl/evp.h>
#include <openssl/rsa.h>
#include <openssl/rand.h>
#include <openssl/x509.h>
#include <memory>
#include <stdexcept>
#include <string>

namespace auth {
using std::string;
using Key = std::shared_ptr<EVP_PKEY>;
inline void require(bool ok) {
    if (!ok) throw std::runtime_error("OpenSSL operation failed");
}
inline unsigned char* bytes(string& s) {
    return reinterpret_cast<unsigned char*>(s.data());
}
inline Key generate() {
    Key key(EVP_PKEY_Q_keygen(nullptr, nullptr, "RSA", size_t(2048)), EVP_PKEY_free);
    require(bool(key));
    return key;
}
inline string encode(Key k) {
    int n = i2d_PUBKEY(k.get(), nullptr);
    require(n > 0);
    string s(n, 0);
    auto p = bytes(s);
    require(i2d_PUBKEY(k.get(), &p) == n);
    return s;
}
inline Key decode(string s) {
    const unsigned char* p = bytes(s);
    Key k(d2i_PUBKEY(nullptr, &p, s.size()), EVP_PKEY_free);
    require(k && p == bytes(s) + s.size());
    return k;
}
inline string hash(string s) {
    string out(32, 0);
    require(EVP_Digest(bytes(s), s.size(), bytes(out), nullptr, EVP_sha256(), nullptr) == 1);
    return out;
}
inline string sign(Key k, string data,bool pss=false) {
    std::unique_ptr<EVP_MD_CTX, decltype(&EVP_MD_CTX_free)> ctx(EVP_MD_CTX_new(), EVP_MD_CTX_free);
    size_t n = EVP_PKEY_size(k.get());
    string sig(n, 0);
    require(ctx && EVP_DigestSignInit(ctx.get(), nullptr, EVP_sha256(), nullptr, k.get()) == 1);
    if (pss) {
        auto p=EVP_MD_CTX_get_pkey_ctx(ctx.get());
        require(EVP_PKEY_CTX_set_rsa_padding(p,RSA_PKCS1_PSS_PADDING)>0);
        require(EVP_PKEY_CTX_set_rsa_pss_saltlen(p,RSA_PSS_SALTLEN_DIGEST)>0);
    }
    require(EVP_DigestSign(ctx.get(), bytes(sig), &n, bytes(data), data.size()) == 1);
    sig.resize(n);
    return sig;
}
inline bool verify(Key k, string data, string sig,bool pss=false) {
    std::unique_ptr<EVP_MD_CTX, decltype(&EVP_MD_CTX_free)> ctx(EVP_MD_CTX_new(), EVP_MD_CTX_free);
    require(ctx && EVP_DigestVerifyInit(ctx.get(), nullptr, EVP_sha256(), nullptr, k.get()) == 1);
    if (pss) {
        auto p=EVP_MD_CTX_get_pkey_ctx(ctx.get());
        require(EVP_PKEY_CTX_set_rsa_padding(p,RSA_PKCS1_PSS_PADDING)>0);
        require(EVP_PKEY_CTX_set_rsa_pss_saltlen(p,RSA_PSS_SALTLEN_DIGEST)>0);
    }
    return EVP_DigestVerify(ctx.get(), bytes(sig), sig.size(), bytes(data), data.size()) == 1;
}
inline string wrap(Key key, string in, bool decrypt = false) {
    std::unique_ptr<EVP_PKEY_CTX, decltype(&EVP_PKEY_CTX_free)> ctx(
        EVP_PKEY_CTX_new(key.get(), nullptr), EVP_PKEY_CTX_free);
    auto c = ctx.get();
    require(c && (decrypt ? EVP_PKEY_decrypt_init(c) : EVP_PKEY_encrypt_init(c)) == 1);
    require(EVP_PKEY_CTX_set_rsa_padding(c, RSA_PKCS1_OAEP_PADDING) == 1);
    require(EVP_PKEY_CTX_set_rsa_oaep_md(c, EVP_sha256()) == 1);
    size_t n = EVP_PKEY_size(key.get());
    string out(n, 0);
    auto op = decrypt ? EVP_PKEY_decrypt : EVP_PKEY_encrypt;
    require(op(c, bytes(out), &n, bytes(in), in.size()) == 1);
    out.resize(n);
    return out;
}
}
