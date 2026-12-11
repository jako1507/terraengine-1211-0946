#include "assets/ModelLoader.h"
#include "core/Logger.h"
#include <cstring>
#include <cstdlib>
#include <cmath>
#include <unordered_map>

namespace terra {
namespace {
struct JValue {
    enum Type { Null, Bool, Num, Str, Arr, Obj } type = Null;
    double num = 0.0;
    bool b = false;
    std::string str;
    std::vector<JValue> arr;
    std::vector<std::pair<std::string, JValue>> obj;
    const JValue* find(const char* k) const {
        for (auto& kv : obj) if (kv.first == k) return &kv.second;
        return nullptr;
    }
    double f(double d) const { return type == Num ? num : d; }
    int i(int d) const { return type == Num ? static_cast<int>(num) : d; }
    const char* s(const char* d) const { return type == Str ? str.c_str() : d; }
};

struct JParser {
    const char* p;
    const char* end;
    bool ok = true;
    void ws() { while (p < end && (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r')) ++p; }
    bool lit(const char* s) {
        size_t n = std::strlen(s);
        if (static_cast<size_t>(end - p) >= n && std::memcmp(p, s, n) == 0) { p += n; return true; }
        return false;
    }
    std::string parseString() {
        std::string out;
        if (p >= end || *p != '"') { ok = false; return out; }
        ++p;
        while (p < end && *p != '"') {
            char c = *p++;
            if (c == '\\' && p < end) {
                char e = *p++;
                switch (e) {
                    case 'n': out += '\n'; break;
                    case 't': out += '\t'; break;
                    case 'r': out += '\r'; break;
                    case 'u': {
                        if (end - p >= 4) {
                            char hex[5] = {p[0], p[1], p[2], p[3], 0};
                            p += 4;
                            unsigned cp = static_cast<unsigned>(std::strtoul(hex, nullptr, 16));
                            if (cp < 0x80) out += static_cast<char>(cp);
                            else if (cp < 0x800) {
                                out += static_cast<char>(0xC0 | (cp >> 6));
                                out += static_cast<char>(0x80 | (cp & 0x3F));
                            } else {
                                out += static_cast<char>(0xE0 | (cp >> 12));
                                out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
                                out += static_cast<char>(0x80 | (cp & 0x3F));
                            }
                        }
                        break;
                    }
                    default: out += e; break;
                }
            } else out += c;
        }
        if (p < end) ++p; else ok = false;
        return out;
    }
    JValue parse() {
        ws();
        JValue v;
        if (p >= end) { ok = false; return v; }
        char c = *p;
        if (c == '{') {
            ++p; v.type = JValue::Obj; ws();
            if (p < end && *p == '}') { ++p; return v; }
            while (p < end && ok) {
                ws();
                std::string key = parseString();
                ws();
                if (p < end && *p == ':') ++p; else { ok = false; break; }
                JValue val = parse();
                v.obj.emplace_back(std::move(key), std::move(val));
                ws();
                if (p < end && *p == ',') { ++p; continue; }
                if (p < end && *p == '}') { ++p; break; }
                ok = false; break;
            }
        } else if (c == '[') {
            ++p; v.type = JValue::Arr; ws();
            if (p < end && *p == ']') { ++p; return v; }
            while (p < end && ok) {
                v.arr.push_back(parse());
                ws();
                if (p < end && *p == ',') { ++p; continue; }
                if (p < end && *p == ']') { ++p; break; }
                ok = false; break;
            }
        } else if (c == '"') {
            v.type = JValue::Str;
            v.str = parseString();
        } else if (lit("true")) { v.type = JValue::Bool; v.b = true; }
        else if (lit("false")) { v.type = JValue::Bool; v.b = false; }
        else if (lit("null")) { v.type = JValue::Null; }
        else {
            char* next = nullptr;
            double d = std::strtod(p, &next);
            if (next && next != p) { v.type = JValue::Num; v.num = d; p = next; }
            else ok = false;
        }
        return v;
    }
};

bool base64Decode(const char* src, size_t len, std::vector<uint8_t>& out) {
    auto val = [](char c) -> int {
        if (c >= 'A' && c <= 'Z') return c - 'A';
        if (c >= 'a' && c <= 'z') return c - 'a' + 26;
        if (c >= '0' && c <= '9') return c - '0' + 52;
        if (c == '+') return 62;
        if (c == '/') return 63;
        return -1;
    };
    out.clear();
    int buf = 0, bits = 0;
    for (size_t i = 0; i < len; ++i) {
        int v = val(src[i]);
        if (v < 0) continue;
        buf = (buf << 6) | v;
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            out.push_back(static_cast<uint8_t>((buf >> bits) & 0xFF));
        }
    }
    return !out.empty();
}

struct AccView {
    const uint8_t* data = nullptr;
    int count = 0, comps = 0, compType = 5126, stride = 0;
    bool normalized = false;
};

int compSize(int t) { return t == 5126 || t == 5125 ? 4 : t == 5123 || t == 5122 ? 2 : 1; }

AccView getAccessor(const JValue& root, const std::vector<std::vector<uint8_t>>& buffers, int idx) {
    AccView a;
    const JValue* accs = root.find("accessors");
    if (!accs || idx < 0 || idx >= static_cast<int>(accs->arr.size())) return a;
    const JValue& acc = accs->arr[idx];
    const char* type = acc.find("type") ? acc.find("type")->s("SCALAR") : "SCALAR";
    a.comps = std::strcmp(type, "VEC2") == 0 ? 2 : std::strcmp(type, "VEC3") == 0 ? 3 :
              std::strcmp(type, "VEC4") == 0 ? 4 : std::strcmp(type, "MAT4") == 0 ? 16 : 1;
    a.count = acc.find("count") ? acc.find("count")->i(0) : 0;
    a.compType = acc.find("componentType") ? acc.find("componentType")->i(5126) : 5126;
    const JValue* nrm = acc.find("normalized");
    a.normalized = nrm && nrm->type == JValue::Bool && nrm->b;
    int bvIdx = acc.find("bufferView") ? acc.find("bufferView")->i(-1) : -1;
    int accOff = acc.find("byteOffset") ? acc.find("byteOffset")->i(0) : 0;
    const JValue* views = root.find("bufferViews");
    if (bvIdx < 0 || !views || bvIdx >= static_cast<int>(views->arr.size())) return a;
    const JValue& view = views->arr[bvIdx];
    int bufIdx = view.find("buffer") ? view.find("buffer")->i(0) : 0;
    int viewOff = view.find("byteOffset") ? view.find("byteOffset")->i(0) : 0;
    int viewLen = view.find("byteLength") ? view.find("byteLength")->i(0) : 0;
    a.stride = view.find("byteStride") ? view.find("byteStride")->i(0) : 0;
    if (a.stride == 0) a.stride = a.comps * compSize(a.compType);
    if (bufIdx < 0 || bufIdx >= static_cast<int>(buffers.size())) return a;
    const std::vector<uint8_t>& buf = buffers[bufIdx];
    if (viewOff + accOff + a.stride * (a.count > 0 ? a.count - 1 : 0) + a.comps * compSize(a.compType) > static_cast<int>(buf.size()) || viewLen <= 0)
        return a;
    a.data = buf.data() + viewOff + accOff;
    return a;
}

float readComp(const AccView& a, int i, int c) {
    if (!a.data || i >= a.count || c >= a.comps) return 0.0f;
    const uint8_t* p = a.data + static_cast<size_t>(i) * a.stride + static_cast<size_t>(c) * compSize(a.compType);
    switch (a.compType) {
        case 5126: { float f; std::memcpy(&f, p, 4); return f; }
        case 5125: { uint32_t v; std::memcpy(&v, p, 4); return static_cast<float>(v); }
        case 5123: { uint16_t v; std::memcpy(&v, p, 2); return a.normalized ? v / 65535.0f : static_cast<float>(v); }
        case 5122: { int16_t v; std::memcpy(&v, p, 2); return a.normalized ? v / 32767.0f : static_cast<float>(v); }
        case 5121: { uint8_t v = *p; return a.normalized ? v / 255.0f : static_cast<float>(v); }
        case 5120: { int8_t v = static_cast<int8_t>(*p); return a.normalized ? v / 127.0f : static_cast<float>(v); }
        default: return 0.0f;
    }
}

Texture loadGLTFImage(AAssetManager* mgr, const JValue& root, const std::vector<std::vector<uint8_t>>& buffers,
                      int texIndex, const std::string& baseDir, bool srgb) {
    Texture t;
    const JValue* textures = root.find("textures");
    if (!textures || texIndex < 0 || texIndex >= static_cast<int>(textures->arr.size())) return t;
    int src = textures->arr[texIndex].find("source") ? textures->arr[texIndex].find("source")->i(-1) : -1;
    const JValue* images = root.find("images");
    if (!images || src < 0 || src >= static_cast<int>(images->arr.size())) return t;
    const JValue& img = images->arr[src];
    const JValue* uri = img.find("uri");
    if (uri && uri->type == JValue::Str) {
        const std::string& u = uri->str;
        if (u.rfind("data:", 0) == 0) {
            size_t comma = u.find(',');
            if (comma != std::string::npos) {
                std::vector<uint8_t> bin;
                if (base64Decode(u.c_str() + comma + 1, u.size() - comma - 1, bin))
                    return TextureLoader::loadFromMemory(bin.data(), bin.size(), srgb);
            }
            return t;
        }
        std::string path = baseDir.empty() ? u : baseDir + "/" + u;
        return TextureLoader::loadFromAssets(mgr, path.c_str(), srgb);
    }
    int bvIdx = img.find("bufferView") ? img.find("bufferView")->i(-1) : -1;
    const JValue* views = root.find("bufferViews");
    if (bvIdx >= 0 && views && bvIdx < static_cast<int>(views->arr.size())) {
        const JValue& v = views->arr[bvIdx];
        int bi = v.find("buffer") ? v.find("buffer")->i(0) : 0;
        int off = v.find("byteOffset") ? v.find("byteOffset")->i(0) : 0;
        int len = v.find("byteLength") ? v.find("byteLength")->i(0) : 0;
        if (bi >= 0 && bi < static_cast<int>(buffers.size()) && off + len <= static_cast<int>(buffers[bi].size()))
            return TextureLoader::loadFromMemory(buffers[bi].data() + off, len, srgb);
    }
    return t;
}

Mat4 nodeLocal(const JValue& node) {
    const JValue* m = node.find("matrix");
    if (m && m->arr.size() == 16) {
        Mat4 r;
        for (int i = 0; i < 16; ++i) r.m[i] = static_cast<float>(m->arr[i].f(0.0));
        return r;
    }
    Vec3 t(0, 0, 0), s(1, 1, 1);
    Quat q;
    const JValue* tv = node.find("translation");
    if (tv && tv->arr.size() == 3) t = Vec3(static_cast<float>(tv->arr[0].f(0)), static_cast<float>(tv->arr[1].f(0)), static_cast<float>(tv->arr[2].f(0)));
    const JValue* sv = node.find("scale");
    if (sv && sv->arr.size() == 3) s = Vec3(static_cast<float>(sv->arr[0].f(1)), static_cast<float>(sv->arr[1].f(1)), static_cast<float>(sv->arr[2].f(1)));
    const JValue* rv = node.find("rotation");
    if (rv && rv->arr.size() == 4) q = Quat(static_cast<float>(rv->arr[0].f(0)), static_cast<float>(rv->arr[1].f(0)), static_cast<float>(rv->arr[2].f(0)), static_cast<float>(rv->arr[3].f(1)));
    return math::compose(t, q, s);
}

void buildPrimitive(const JValue& root, const std::vector<std::vector<uint8_t>>& buffers, const JValue& prim,
                    const Mat4& world, Model& out) {
    const JValue* attrs = prim.find("attributes");
    if (!attrs) return;
    const JValue* posA = attrs->find("POSITION");
    if (!posA) return;
    AccView pos = getAccessor(root, buffers, posA->i(-1));
    if (!pos.data || pos.count == 0) return;
    AccView nrm, uv, tan;
    const JValue* nA = attrs->find("NORMAL");
    const JValue* uA = attrs->find("TEXCOORD_0");
    const JValue* tA = attrs->find("TANGENT");
    if (nA) nrm = getAccessor(root, buffers, nA->i(-1));
    if (uA) uv = getAccessor(root, buffers, uA->i(-1));
    if (tA) tan = getAccessor(root, buffers, tA->i(-1));

    std::vector<Vertex> verts(pos.count);
    Mat3 nm = math::normalMatrix(world);
    for (int i = 0; i < pos.count; ++i) {
        Vertex v{};
        Vec3 p = transformPoint(world, Vec3(readComp(pos, i, 0), readComp(pos, i, 1), readComp(pos, i, 2)));
        v.px = p.x; v.py = p.y; v.pz = p.z;
        if (nrm.data) {
            Vec3 n = normalize(nm * Vec3(readComp(nrm, i, 0), readComp(nrm, i, 1), readComp(nrm, i, 2)));
            v.nx = n.x; v.ny = n.y; v.nz = n.z;
        }
        if (uv.data) { v.u = readComp(uv, i, 0); v.v = readComp(uv, i, 1); }
        if (tan.data) {
            Vec3 t = normalize(transformDir(world, Vec3(readComp(tan, i, 0), readComp(tan, i, 1), readComp(tan, i, 2))));
            v.tx = t.x; v.ty = t.y; v.tz = t.z; v.tw = readComp(tan, i, 3) < 0.0f ? -1.0f : 1.0f;
        }
        verts[i] = v;
    }
    std::vector<uint32_t> idx;
    const JValue* ia = prim.find("indices");
    if (ia) {
        AccView iv = getAccessor(root, buffers, ia->i(-1));
        if (iv.data) {
            idx.resize(iv.count);
            for (int i = 0; i < iv.count; ++i) idx[i] = static_cast<uint32_t>(readComp(iv, i, 0));
        }
    }
    if (idx.empty()) {
        idx.resize(verts.size());
        for (size_t i = 0; i < verts.size(); ++i) idx[i] = static_cast<uint32_t>(i);
    }
    if (idx.size() % 3) idx.resize(idx.size() - idx.size() % 3);
    if (!nrm.data) ModelLoader::computeNormals(verts, idx);
    if (!tan.data) ModelLoader::computeTangents(verts, idx);
    int matIdx = prim.find("material") ? prim.find("material")->i(0) : 0;
    Model part = ModelLoader::fromCPU(verts, idx, matIdx);
    for (auto& m : part.meshes) out.meshes.push_back(m);
}

void walkNodes(const JValue& root, const std::vector<std::vector<uint8_t>>& buffers, int nodeIdx,
               const Mat4& parent, Model& out) {
    const JValue* nodes = root.find("nodes");
    if (!nodes || nodeIdx < 0 || nodeIdx >= static_cast<int>(nodes->arr.size())) return;
    const JValue& node = nodes->arr[nodeIdx];
    Mat4 world = parent * nodeLocal(node);
    const JValue* meshIdx = node.find("mesh");
    const JValue* meshes = root.find("meshes");
    if (meshIdx && meshes && meshIdx->i(-1) >= 0 && meshIdx->i(-1) < static_cast<int>(meshes->arr.size())) {
        const JValue& mesh = meshes->arr[meshIdx->i(-1)];
        const JValue* prims = mesh.find("primitives");
        if (prims) for (const JValue& p : prims->arr) buildPrimitive(root, buffers, p, world, out);
    }
    const JValue* children = node.find("children");
    if (children) for (const JValue& c : children->arr) walkNodes(root, buffers, c.i(-1), world, out);
}
}

void ModelLoader::computeNormals(std::vector<Vertex>& v, const std::vector<uint32_t>& idx) {
    for (auto& x : v) { x.nx = x.ny = x.nz = 0.0f; }
    for (size_t i = 0; i + 2 < idx.size(); i += 3) {
        uint32_t a = idx[i], b = idx[i + 1], c = idx[i + 2];
        if (a >= v.size() || b >= v.size() || c >= v.size()) continue;
        Vec3 pa(v[a].px, v[a].py, v[a].pz), pb(v[b].px, v[b].py, v[b].pz), pc(v[c].px, v[c].py, v[c].pz);
        Vec3 n = cross(pb - pa, pc - pa);
        v[a].nx += n.x; v[a].ny += n.y; v[a].nz += n.z;
        v[b].nx += n.x; v[b].ny += n.y; v[b].nz += n.z;
        v[c].nx += n.x; v[c].ny += n.y; v[c].nz += n.z;
    }
    for (auto& x : v) {
        Vec3 n = normalize(Vec3(x.nx, x.ny, x.nz));
        if (lengthSq(n) < 1e-8f) n = Vec3(0, 1, 0);
        x.nx = n.x; x.ny = n.y; x.nz = n.z;
    }
}

void ModelLoader::computeTangents(std::vector<Vertex>& v, const std::vector<uint32_t>& idx) {
    std::vector<Vec3> tan(v.size(), Vec3(0, 0, 0)), bit(v.size(), Vec3(0, 0, 0));
    for (size_t i = 0; i + 2 < idx.size(); i += 3) {
        uint32_t i0 = idx[i], i1 = idx[i + 1], i2 = idx[i + 2];
        if (i0 >= v.size() || i1 >= v.size() || i2 >= v.size()) continue;
        Vec3 p0(v[i0].px, v[i0].py, v[i0].pz), p1(v[i1].px, v[i1].py, v[i1].pz), p2(v[i2].px, v[i2].py, v[i2].pz);
        float du1 = v[i1].u - v[i0].u, dv1 = v[i1].v - v[i0].v;
        float du2 = v[i2].u - v[i0].u, dv2 = v[i2].v - v[i0].v;
        float det = du1 * dv2 - du2 * dv1;
        float r = std::fabs(det) > 1e-10f ? 1.0f / det : 0.0f;
        Vec3 e1 = p1 - p0, e2 = p2 - p0;
        Vec3 t = (e1 * dv2 - e2 * dv1) * r;
        Vec3 b = (e2 * du1 - e1 * du2) * r;
        tan[i0] += t; tan[i1] += t; tan[i2] += t;
        bit[i0] += b; bit[i1] += b; bit[i2] += b;
    }
    for (size_t i = 0; i < v.size(); ++i) {
        Vec3 n(v[i].nx, v[i].ny, v[i].nz);
        Vec3 t = tan[i];
        t = normalize(t - n * dot(n, t));
        if (lengthSq(t) < 1e-8f) {
            Vec3 up = std::fabs(n.y) < 0.99f ? Vec3(0, 1, 0) : Vec3(1, 0, 0);
            t = normalize(cross(up, n));
        }
        float w = dot(cross(n, t), bit[i]) < 0.0f ? -1.0f : 1.0f;
        v[i].tx = t.x; v[i].ty = t.y; v[i].tz = t.z; v[i].tw = w;
    }
}

Model ModelLoader::fromCPU(const std::vector<Vertex>& verts, const std::vector<uint32_t>& idx, int materialIndex) {
    Model m;
    if (verts.empty() || idx.empty()) return m;
    Mesh mesh;
    mesh.indexCount = static_cast<int>(idx.size());
    mesh.material = materialIndex;
    glGenVertexArrays(1, &mesh.vao);
    glGenBuffers(1, &mesh.vbo);
    glGenBuffers(1, &mesh.ebo);
    glBindVertexArray(mesh.vao);
    glBindBuffer(GL_ARRAY_BUFFER, mesh.vbo);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(verts.size() * sizeof(Vertex)), verts.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, mesh.ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, static_cast<GLsizeiptr>(idx.size() * sizeof(uint32_t)), idx.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(0));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(12));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(24));
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(32));
    glBindVertexArray(0);
    for (const Vertex& v : verts) mesh.bounds.expand(Vec3(v.px, v.py, v.pz));
    m.meshes.push_back(mesh);
    m.materials.push_back(Material{});
    return m;
}

