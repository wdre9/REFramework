// RE Engine type database (TDB 83/84) reader for an external process.
// Layouts follow REFramework (MIT, Copyright (c) 2019 praydog): shared/sdk/RETypeDB.hpp, RETypeDefinition.hpp.
#pragma once
#include "process.hpp"
#include <map>
#include <unordered_map>

inline u32 bits(u64 v, int lo, int n) { return u32((v >> lo) & ((1ull << n) - 1)); }
template <class V> V at(const u8* p, size_t off) { V v; std::memcpy(&v, p + off, sizeof v); return v; }

enum : u32 { F_STATIC = 0x10, F_LITERAL = 0x40, T_ABSTRACT = 0x80 };
enum : u32 { K_OBJECT = 1, K_ARRAY = 2, K_STRING = 3, K_DELEGATE = 4, K_VALUE = 5 };

struct Field {
    u32 index, declaring, type, flags, offset;  // offset is relative to the field base, see field_base()
    std::string name;
    bool is_static() const { return flags & F_STATIC; }
    bool is_const() const { return flags & F_LITERAL; }
};

class Tdb {
public:
    const Process& p;
    u64 addr = 0, vm = 0, statics = 0;
    u32 vm_off = 0, version = 0, nTypes = 0, nMethods = 0, nFields = 0;
    std::string how;

    explicit Tdb(const Process& pr) : p(pr) {
        locate();
        load();
        find_statics();
    }

    // ---------- types ----------
    u32 parent(u32 i) const { return bits(at<u64>(T(i), 0x00), 19, 19); }
    u32 declaring(u32 i) const { return bits(at<u64>(T(i), 0x00), 38, 19); }
    u32 element(u32 i) const { return bits(at<u64>(T(i), 0x08), 19, 19); }
    u32 tflags(u32 i) const { return at<u32>(T(i), 0x10); }
    u32 tsize(u32 i) const { return at<u32>(T(i), 0x14); }
    u32 fqn(u32 i) const { return at<u32>(T(i), 0x18); }
    u32 crc(u32 i) const { return at<u32>(T(i), 0x1C); }
    u32 kind(u32 i) const { return bits(at<u32>(T(i), 0x2C), 26, 3); }
    u32 value_size(u32 i) const { return at<u32>(impl(i), 0x08); }

    u32 find(const std::string& n) const { auto it = byName.find(n); return it == byName.end() ? 0 : it->second; }
    const std::string& name(u32 i) const { static const std::string none; return i < nTypes ? names[i] : none; }

    bool is_a(u32 t, u32 other) const {
        for (int k = 0; t && t < nTypes && k < 64; t = parent(t), ++k) if (t == other) return true;
        return false;
    }

    // ---------- members ----------
    Field field(u32 idx) const {
        const u64 f = at<u64>(fields.data(), size_t(idx) * 8);
        const size_t o = size_t(bits(f, 19, 19)) * 12;
        if (o + 12 > fimpl.size()) throw std::runtime_error("field impl index out of range: layout mismatch");
        const u8* m = fimpl.data() + o;
        return {idx, bits(f, 0, 19), bits(f, 38, 19), u32(at<u16>(m, 2) >> 1), bits(at<u32>(m, 4), 0, 26), str(bits(at<u32>(m, 8), 0, 28))};
    }

    std::vector<Field> own_fields(u32 t) const {
        std::vector<Field> v;
        const u32 first = bits(at<u64>(T(t), 0x20), 44, 20), n = bits(at<u64>(impl(t), 0x10), 33, 24);
        for (u32 k = 0; first && k < n && first + k < nFields; ++k) v.push_back(field(first + k));
        return v;
    }

    std::vector<Field> all_fields(u32 t) const {
        std::vector<Field> v;
        for (int k = 0; t && t < nTypes && k < 64; t = parent(t), ++k)
            for (auto& f : own_fields(t)) v.push_back(f);
        return v;
    }

    std::vector<std::string> own_methods(u32 t) const {
        std::vector<std::string> v;
        const u32 first = bits(at<u64>(T(t), 0x20), 22, 22), n = at<u16>(impl(t), 0x18);
        for (u32 k = 0; first && k < n && first + k < nMethods; ++k) {
            const size_t o = size_t(bits(at<u32>(methods.data(), size_t(first + k) * 12 + 4), 0, 19)) * 12;
            if (o + 12 <= mimpl.size()) v.push_back(str(at<u32>(mimpl.data(), o + 8)));
        }
        return v;
    }

    // ---------- live objects ----------
    // object -> vtable -> type definition. 0 when the address is not a managed object.
    u32 type_of(u64 obj) const {
        if (!obj || (obj & 7)) return 0;
        const u64 td = p.ptr(p.ptr(obj));
        if (td <= typesAddr || (td - typesAddr) % TYPE_SIZE) return 0;
        const u64 i = (td - typesAddr) / TYPE_SIZE;
        return i < nTypes ? u32(i) : 0;
    }

