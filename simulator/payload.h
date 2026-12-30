#pragma once
#include "auth.h"

namespace auth {
// AES-256-GCM. Each wire payload contains a fresh 96-bit nonce and 128-bit tag.
// The enclosing signed frame binds sender, destination and operation.
inline string payload(string key,string in,bool open=false) {
    require(key.size()==32 && (!open || in.size()>=28));
    std::unique_ptr<EVP_CIPHER_CTX,decltype(&EVP_CIPHER_CTX_free)> ptr(
        EVP_CIPHER_CTX_new(),EVP_CIPHER_CTX_free);
    auto ctx=ptr.get();
    string iv(12,0),tag(16,0);
    if (open) {
        iv=in.substr(0,12);
        tag=in.substr(in.size()-16);
        in=in.substr(12,in.size()-28);
    } else require(RAND_bytes(bytes(iv),iv.size())==1);
    require(ctx && EVP_CipherInit_ex(ctx,EVP_aes_256_gcm(),nullptr,bytes(key),bytes(iv),!open)==1);
    string out(in.size()+16,0);
    int n=0,last=0;
    require(EVP_CipherUpdate(ctx,bytes(out),&n,bytes(in),in.size())==1);
    if (open) require(EVP_CIPHER_CTX_ctrl(ctx,EVP_CTRL_GCM_SET_TAG,16,bytes(tag))==1);
    require(EVP_CipherFinal_ex(ctx,bytes(out)+n,&last)==1);
    out.resize(n+last);
    if (open) return out;
    require(EVP_CIPHER_CTX_ctrl(ctx,EVP_CTRL_GCM_GET_TAG,16,bytes(tag))==1);
    return iv+out+tag;
}
}