Model ModelLoader::makeCube() {
    const Vec3 n[6] = {{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}};
    const Vec3 u[6] = {{0,0,-1},{0,0,1},{1,0,0},{1,0,0},{1,0,0},{-1,0,0}};
    const Vec3 v[6] = {{0,1,0},{0,1,0},{0,0,-1},{0,0,1},{0,1,0},{0,1,0}};
    std::vector<Vertex> verts;
    std::vector<uint32_t> idx;
    for (int f = 0; f < 6; ++f) {
        Vec3 c = n[f] * 0.5f;
        Vec3 corners[4] = {c - u[f] * 0.5f - v[f] * 0.5f, c + u[f] * 0.5f - v[f] * 0.5f,
                           c + u[f] * 0.5f + v[f] * 0.5f, c - u[f] * 0.5f + v[f] * 0.5f};
        const float uvs[4][2] = {{0,0},{1,0},{1,1},{0,1}};
        uint32_t base = static_cast<uint32_t>(verts.size());
        for (int k = 0; k < 4; ++k) {
            Vertex vert{};
            vert.px = corners[k].x; vert.py = corners[k].y; vert.pz = corners[k].z;
            vert.nx = n[f].x; vert.ny = n[f].y; vert.nz = n[f].z;
            vert.u = uvs[k][0]; vert.v = uvs[k][1];
            vert.tx = u[f].x; vert.ty = u[f].y; vert.tz = u[f].z; vert.tw = 1.0f;
            verts.push_back(vert);
        }
        idx.insert(idx.end(), {base, base + 1, base + 2, base, base + 2, base + 3});
    }
    return fromCPU(verts, idx, 0);
}