    // Distance from object start to its managed fields; stored just before the object's vtable.
    i32 field_base(u64 obj) const { return p.get<i32>(p.ptr(obj) - 8).value_or(0); }

    u64 static_addr(const Field& f) const {
        const u64 b = statics ? p.ptr(statics + u64(f.declaring) * 8) : 0;
        return b ? b + f.offset : 0;
    }

    // Address of a static field that currently holds a live T. The field name does not matter.
    u64 singleton_slot(u32 t) const {
        auto test = [&](const Field& f) -> u64 {
            if (!f.is_static() || f.is_const()) return 0;
            const u64 a = static_addr(f);
            return a && is_a(type_of(p.ptr(a)), t) ? a : 0;
        };
        for (auto& f : all_fields(t)) if (u64 a = test(f)) return a;
        for (u32 k = 1; k < nFields; ++k)
            if (bits(at<u64>(fields.data(), size_t(k) * 8), 38, 19) == t)
                if (u64 a = test(field(k))) return a;
        return 0;
    }

    // Heap scan by vtable; slow, for types that no static field points at.
    std::vector<u64> instances(u32 t, size_t limit) const {
        std::vector<u64> v;
        const u64 vt = p.ptr(typesAddr + u64(t) * TYPE_SIZE + 0x40);
        if (!vt) return v;
        p.scan(Process::EVERYTHING, [&](u64 a, const u8* d, size_t n) {
            for (size_t i = 0; i + 16 <= n; i += 8)
                if (at<u64>(d, i) == vt && at<i32>(d, i + 8) > 0) {
                    v.push_back(a + i);
                    if (v.size() >= limit) return true;
                }
            return false;
        });
        return v;
    }

private:
    static constexpr u64 TYPE_SIZE = 0x50;
    u64 typesAddr = 0;
    u32 strSize = 0, strMask = 0;
    std::vector<u8> types, timpl, methods, mimpl, fields, fimpl, strs, bytes;
    std::vector<std::string> names;
    std::unordered_map<std::string, u32> byName;

    const u8* T(u32 i) const { return types.data() + size_t(i) * TYPE_SIZE; }

    const u8* impl(u32 i) const {
        const size_t o = size_t(bits(at<u64>(T(i), 0x08), 38, 18)) * 0x30;
        if (o + 0x30 > timpl.size()) throw std::runtime_error("type impl index out of range: layout mismatch");
        return timpl.data() + o;
    }

    std::string str(u32 o) const {
        o &= strMask;
        return o < strSize ? std::string((const char*)strs.data() + o) : std::string();
    }

    bool header_ok(u64 a) const {
        u8 h[0x60];
        if (!p.read(a, h, sizeof h) || std::memcmp(h, "TDB", 4)) return false;
        const u32 v = at<u32>(h, 4), t = at<u32>(h, 8);
        return v >= 60 && v < 200 && t > 0 && t < (1u << 19) && p.ptr(a + 0x68) > 0xFFFF;
    }

    void locate() {
        // REFramework's signature: mov rcx,[rip+VM] / mov edx,-1 / call
        std::map<u64, int> hits;
        p.scan(Process::MODULE, [&](u64 a, const u8* d, size_t n) {
            for (size_t i = 0; i + 13 <= n; ++i)
                if (d[i] == 0x48 && d[i + 1] == 0x8B && d[i + 2] == 0x0D && d[i + 7] == 0xBA && at<u32>(d, i + 8) == 0xFFFFFFFF && d[i + 12] == 0xE8)
                    ++hits[a + i + 7 + (int64_t)at<i32>(d, i + 3)];
            return false;
        });
        std::vector<std::pair<int, u64>> order;
        for (auto& [global, count] : hits) order.push_back({-count, global});
        std::sort(order.begin(), order.end());
        for (size_t k = 0; k < order.size() && k < 8; ++k) {
            const u64 v = p.ptr(order[k].second);
            for (u32 o = 0; v && o < 0x20000; o += 8)
                if (const u64 t = p.ptr(v + o); t && !(t & 7) && header_ok(t)) {
                    vm = v; vm_off = o; addr = t; how = "signature";
                    return;
                }
        }

        // No signature: TDB header -> pointers to it -> the module global that owns that pointer.
        std::vector<u64> found;
        p.scan(Process::EVERYTHING, [&](u64 a, const u8* d, size_t n) {
            for (size_t i = 0; i + 8 <= n; i += 8)
                if (at<u32>(d, i) == 0x00424454 && header_ok(a + i)) found.push_back(a + i);
            return false;
        });
        if (found.empty()) throw std::runtime_error("TDB not found: wait for the title screen, then retry");
        std::vector<std::pair<u64, u64>> holders;
        p.scan(Process::EVERYTHING, [&](u64 a, const u8* d, size_t n) {
            for (size_t i = 0; i + 8 <= n; i += 8)
                if (std::find(found.begin(), found.end(), at<u64>(d, i)) != found.end()) holders.push_back({a + i, at<u64>(d, i)});
            return false;
        });
        p.scan(Process::MODULE, [&](u64, const u8* d, size_t n) {
            for (size_t i = 0; i + 8 <= n; i += 8) {
                const u64 v = at<u64>(d, i);
                for (auto& [where, t] : holders)
                    if (v > 0xFFFF && where >= v && where - v < 0x20000) {
                        vm = v; vm_off = u32(where - v); addr = t; how = "memory scan";
                        find_statics();
                        if (statics) return true;
                    }
            }
            return false;
        });
        if (!addr) { addr = found[0]; how = "memory scan (VM not found: no singletons)"; }
    }

