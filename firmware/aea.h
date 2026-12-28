// Apple's encrypted disk images, read piece by piece: for aeafs (Linux) and tools/windows/apple.cpp. The format is described in aeafs.cpp.
#pragma once
#include <algorithm>
#include <fcntl.h>
#include <list>
#include <lzfse.h>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <string.h>
#include <sys/stat.h>
#include <thread>
#include <unistd.h>
#include <vector>
#include <zlib.h>
#ifndef _WIN32
#include <curl/curl.h>
#include <openssl/core_names.h>
#include <openssl/evp.h>
#include <openssl/hmac.h>
#include <openssl/hpke.h>
#include <openssl/kdf.h>
#include <openssl/params.h>
#include <openssl/pem.h>
#include <openssl/sha.h>
#endif
typedef std::string S; typedef unsigned char U;
[[noreturn]] static void die(const S &s) { fprintf(stderr, "aeafs: %s\n", s.c_str()); exit(1); }
static S le(uint64_t v, int n) { S s; while (n--) s += char(v), v >>= 8; return s; }
template <class T> static T num(const S &s, size_t at) { T v; if (at + sizeof v > s.size()) die("the image ends early"); memcpy(&v, s.data() + at, sizeof v); return v; }
#ifdef _WIN32
#include "aea_windows.h"
#else
static S hkdf(const S &key, const S &salt, const S &info, size_t n) {
    EVP_KDF *k = EVP_KDF_fetch(nullptr, "HKDF", nullptr); EVP_KDF_CTX *c = EVP_KDF_CTX_new(k); S o(n, 0); char md[] = "SHA256"; S zero(32, 0); const S &z = salt.empty() ? zero : salt;
    OSSL_PARAM p[] = {OSSL_PARAM_construct_utf8_string("digest", md, 0), OSSL_PARAM_construct_octet_string("key", (void *)key.data(), key.size()), OSSL_PARAM_construct_octet_string("salt", (void *)z.data(), z.size()), OSSL_PARAM_construct_octet_string("info", (void *)info.data(), info.size()), OSSL_PARAM_END};
    if (EVP_KDF_derive(c, (U *)o.data(), n, p) != 1) die("cannot derive a key"); EVP_KDF_CTX_free(c); EVP_KDF_free(k); return o; }
static S mac(const S &key, const S &salt, const S &data) { S m = salt + data + le(salt.size(), 8), o(32, 0); unsigned n = 32; HMAC(EVP_sha256(), key.data(), 32, (const U *)m.data(), m.size(), (U *)o.data(), &n); return o; }
static S ctr(const S &k, const S &data) { S o(data.size(), 0); int n; EVP_CIPHER_CTX *c = EVP_CIPHER_CTX_new(); EVP_EncryptInit_ex(c, EVP_aes_256_ctr(), nullptr, (const U *)k.data() + 32, (const U *)k.data() + 64); EVP_EncryptUpdate(c, (U *)o.data(), &n, (const U *)data.data(), data.size()); EVP_CIPHER_CTX_free(c); return o; }
static S unbase64(const S &s) { S o(s.size() + 4, 0); const int n = EVP_DecodeBlock((U *)o.data(), (const U *)s.data(), s.size()); if (n < 0) die("bad key data"); int pad = 0; for (size_t i = s.size(); i-- && s[i] == '=';) pad++; o.resize(n - pad); return o; }
#endif
static S between(const S &s, const S &a, const S &b) { size_t i = s.find(a); if (i == s.npos) return ""; i += a.size(); return s.substr(i, s.find(b, i) - i); }