Model ModelLoader::makeSphere(int rings, int segments) {
    if (rings < 3) rings = 3;
    if (segments < 3) segments = 3;
    std::vector<Vertex> verts;
    std::vector<uint32_t> idx;
    for (int i = 0; i <= rings; ++i) {
        float theta = static_cast<float>(i) * math::PI / rings;
        float st = std::sin(theta), ct = std::cos(theta);
        for (int j = 0; j <= segments; ++j) {
            float phi = static_cast<float>(j) * 2.0f * math::PI / segments;
            float sp = std::sin(phi), cp = std::cos(phi);
            Vertex v{};
            float nx = st * cp, ny = ct, nz = st * sp;
            v.px = nx * 0.5f; v.py = ny * 0.5f; v.pz = nz * 0.5f;
            v.nx = nx; v.ny = ny; v.nz = nz;
            v.u = static_cast<float>(j) / segments;
            v.v = static_cast<float>(i) / rings;
            v.tx = -sp; v.ty = 0.0f; v.tz = cp; v.tw = 1.0f;
            verts.push_back(v);
        }
    }
    for (int i = 0; i < rings; ++i) {
        for (int j = 0; j < segments; ++j) {
            uint32_t a = static_cast<uint32_t>(i * (segments + 1) + j);
            uint32_t b = a + segments + 1;
            idx.insert(idx.end(), {a, a + 1, b, a + 1, b + 1, b});
        }
    }
    return fromCPU(verts, idx, 0);
}