    void load() {
        u8 h[0x60 + 18 * 8];
        if (!p.read(addr, h, sizeof h)) throw std::runtime_error("TDB header read failed");
        auto count = [&](int i) { return at<u32>(h, size_t(i) * 4); };
        auto table = [&](int i) { return at<u64>(h, 0x60 + size_t(i) * 8); };

        version = count(1);
        if (version != 83 && version != 84)
            throw std::runtime_error("TDB version " + std::to_string(version) + " has an unknown layout: update tdb.hpp");
        nTypes = count(2);
        nMethods = count(5);
        nFields = count(6);
        strSize = count(22);

        typesAddr = table(1);
        types = p.block(table(1), size_t(nTypes) * TYPE_SIZE);
        timpl = p.block(table(2), size_t(count(7)) * 0x30);
        methods = p.block(table(3), size_t(nMethods) * 12);
        mimpl = p.block(table(4), size_t(count(9)) * 12);
        fields = p.block(table(5), size_t(nFields) * 8);
        fimpl = p.block(table(6), size_t(count(8)) * 12);
        strs = p.block(table(15), strSize);
        bytes = p.block(table(16), count(23));
        strs.push_back(0);
        strMask = 1;
        while (strMask < strSize) strMask <<= 1;
        --strMask;

        names.resize(nTypes);
        for (u32 i = 1; i < nTypes; ++i) byName.emplace(build_name(i, 0), i);
    }

    // Two neighbouring {pointer, count} arrays sit just before the TDB pointer: static field blocks, then "initialized" flags.
    void find_statics() {
        if (!vm) return;
        auto good = [&](u64 a) {
            const u32 c = p.get<u32>(a + 8).value_or(0);
            if (c < 2000 || c > 9999999) return false;
            std::vector<u64> e(c);
            const u64 t = p.ptr(a);
            if ((t & 7) || !p.read(t, e.data(), size_t(c) * 8)) return false;
            size_t used = 0;
            for (u64 v : e) {
                if (v && (v <= 0xFFFF || v >= 0x7FFFFFFF0000 || (v & 3))) return false;
                used += v != 0;
            }
            return used > 0;
        };
        for (u32 i : {0x30u, 0x40u, 0x20u, 0x50u, 0x60u, 0x70u, 0x80u, 0x38u, 0x48u, 0x28u, 0x58u})
            if (vm_off >= i && good(vm + vm_off - i)) { statics = p.ptr(vm + vm_off - i); return; }
    }

    const std::string& build_name(u32 i, int depth) {
        static const std::string none;
        if (!i || i >= nTypes || depth > 16) return none;
        if (!names[i].empty()) return names[i];
        const u64 q = at<u64>(impl(i), 0);
        const std::string ns = str(bits(q, 28, 28));
        std::string s = str(bits(q, 0, 28));
        const u32 d = declaring(i);
        if (d && d != i && d < nTypes) s = build_name(d, depth + 1) + "." + s;
        else if (!ns.empty()) s = ns + "." + s;

        const u32 g = bits(at<u64>(T(i), 0x30), 26, 26);
        if (g && size_t(g) + 4 <= bytes.size()) {
            const u32 head = at<u32>(bytes.data(), g), n = head >> 19;
            if (n && bits(head, 0, 19) != i && g + 4 + size_t(n) * 4 <= bytes.size()) {
                s += "<";
                for (u32 k = 0; k < n; ++k) s += (k ? "," : "") + build_name(at<u32>(bytes.data(), g + 4 + size_t(k) * 4), depth + 1);
                s += ">";
            }
        }
        if (s.empty()) s = kind(i) == K_ARRAY && element(i) ? build_name(element(i), depth + 1) + "[]" : "?" + std::to_string(i);
        return names[i] = s;
    }
};
