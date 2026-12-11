#include "assets/TextureLoader.h"
#include "core/Logger.h"
#include <cstring>
#include <cstdlib>
#include <cmath>
#include <string>

namespace terra {
namespace {
struct BitReader {
    const uint8_t* p; size_t size; size_t pos = 0; uint32_t buf = 0; int cnt = 0; bool err = false;
    int bit() {
        if (cnt == 0) {
            if (pos >= size) { err = true; return 0; }
            buf = p[pos++]; cnt = 8;
        }
        int b = buf & 1u; buf >>= 1; --cnt; return b;
    }
    uint32_t bits(int n) {
        uint32_t v = 0;
        for (int i = 0; i < n; ++i) v |= static_cast<uint32_t>(bit()) << i;
        return v;
    }
    void align() { cnt = 0; }
};

struct Huff { uint16_t count[16]; uint16_t symbol[288]; };

bool buildHuff(Huff& h, const uint8_t* lengths, int n) {
    for (int i = 0; i < 16; ++i) h.count[i] = 0;
    for (int i = 0; i < n; ++i) h.count[lengths[i]]++;
    if (h.count[0] == n) return true;
    int left = 1;
    for (int len = 1; len <= 15; ++len) {
        left <<= 1;
        left -= h.count[len];
        if (left < 0) return false;
    }
    uint16_t offs[16];
    offs[0] = 0; offs[1] = 0;
    for (int len = 1; len < 15; ++len) offs[len + 1] = offs[len] + h.count[len];
    for (int s = 0; s < n; ++s) if (lengths[s]) h.symbol[offs[lengths[s]]++] = static_cast<uint16_t>(s);
    return true;
}

int decodeSym(BitReader& br, const Huff& h) {
    int code = 0, first = 0, index = 0;
    for (int len = 1; len <= 15; ++len) {
        code |= br.bit();
        if (br.err) return -1;
        int count = h.count[len];
        if (code - count < first) return h.symbol[index + (code - first)];
        index += count; first += count; first <<= 1; code <<= 1;
    }
    return -1;
}

bool inflateRaw(const uint8_t* src, size_t srcSize, std::vector<uint8_t>& out) {
    static const uint16_t lbase[29] = {3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258};
    static const uint16_t lext[29] = {0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0};
    static const uint16_t dbase[30] = {1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577};
    static const uint16_t dext[30] = {0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13};
    static const uint8_t clorder[19] = {16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15};
    BitReader br{src, srcSize};
    for (;;) {
        int final = br.bit();
        int type = br.bits(2);
        if (br.err) return false;
        if (type == 0) {
            br.align();
            if (br.pos + 4 > srcSize) return false;
            uint16_t len = static_cast<uint16_t>(src[br.pos] | (src[br.pos + 1] << 8));
            br.pos += 4;
            if (br.pos + len > srcSize) return false;
            out.insert(out.end(), src + br.pos, src + br.pos + len);
            br.pos += len;
        } else if (type == 1 || type == 2) {
            Huff lit, dist;
            uint8_t lengths[320];
            if (type == 1) {
                for (int i = 0; i < 144; ++i) lengths[i] = 8;
                for (int i = 144; i < 256; ++i) lengths[i] = 9;
                for (int i = 256; i < 280; ++i) lengths[i] = 7;
                for (int i = 280; i < 288; ++i) lengths[i] = 8;
                if (!buildHuff(lit, lengths, 288)) return false;
                for (int i = 0; i < 30; ++i) lengths[i] = 5;
                if (!buildHuff(dist, lengths, 30)) return false;
            } else {
                int hlit = br.bits(5) + 257;
                int hdist = br.bits(5) + 1;
                int hclen = br.bits(4) + 4;
                uint8_t cl[19];
                std::memset(cl, 0, sizeof(cl));
                for (int i = 0; i < hclen; ++i) cl[clorder[i]] = static_cast<uint8_t>(br.bits(3));
                Huff clh;
                if (!buildHuff(clh, cl, 19)) return false;
                std::memset(lengths, 0, sizeof(lengths));
                int i = 0;
                while (i < hlit + hdist) {
                    int s = decodeSym(br, clh);
                    if (s < 0) return false;
                    if (s < 16) lengths[i++] = static_cast<uint8_t>(s);
                    else if (s == 16) {
                        if (i == 0) return false;
                        uint8_t prev = lengths[i - 1];
                        int rep = 3 + br.bits(2);
                        while (rep-- && i < hlit + hdist) lengths[i++] = prev;
                    } else if (s == 17) {
                        int rep = 3 + br.bits(3);
                        while (rep-- && i < hlit + hdist) lengths[i++] = 0;
                    } else {
                        int rep = 11 + br.bits(7);
                        while (rep-- && i < hlit + hdist) lengths[i++] = 0;
                    }
                }
                if (br.err) return false;
                if (!buildHuff(lit, lengths, hlit)) return false;
                if (!buildHuff(dist, lengths + hlit, hdist)) return false;
            }
            for (;;) {
                int s = decodeSym(br, lit);
                if (s < 0) return false;
                if (s < 256) out.push_back(static_cast<uint8_t>(s));
                else if (s == 256) break;
                else {
                    int si = s - 257;
                    if (si >= 29) return false;
                    int len = lbase[si] + br.bits(lext[si]);
                    int ds = decodeSym(br, dist);
                    if (ds < 0 || ds >= 30) return false;
                    size_t d = dbase[ds] + br.bits(dext[ds]);
                    if (d > out.size()) return false;
                    size_t start = out.size() - d;
                    for (int k = 0; k < len; ++k) out.push_back(out[start + k]);
                }
            }
        } else return false;
        if (final) break;
    }
    return !br.err;
}

int paeth(int a, int b, int c) {
    int p = a + b - c;
    int pa = std::abs(p - a), pb = std::abs(p - b), pc = std::abs(p - c);
    if (pa <= pb && pa <= pc) return a;
    if (pb <= pc) return b;
    return c;
}

uint32_t rd32(const uint8_t* p) { return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | uint32_t(p[3]); }

void setTextureParams(bool srgb, bool mipmaps) {
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, mipmaps ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    const char* ext = reinterpret_cast<const char*>(glGetString(GL_EXTENSIONS));
    if (ext && std::strstr(ext, "GL_EXT_texture_filter_anisotropic")) {
        float maxv = 1.0f;
        glGetFloatv(0x84FF, &maxv);
        glTexParameterf(GL_TEXTURE_2D, 0x84FE, maxv < 8.0f ? maxv : 8.0f);
    }
    (void)srgb;
}
}

bool TextureLoader::readAsset(AAssetManager* mgr, const char* path, std::vector<uint8_t>& out) {
    if (!mgr || !path) return false;
    AAsset* a = AAssetManager_open(mgr, path, AASSET_MODE_BUFFER);
    if (!a) { LOGW("Asset topilmadi: %s", path); return false; }
    off_t len = AAsset_getLength(a);
    out.resize(static_cast<size_t>(len));
    size_t rd = 0;
    while (rd < out.size()) {
        int r = AAsset_read(a, out.data() + rd, out.size() - rd);
        if (r <= 0) break;
        rd += static_cast<size_t>(r);
    }
    AAsset_close(a);
    out.resize(rd);
    return rd > 0;
}

bool TextureLoader::decodePNG(const uint8_t* data, size_t size, std::vector<uint8_t>& rgba, int& w, int& h) {
    static const uint8_t sig[8] = {137, 80, 78, 71, 13, 10, 26, 10};
    if (size < 8 || std::memcmp(data, sig, 8) != 0) return false;
    size_t pos = 8;
    int width = 0, height = 0, depth = 0, ctype = 0, interlace = 0;
    std::vector<uint8_t> idat, plte, trns;
    while (pos + 8 <= size) {
        uint32_t len = rd32(data + pos);
        uint32_t type = rd32(data + pos + 4);
        const uint8_t* body = data + pos + 8;
        if (pos + 12 + len > size) break;
        if (type == 0x49484452) {
            width = static_cast<int>(rd32(body));
            height = static_cast<int>(rd32(body + 4));
            depth = body[8]; ctype = body[9]; interlace = body[12];
        } else if (type == 0x49444154) {
            idat.insert(idat.end(), body, body + len);
        } else if (type == 0x504C5445) {
            plte.assign(body, body + len);
        } else if (type == 0x74524E53) {
            trns.assign(body, body + len);
        } else if (type == 0x49454E44) break;
        pos += 12 + len;
    }
    if (width <= 0 || height <= 0 || depth != 8 || interlace != 0) {
        LOGW("PNG qo'llab-quvvatlanmaydi (depth=%d interlace=%d)", depth, interlace);
        return false;
    }
    int ch = ctype == 0 ? 1 : ctype == 2 ? 3 : ctype == 3 ? 1 : ctype == 4 ? 2 : ctype == 6 ? 4 : 0;
    if (!ch) { LOGW("PNG color type %d qo'llab-quvvatlanmaydi", ctype); return false; }
    if (idat.size() < 3) return false;
    std::vector<uint8_t> raw;
    raw.reserve(static_cast<size_t>(width) * height * ch + height);
    if (!inflateRaw(idat.data() + 2, idat.size() - 2, raw)) { LOGE("PNG inflate xatosi"); return false; }
    size_t stride = static_cast<size_t>(width) * ch;
    if (raw.size() < (stride + 1) * height) { LOGE("PNG ma'lumoti yetarli emas"); return false; }
    std::vector<uint8_t> img(stride * height);
    const uint8_t* prev = nullptr;
    for (int y = 0; y < height; ++y) {
        const uint8_t* src = raw.data() + y * (stride + 1);
        uint8_t filter = src[0];
        const uint8_t* line = src + 1;
        uint8_t* dst = img.data() + y * stride;
        for (size_t x = 0; x < stride; ++x) {
            int a = x >= static_cast<size_t>(ch) ? dst[x - ch] : 0;
            int b = prev ? prev[x] : 0;
            int c = (prev && x >= static_cast<size_t>(ch)) ? prev[x - ch] : 0;
            int v = line[x];
            switch (filter) {
                case 0: break;
                case 1: v += a; break;
                case 2: v += b; break;
                case 3: v += (a + b) / 2; break;
                case 4: v += paeth(a, b, c); break;
                default: return false;
            }
            dst[x] = static_cast<uint8_t>(v & 0xFF);
        }
        prev = dst;
    }
    rgba.resize(static_cast<size_t>(width) * height * 4);
    for (int i = 0; i < width * height; ++i) {
        uint8_t r, g, b, al = 255;
        if (ctype == 0) { r = g = b = img[i]; }
        else if (ctype == 2) { r = img[i * 3]; g = img[i * 3 + 1]; b = img[i * 3 + 2]; }
        else if (ctype == 4) { r = g = b = img[i * 2]; al = img[i * 2 + 1]; }
        else if (ctype == 6) { r = img[i * 4]; g = img[i * 4 + 1]; b = img[i * 4 + 2]; al = img[i * 4 + 3]; }
        else {
            int idx = img[i];
            if (idx * 3 + 2 >= static_cast<int>(plte.size())) return false;
            r = plte[idx * 3]; g = plte[idx * 3 + 1]; b = plte[idx * 3 + 2];
            if (idx < static_cast<int>(trns.size())) al = trns[idx];
        }
        rgba[i * 4] = r; rgba[i * 4 + 1] = g; rgba[i * 4 + 2] = b; rgba[i * 4 + 3] = al;
    }
    w = width; h = height;
    return true;
}

bool TextureLoader::decodeTGA(const uint8_t* d, size_t size, std::vector<uint8_t>& rgba, int& w, int& h) {
    if (size < 18) return false;
    int idLen = d[0], type = d[2];
    if (type != 2 && type != 10) return false;
    w = d[12] | (d[13] << 8);
    h = d[14] | (d[15] << 8);
    int bpp = d[16];
    if (w <= 0 || h <= 0 || (bpp != 24 && bpp != 32)) return false;
    int nc = bpp / 8;
    size_t pos = 18 + idLen;
    size_t count = static_cast<size_t>(w) * h;
    std::vector<uint8_t> px(count * nc);
    if (type == 2) {
        if (pos + count * nc > size) return false;
        std::memcpy(px.data(), d + pos, count * nc);
    } else {
        size_t i = 0;
        while (i < count) {
            if (pos >= size) return false;
            uint8_t packet = d[pos++];
            int n = (packet & 0x7F) + 1;
            if (packet & 0x80) {
                if (pos + nc > size) return false;
                for (int k = 0; k < n && i < count; ++k, ++i)
                    for (int c = 0; c < nc; ++c) px[i * nc + c] = d[pos + c];
                pos += nc;
            } else {
                if (pos + static_cast<size_t>(n) * nc > size) return false;
                for (int k = 0; k < n && i < count; ++k, ++i) {
                    for (int c = 0; c < nc; ++c) px[i * nc + c] = d[pos + c];
                    pos += nc;
                }
            }
        }
    }
    bool topOrigin = (d[17] & 0x20) != 0;
    rgba.resize(count * 4);
    for (int y = 0; y < h; ++y) {
        int sy = topOrigin ? y : (h - 1 - y);
        for (int x = 0; x < w; ++x) {
            size_t s = (static_cast<size_t>(sy) * w + x) * nc;
            size_t o = (static_cast<size_t>(y) * w + x) * 4;
            rgba[o] = px[s + 2];
            rgba[o + 1] = px[s + 1];
            rgba[o + 2] = px[s + 0];
            rgba[o + 3] = nc == 4 ? px[s + 3] : 255;
        }
    }
    return true;
}

Texture TextureLoader::upload(int w, int h, const uint8_t* rgba, bool srgb, bool mipmaps) {
    Texture t;
    if (w <= 0 || h <= 0 || !rgba) return t;
    glGenTextures(1, &t.id);
    glBindTexture(GL_TEXTURE_2D, t.id);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glTexImage2D(GL_TEXTURE_2D, 0, srgb ? GL_SRGB8_ALPHA8 : GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    if (mipmaps) glGenerateMipmap(GL_TEXTURE_2D);
    setTextureParams(srgb, mipmaps);
    glBindTexture(GL_TEXTURE_2D, 0);
    t.width = w; t.height = h; t.srgb = srgb;
    return t;
}

Texture TextureLoader::loadFromMemory(const uint8_t* data, size_t size, bool srgb) {
    std::vector<uint8_t> rgba;
    int w = 0, h = 0;
    if (decodePNG(data, size, rgba, w, h) || decodeTGA(data, size, rgba, w, h))
        return upload(w, h, rgba.data(), srgb, true);
    LOGW("Rasm dekod qilinmadi (%zu bayt)", size);
    return Texture{};
}

Texture TextureLoader::loadFromAssets(AAssetManager* mgr, const char* path, bool srgb) {
    std::vector<uint8_t> buf;
    if (!readAsset(mgr, path, buf)) return Texture{};
    Texture t = loadFromMemory(buf.data(), buf.size(), srgb);
    if (t.id) LOGI("Tekstura yuklandi: %s (%dx%d)", path, t.width, t.height);
    return t;
}

Texture TextureLoader::procedural(int kind, int size) {
    if (size < 1) size = 1;
    std::vector<uint8_t> px(static_cast<size_t>(size) * size * 4);
    auto hash = [](int x, int y) {
        uint32_t n = static_cast<uint32_t>(x * 374761393 + y * 668265263);
        n = (n ^ (n >> 13)) * 1274126177u;
        return static_cast<float>((n ^ (n >> 16)) & 0xFFFF) / 65535.0f;
    };
    auto height = [&](int x, int y) {
        float fx = static_cast<float>(x) / size, fy = static_cast<float>(y) / size;
        return 0.5f * std::sin(fx * 40.0f) * std::cos(fy * 40.0f) + 0.5f * hash(x / 4, y / 4);
    };
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            size_t o = (static_cast<size_t>(y) * size + x) * 4;
            uint8_t r = 255, g = 255, b = 255, a = 255;
            if (kind == 0) {
                int c = ((x / (size / 8 > 0 ? size / 8 : 1)) + (y / (size / 8 > 0 ? size / 8 : 1))) & 1;
                float n = 0.9f + 0.1f * hash(x, y);
                int v = static_cast<int>((c ? 205.0f : 90.0f) * n);
                r = static_cast<uint8_t>(v);
                g = static_cast<uint8_t>(v);
                b = static_cast<uint8_t>(v + (c ? 10 : 0));
            } else if (kind == 1) {
                float hl = height(x - 1, y), hr = height(x + 1, y);
                float hd = height(x, y - 1), hu = height(x, y + 1);
                float nx = (hl - hr) * 2.0f, ny = (hd - hu) * 2.0f, nz = 1.0f;
                float inv = 1.0f / std::sqrt(nx * nx + ny * ny + nz * nz);
                r = static_cast<uint8_t>((nx * inv * 0.5f + 0.5f) * 255.0f);
                g = static_cast<uint8_t>((ny * inv * 0.5f + 0.5f) * 255.0f);
                b = static_cast<uint8_t>((nz * inv * 0.5f + 0.5f) * 255.0f);
            } else if (kind == 3) {
                r = 128; g = 128; b = 255;
            }
            px[o] = r; px[o + 1] = g; px[o + 2] = b; px[o + 3] = a;
        }
    }
    return upload(size, size, px.data(), kind == 0, true);
}

void TextureLoader::destroy(Texture& t) {
    if (t.id) { glDeleteTextures(1, &t.id); t.id = 0; }
    t.width = t.height = 0;
}
}