Model ModelLoader::loadGLTF(AAssetManager* mgr, const char* path) {
    Model out;
    std::vector<uint8_t> file;
    if (!TextureLoader::readAsset(mgr, path, file)) return out;
    std::string baseDir;
    std::string p(path);
    size_t slash = p.find_last_of('/');
    if (slash != std::string::npos) baseDir = p.substr(0, slash);

    std::vector<uint8_t> binChunk;
    JValue root;
    if (file.size() >= 12 && file[0] == 'g' && file[1] == 'l' && file[2] == 'T' && file[3] == 'F') {
        size_t pos = 12;
        while (pos + 8 <= file.size()) {
            uint32_t len = static_cast<uint32_t>(file[pos]) | (static_cast<uint32_t>(file[pos + 1]) << 8) |
                           (static_cast<uint32_t>(file[pos + 2]) << 16) | (static_cast<uint32_t>(file[pos + 3]) << 24);
            uint32_t type = static_cast<uint32_t>(file[pos + 4]) | (static_cast<uint32_t>(file[pos + 5]) << 8) |
                            (static_cast<uint32_t>(file[pos + 6]) << 16) | (static_cast<uint32_t>(file[pos + 7]) << 24);
            if (pos + 8 + len > file.size()) break;
            if (type == 0x4E4F534A) {
                JParser parser{reinterpret_cast<const char*>(file.data() + pos + 8),
                               reinterpret_cast<const char*>(file.data() + pos + 8 + len)};
                root = parser.parse();
            } else if (type == 0x004E4942) {
                binChunk.assign(file.begin() + pos + 8, file.begin() + pos + 8 + len);
            }
            pos += 8 + len;
        }
    } else {
        JParser parser{reinterpret_cast<const char*>(file.data()), reinterpret_cast<const char*>(file.data() + file.size())};
        root = parser.parse();
    }
    if (root.type != JValue::Obj) { LOGE("glTF JSON o'qilmadi: %s", path); return out; }

    std::vector<std::vector<uint8_t>> buffers;
    const JValue* bufs = root.find("buffers");
    if (bufs) {
        for (const JValue& b : bufs->arr) {
            std::vector<uint8_t> data;
            const JValue* uri = b.find("uri");
            if (!uri || uri->type != JValue::Str) data = binChunk;
            else if (uri->str.rfind("data:", 0) == 0) {
                size_t comma = uri->str.find(',');
                if (comma != std::string::npos)
                    base64Decode(uri->str.c_str() + comma + 1, uri->str.size() - comma - 1, data);
            } else {
                std::string bp = baseDir.empty() ? uri->str : baseDir + "/" + uri->str;
                TextureLoader::readAsset(mgr, bp.c_str(), data);
            }
            buffers.push_back(std::move(data));
        }
    }
    if (buffers.empty() && !binChunk.empty()) buffers.push_back(binChunk);

    const JValue* mats = root.find("materials");
    if (mats) {
        for (const JValue& jm : mats->arr) {
            Material mat;
            const JValue* pbr = jm.find("pbrMetallicRoughness");
            if (pbr) {
                const JValue* bc = pbr->find("baseColorFactor");
                if (bc && bc->arr.size() >= 3)
                    mat.baseColor = Vec3(static_cast<float>(bc->arr[0].f(1)), static_cast<float>(bc->arr[1].f(1)), static_cast<float>(bc->arr[2].f(1)));
                const JValue* mf = pbr->find("metallicFactor");
                if (mf) mat.metallic = static_cast<float>(mf->f(1.0));
                const JValue* rf = pbr->find("roughnessFactor");
                if (rf) mat.roughness = static_cast<float>(rf->f(1.0));
                const JValue* bct = pbr->find("baseColorTexture");
                if (bct) mat.albedo = loadGLTFImage(mgr, root, buffers, bct->find("index") ? bct->find("index")->i(-1) : -1, baseDir, true);
            }
            const JValue* em = jm.find("emissiveFactor");
            if (em && em->arr.size() >= 3)
                mat.emissive = Vec3(static_cast<float>(em->arr[0].f(0)), static_cast<float>(em->arr[1].f(0)), static_cast<float>(em->arr[2].f(0)));
            const JValue* nt = jm.find("normalTexture");
            if (nt) mat.normalMap = loadGLTFImage(mgr, root, buffers, nt->find("index") ? nt->find("index")->i(-1) : -1, baseDir, false);
            out.materials.push_back(mat);
        }
    }
    if (out.materials.empty()) out.materials.push_back(Material{});

    const JValue* scenes = root.find("scenes");
    int sceneIdx = root.find("scene") ? root.find("scene")->i(0) : 0;
    bool walked = false;
    if (scenes && sceneIdx >= 0 && sceneIdx < static_cast<int>(scenes->arr.size())) {
        const JValue* nodes = scenes->arr[sceneIdx].find("nodes");
        if (nodes) {
            for (const JValue& n : nodes->arr) { walkNodes(root, buffers, n.i(-1), Mat4(), out); walked = true; }
        }
    }
    if (!walked) {
        const JValue* meshes = root.find("meshes");
        if (meshes) for (const JValue& mesh : meshes->arr) {
            const JValue* prims = mesh.find("primitives");
            if (prims) for (const JValue& pr : prims->arr) buildPrimitive(root, buffers, pr, Mat4(), out);
        }
    }
    LOGI("glTF yuklandi: %s (%zu mesh, %zu material)", path, out.meshes.size(), out.materials.size());
    return out;
}