// Bytes of an address, in blocks of 1 MB, the last 512 of them kept.
struct Remote {
    S url; uint64_t base = 0; std::mutex mu; std::map<uint64_t, std::pair<std::shared_ptr<S>, uint64_t>> have; uint64_t turn = 0; static constexpr uint64_t B = 1 << 20;
#ifndef _WIN32
    static size_t take(char *b, size_t k, size_t n, void *o) { ((S *)o)->append(b, k * n); return k * n; }
#endif
    std::shared_ptr<S> block(uint64_t i) {
        { std::lock_guard l(mu); if (auto f = have.find(i); f != have.end()) { f->second.second = ++turn; return f->second.first; } }
        auto o = std::make_shared<S>(get(i * B, B)); if (o->empty()) return o; std::lock_guard l(mu); have[i] = {o, ++turn}; if (have.size() > 512) { auto old = have.begin(); for (auto k = have.begin(); k != have.end(); ++k) if (k->second.second < old->second.second) old = k; have.erase(old); } return o; }
#ifdef _WIN32
    S get(uint64_t at, uint64_t n) { S o; for (int t = 0; t < 8 && !fetch(url, base + at, n, o); t++) o.clear(), Sleep(1000 << std::min(t, 4)); return o; }
#else
    S get(uint64_t at, uint64_t n) {
        thread_local CURL *c = nullptr; S o; const S range = std::to_string(base + at) + "-" + std::to_string(base + at + n - 1); long code = 0;
        for (int t = 0; t < 8; t++) { if (!c) c = curl_easy_init(); o.clear(); curl_easy_setopt(c, CURLOPT_URL, url.c_str()); curl_easy_setopt(c, CURLOPT_RANGE, range.c_str()); curl_easy_setopt(c, CURLOPT_USERAGENT, "Mozilla/5.0 (X11; Linux x86_64)"); curl_easy_setopt(c, CURLOPT_FOLLOWLOCATION, 1L); curl_easy_setopt(c, CURLOPT_NOSIGNAL, 1L);
            curl_easy_setopt(c, CURLOPT_CONNECTTIMEOUT, 20L);
            for (const char *f : {"/etc/ssl/certs/ca-certificates.crt", "/etc/pki/tls/certs/ca-bundle.crt", "/etc/ssl/ca-bundle.pem", "/etc/ssl/cert.pem"}) if (!access(f, R_OK)) { curl_easy_setopt(c, CURLOPT_CAINFO, f); break; }   // each system keeps them elsewhere
            curl_easy_setopt(c, CURLOPT_LOW_SPEED_LIMIT, 1000L); curl_easy_setopt(c, CURLOPT_LOW_SPEED_TIME, 20L); curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, take); curl_easy_setopt(c, CURLOPT_WRITEDATA, (void *)&o);
            if (curl_easy_perform(c) == CURLE_OK && curl_easy_getinfo(c, CURLINFO_RESPONSE_CODE, &code) == CURLE_OK && code == 206) break; o.clear(); curl_easy_cleanup(c); c = nullptr; sleep(1 << std::min(t, 4)); }
        return o; }
#endif
    S read(uint64_t at, size_t n) { if (n < 1 << 16) return get(at, n); S o; while (o.size() < n) { const uint64_t a = at + o.size(); auto b = block(a / B); if (b->size() <= a % B) return o; o.append(*b, a % B, n - o.size()); } return o; }
};