Model ModelLoader::loadOBJ(AAssetManager* mgr, const char* path) {
    Model out;
    std::vector<uint8_t> file;
    if (!TextureLoader::readAsset(mgr, path, file)) return out;
    file.push_back('\n');
    std::vector<Vec3> pos, nrm;
    std::vector<float> uvs;
    std::vector<Vertex> verts;
    std::vector<uint32_t> idx;
    std::unordered_map<uint64_t, uint32_t> cache;
    size_t i = 0;
    while (i < file.size()) {
        size_t lineStart = i;
        while (i < file.size() && file[i] != '\n') ++i;
        size_t lineEnd = i;
        if (i < file.size()) ++i;
        if (lineEnd - lineStart < 2) continue;
        const char* line = reinterpret_cast<const char*>(file.data() + lineStart);
        size_t len = lineEnd - lineStart;
        if (line[0] == '#') continue;
        auto parseFloats = [&](float* dst, int maxN) -> int {
            size_t k = 2;
            int n = 0;
            while (k < len && n < maxN) {
                while (k < len && (line[k] == ' ' || line[k] == '\t')) ++k;
                if (k >= len) break;
                char tmp[64];
                int c = 0;
                while (k < len && line[k] != ' ' && line[k] != '\t' && line[k] != '\r' && c < 63) tmp[c++] = line[k++];
                tmp[c] = 0;
                if (c == 0) break;
                dst[n++] = static_cast<float>(std::strtod(tmp, nullptr));
            }
            return n;
        };
        if (line[0] == 'v' && line[1] == ' ') {
            float f[3] = {0, 0, 0};
            parseFloats(f, 3);
            pos.emplace_back(f[0], f[1], f[2]);
        } else if (line[0] == 'v' && line[1] == 'n') {
            float f[3] = {0, 0, 0};
            parseFloats(f, 3);
            nrm.emplace_back(f[0], f[1], f[2]);
        } else if (line[0] == 'v' && line[1] == 't') {
            float f[2] = {0, 0};
            parseFloats(f, 2);
            uvs.push_back(f[0]); uvs.push_back(f[1]);
        } else if (line[0] == 'f' && line[1] == ' ') {
            std::vector<uint32_t> face;
            size_t k = 2;
            while (k < len) {
                while (k < len && (line[k] == ' ' || line[k] == '\t')) ++k;
                if (k >= len || line[k] == '\r') break;
                char tok[64];
                int c = 0;
                while (k < len && line[k] != ' ' && line[k] != '\t' && line[k] != '\r' && c < 63) tok[c++] = line[k++];
                tok[c] = 0;
                if (c == 0) break;
                int vi = 0, ti = 0, ni = 0;
                int field = 0;
                const char* t = tok;
                while (*t) {
                    const char* start = t;
                    while (*t && *t != '/') ++t;
                    char buf[32];
                    size_t n = static_cast<size_t>(t - start);
                    if (n > 31) n = 31;
                    std::memcpy(buf, start, n);
                    buf[n] = 0;
                    int val = n ? std::atoi(buf) : 0;
                    if (field == 0) vi = val;
                    else if (field == 1) ti = val;
                    else if (field == 2) ni = val;
                    ++field;
                    if (*t == '/') { ++t; if (*t == '/') { ++field; ++t; } }
                }
                int pi = vi > 0 ? vi - 1 : static_cast<int>(pos.size()) + vi;
                int ui = ti > 0 ? ti - 1 : (ti < 0 ? static_cast<int>(uvs.size() / 2) + ti : -1);
                int nn = ni > 0 ? ni - 1 : (ni < 0 ? static_cast<int>(nrm.size()) + ni : -1);
                if (pi < 0 || pi >= static_cast<int>(pos.size())) continue;
                uint64_t key = (static_cast<uint64_t>(pi) << 42) ^ (static_cast<uint64_t>(ui + 1) << 21) ^ static_cast<uint64_t>(nn + 1);
                auto it = cache.find(key);
                uint32_t index;
                if (it != cache.end()) index = it->second;
                else {
                    Vertex v{};
                    v.px = pos[pi].x; v.py = pos[pi].y; v.pz = pos[pi].z;
                    if (nn >= 0 && nn < static_cast<int>(nrm.size())) { v.nx = nrm[nn].x; v.ny = nrm[nn].y; v.nz = nrm[nn].z; }
                    if (ui >= 0 && static_cast<size_t>(ui * 2 + 1) < uvs.size()) { v.u = uvs[ui * 2]; v.v = uvs[ui * 2 + 1]; }
                    index = static_cast<uint32_t>(verts.size());
                    verts.push_back(v);
                    cache.emplace(key, index);
                }
                face.push_back(index);
            }
            for (size_t f = 1; f + 1 < face.size(); ++f) {
                idx.push_back(face[0]);
                idx.push_back(face[f]);
                idx.push_back(face[f + 1]);
            }
        }
    }
    if (verts.empty() || idx.empty()) { LOGW("OBJ bo'sh: %s", path); return out; }
    if (nrm.empty()) computeNormals(verts, idx);
    computeTangents(verts, idx);
    out = fromCPU(verts, idx, 0);
    LOGI("OBJ yuklandi: %s (%zu vertex, %zu index)", path, verts.size(), idx.size());
    return out;
}

Model ModelLoader::load(AAssetManager* mgr, const char* path) {
    std::string p(path ? path : "");
    auto ends = [&](const char* s) {
        size_t n = std::strlen(s);
        return p.size() >= n && p.compare(p.size() - n, n, s) == 0;
    };
    if (ends(".glb") || ends(".gltf")) return loadGLTF(mgr, path);
    if (ends(".obj")) return loadOBJ(mgr, path);
    LOGW("Noma'lum model formati: %s", path);
    return Model{};
}

void ModelLoader::destroy(Model& m) {
    for (auto& mesh : m.meshes) {
        if (mesh.vao) glDeleteVertexArrays(1, &mesh.vao);
        if (mesh.vbo) glDeleteBuffers(1, &mesh.vbo);
        if (mesh.ebo) glDeleteBuffers(1, &mesh.ebo);
        mesh.vao = mesh.vbo = mesh.ebo = 0;
    }
    for (auto& mat : m.materials) {
        TextureLoader::destroy(mat.albedo);
        TextureLoader::destroy(mat.normalMap);
    }
    m.meshes.clear();
    m.materials.clear();
}
}