struct Image {
    Remote far; uint64_t base = 0;
    int fd; S auth, main; uint64_t size = 0; uint32_t seg = 0, per = 0, sum = 0; char how = 0; std::map<S, S> fields;
    struct Cluster { uint64_t at; S mac; }; std::vector<Cluster> clusters; struct Seg { uint64_t at; uint32_t plain, stored; S mac, sum; }; std::vector<Seg> segs; std::vector<S> ckeys;
    S read(uint64_t at, size_t n) { if (!far.url.empty()) { S o = far.read(at, n); if (o.size() < n) { if (size) o.resize(n); else die("the image cannot be read from there"); } return o; } S o(n, 0); for (size_t d = 0; d < n;) { const ssize_t r = pread(fd, o.data() + d, n - d, base + at + d); if (r <= 0) die("the image ends early"); d += r; } return o; }
    uint64_t body = 0;
    explicit Image(const char *f) { const char *at = strrchr(f, '@'); const S name = at ? S(f, at) : S(f); if (at) base = strtoull(at + 1, nullptr, 10); fd = -1; if (!strncmp(f, "https://", 8)) { curl_global_init(CURL_GLOBAL_DEFAULT); far.url = name; far.base = base; } else fd = open(name.c_str(), O_RDONLY | O_CLOEXEC); if (fd < 0 && far.url.empty()) die(S("cannot open ") + f); const S h = read(0, 12); if (h.compare(0, 4, "AEA1") || (num<uint32_t>(h, 4) & 0xffffff) != 1) die("this is not an encrypted disk image as in Apple's firmware");
        auth = read(12, num<uint32_t>(h, 8)); body = 12 + auth.size(); for (size_t i = 0; i + 4 < auth.size();) { const uint32_t n = num<uint32_t>(auth, i); if (n < 5 || i + n > auth.size()) break; const S e = auth.substr(i + 4, n - 4); const size_t z = e.find('\0'); if (z != e.npos) fields[e.substr(0, z)] = e.substr(z + 1); i += n; } }
    S unwrap(const char *pem) {                                         // the image's key, with the private key that Apple serves
#ifndef _WIN32
        FILE *f = fopen(pem, "r"); EVP_PKEY *k = f ? PEM_read_PrivateKey(f, nullptr, nullptr, nullptr) : nullptr; if (!k) die("the key file cannot be read"); fclose(f);
#endif
        const S &r = fields["com.apple.wkms.fcs-response"];
        auto field = [&](const S &k) { S v = between(r, "\"" + k + "\":", ","); return unbase64(between(v, "\"", "\"")); }; const S enc = field("enc-request"), wrapped = field("wrapped-key"); 
#ifdef _WIN32
        S o = hpke_open(pem, enc, wrapped); if (o.size() != 32) die("the key does not belong to this image");
#else
        OSSL_HPKE_SUITE s = {OSSL_HPKE_KEM_ID_P256, OSSL_HPKE_KDF_ID_HKDF_SHA256, OSSL_HPKE_AEAD_ID_AES_GCM_256};
        OSSL_HPKE_CTX *c = OSSL_HPKE_CTX_new(OSSL_HPKE_MODE_BASE, s, OSSL_HPKE_ROLE_RECEIVER, nullptr, nullptr); S o(wrapped.size(), 0); size_t n = o.size();
        if (OSSL_HPKE_decap(c, (const U *)enc.data(), enc.size(), k, nullptr, 0) != 1 || OSSL_HPKE_open(c, (U *)o.data(), &n, nullptr, 0, (const U *)wrapped.data(), wrapped.size()) != 1 || n != 32) die("the key does not belong to this image");
#endif
        o.resize(32); return o; }
    void open_with(const S &key) {
        const S head = read(0, 12), salt = read(body, 32), root = read(body + 32, 112); main = hkdf(key, salt, "AEA_AMK" + head.substr(4, 4), 32); const S rk = hkdf(main, "", "AEA_RHEK", 80), first = root.substr(80, 32);
        if (mac(rk, first + auth, root.substr(32, 48)) != root.substr(0, 32)) die("wrong key, or the image is damaged"); const S h = ctr(rk, root.substr(32, 48)); size = num<uint64_t>(h, 0); seg = num<uint32_t>(h, 16); per = num<uint32_t>(h, 20); how = h[24]; sum = h[25] == 2 ? 32 : h[25] == 1 ? 8 : 0;
        // where each segment is stands in its cluster's header: read them all once (some thousand)
        uint64_t at = body + 144; S want = first; const uint32_t hs = 8 + sum;
        for (uint32_t c = 0; uint64_t(c) * per * seg < size; c++) { const S b = read(at, (hs + 32) * per + 32), ck = hkdf(main, "", "AEA_CK" + le(c, 4), 32), hk = hkdf(ck, "", "AEA_CHEK", 80), eh = b.substr(0, hs * per); if (mac(hk, b.substr(hs * per), eh) != want) die("cluster " + std::to_string(c) + " is damaged");
            const S p = ctr(hk, eh); want = b.substr(hs * per, 32); at += b.size(); ckeys.push_back(ck); for (uint32_t i = 0; i < per; i++) { Seg s{at, num<uint32_t>(p, i * hs), num<uint32_t>(p, i * hs + 4), b.substr(hs * per + 32 + 32 * i, 32), {}}; at += s.plain ? s.stored : 0; segs.push_back(s); } } }
    S segment(size_t i) {
        const Seg &s = segs[i]; const S e = read(s.at, s.stored), k = hkdf(ckeys[i / per], "", "AEA_SK" + le(i % per, 4), 80); if (mac(k, "", e) != s.mac) return {}; S d = ctr(k, e); if (s.plain == s.stored || how == '-') return d;
        S o(s.plain, 0); size_t n = 0; if (how == 'e') n = lzfse_decode_buffer((U *)o.data(), o.size(), (const U *)d.data(), d.size(), nullptr); else if (how == 'z') { z_stream z{}; inflateInit2(&z, -15); z.next_in = (U *)d.data(); z.avail_in = d.size(); z.next_out = (U *)o.data(); z.avail_out = o.size(); inflate(&z, Z_FINISH); n = z.total_out; inflateEnd(&z); }
        return n == s.plain ? o : S(); }
};
