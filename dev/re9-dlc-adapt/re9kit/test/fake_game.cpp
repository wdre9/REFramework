// Fake "game": builds a TDB 83 in its own memory from REFramework's struct definitions,
// so the reader is checked against an independent description of the layout.
// fake_game.exe [nosig] [shift]   nosig: no VM signature in the image   shift: every field offset moves by 0x18
#include "ref_layout.hpp"
#include <windows.h>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

using TypeDef = RETypeDefVersion83;
static_assert(sizeof(TypeDef) == 0x50 && sizeof(tdb83::RETypeImpl) == 0x30 && sizeof(tdb83::REFieldImpl) == 12);

static std::vector<TypeDef> types(3000);
static std::vector<tdb83::RETypeImpl> timpl(3000);
static std::vector<tdb83::REMethodDefinition> methods(1);
static std::vector<tdb83::REMethodImpl> mimpl(1);
static std::vector<tdb83::REField> fields(1);
static std::vector<tdb83::REFieldImpl> fimpl(1);
static std::string strs(1, '\0');
static std::vector<uint32_t> bytes(4);
static std::map<std::string, uint32_t> ids;
static uint32_t ntypes = 1, shift = 0;
static uint8_t* statics[3000];
static uint8_t initialized[3000 * 8];

static uint32_t str(const std::string& s) { const uint32_t o = (uint32_t)strs.size(); strs += s; strs += '\0'; return o; }

static uint32_t type(const std::string& ns, const std::string& name, uint32_t parent, uint32_t kind, uint32_t size) {
    const uint32_t i = ntypes++;
    TypeDef& t = types[i];
    t.index = i; t.parent_typeid = parent; t.impl_index = i; t.object_type = kind; t.size = size;
    t.fqn_hash = 0x1000 + i; t.type_crc = 0x2000 + i;
    timpl[i].name_offset = str(name); timpl[i].namespace_offset = str(ns); timpl[i].field_size = (int)size;
    auto* vt = (uint8_t*)VirtualAlloc(nullptr, 0x1000, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    *(int32_t*)(vt + 8) = 0x10;             // field base, one pointer before the vtable
    *(TypeDef**)(vt + 16) = &t;
    t.managed_vt = vt + 16;
    ids[ns + "." + name] = i;
    return i;
}

struct F { const char* name; uint32_t type, offset, flags; };
static void add_fields(uint32_t t, std::vector<F> fs) {
    types[t].member_field = fields.size();
    timpl[t].num_member_fields = fs.size();
    for (auto& f : fs) {
        tdb83::REField d{}; tdb83::REFieldImpl m{};
        d.declaring_typeid = t; d.impl_id = fimpl.size(); d.field_typeid = f.type;
        m.flags = f.flags; m.offset = f.offset + ((f.flags & 0x10) ? 0 : shift); m.name_offset = str(f.name);
        fields.push_back(d); fimpl.push_back(m);
    }
}
static void add_methods(uint32_t t, std::vector<const char*> ms) {
    types[t].member_method = methods.size();
    timpl[t].num_member_methods = (uint16_t)ms.size();
    for (auto* n : ms) {
        tdb83::REMethodDefinition d{}; tdb83::REMethodImpl m{};
        d.declaring_typeid = t; d.impl_id = (uint32_t)mimpl.size(); m.name_offset = str(n);
        methods.push_back(d); mimpl.push_back(m);
    }
}

static uint8_t* object(uint32_t t, size_t size = 0x100) {
    auto* o = (uint8_t*)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, size + 64);
    *(void**)o = types[t].managed_vt;
    *(int32_t*)(o + 8) = 1;
    return o;
}
// volatile: another process changes these values
template <class V> static volatile V& f(uint8_t* o, uint32_t off) { return *(volatile V*)(o + 0x10 + shift + off); }

static uint8_t* g_vm;       // lives in .data, like the real VM pointer
static uint8_t sig[12 * 16];

int main(int argc, char** argv) {
    bool nosig = false;
    for (int i = 1; i < argc; ++i) { nosig |= !strcmp(argv[i], "nosig"); if (!strcmp(argv[i], "shift")) shift = 0x18; }

    const auto obj = type("System", "Object", 0, 1, 0x10), i32 = type("System", "Int32", obj, 5, 4), f32 = type("System", "Single", obj, 5, 4);
    const auto b8 = type("System", "Boolean", obj, 5, 1);
    const auto hp = type("app", "HitPoint", obj, 1, 0x40), ctx = type("app", "PlayerContext", obj, 1, 0x40);
    const auto single = type("ace", "SingletonBase`1", obj, 1, 0x10);
    const auto cm = type("app", "CharacterManager", single, 1, 0x60), stock = type("app", "ItemStock", obj, 1, 0x20);
    const auto arr = type("", "", obj, 2, 0x20), list = type("System.Collections.Generic", "List`1", obj, 1, 0x20);
    const auto entry = type("System.Collections.Generic", "Entry", 0, 5, 0x18), earr = type("", "", obj, 2, 0x20);
    const auto dict = type("System.Collections.Generic", "Dictionary`2", obj, 1, 0x20);
    types[arr].element_typeid_TBD = stock; types[earr].element_typeid_TBD = entry;
    types[list].generics = 4;                                    // List`1<app.ItemStock>
    bytes[1] = (1u << 19) | 0; bytes[2] = stock;
    while (ntypes < 2500) type("pad", "T" + std::to_string(ntypes), obj, 1, 0x10);

    add_fields(single, {{"_Instance", cm, 8, 0x10}});
    add_fields(cm, {{"_PlayerContextFast", ctx, 0x20, 1}, {"_Stocks", list, 0x28, 1}, {"_ByID", dict, 0x30, 1}});
    add_fields(ctx, {{"<HitPoint>k__BackingField", hp, 8, 1}});
    add_fields(hp, {{"_CurrentHP", i32, 0, 1}, {"_MaxHP", i32, 4, 1}, {"_Rate", f32, 8, 1}, {"_Invincible", b8, 12, 1}});
    add_fields(stock, {{"_Stock", i32, 0, 1}});
    add_fields(list, {{"_items", arr, 0, 1}, {"_size", i32, 8, 1}});
    add_fields(dict, {{"_entries", earr, 0, 1}});
    { const uint32_t keep = shift; shift = 0; add_fields(entry, {{"key", i32, 8, 1}, {"value", stock, 0x10, 1}}); shift = keep; }
    add_methods(hp, {"get_CurrentHitPoint", "get_CurrentMaximumHitPoint"});

    uint8_t *ohp = object(hp), *octx = object(ctx), *ocm = object(cm), *olist = object(list), *odict = object(dict), *oarr = object(arr), *oearr = object(earr);
    uint8_t* st[4]; for (int i = 0; i < 4; ++i) { st[i] = object(stock); f<int32_t>(st[i], 0) = 3 + i; }
    f<int32_t>(ohp, 0) = 400; f<int32_t>(ohp, 4) = 1000; f<float>(ohp, 8) = 0.5f; f<int32_t>(ohp, 12) = 0x7F7F7F00;
    f<void*>(octx, 8) = ohp; f<void*>(ocm, 0x20) = octx; f<void*>(ocm, 0x28) = olist; f<void*>(ocm, 0x30) = odict;
    *(int32_t*)(oarr + 0x1C) = 4; for (int i = 0; i < 3; ++i) ((void**)(oarr + 0x20))[i] = st[i];
    f<void*>(olist, 0) = oarr; f<int32_t>(olist, 8) = 2;         // capacity 4, size 2
    *(int32_t*)(oearr + 0x1C) = 2; *(void**)(oearr + 0x20 + 0x18 + 0x10) = st[3];
    f<void*>(odict, 0) = oearr;

    static uint8_t holder[64]; *(void**)(holder + 8) = ocm;
    for (auto& s : statics) s = nullptr;
    statics[single] = holder;

    tdb83::TDB* db = (tdb83::TDB*)VirtualAlloc(nullptr, 0x1000, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    memcpy(&db->magic, "TDB", 4); db->version = 83; db->numTypes = ntypes; db->numMethods = (uint32_t)methods.size();
    db->numFields = (uint32_t)fields.size(); db->numTypeImpl = ntypes; db->numFieldImpl = (uint32_t)fimpl.size();
    db->numMethodImpl = (uint32_t)mimpl.size(); db->numStringPool = (uint32_t)strs.size(); db->numBytePool = (uint32_t)bytes.size() * 4;
    db->types = types.data(); db->typesImpl = timpl.data(); db->methods = methods.data(); db->methodsImpl = mimpl.data();
    db->fields = fields.data(); db->fieldsImpl = fimpl.data(); db->stringPool = strs.data(); db->bytePool = bytes.data();

    g_vm = (uint8_t*)VirtualAlloc(nullptr, 0x20000, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    *(void**)(g_vm + 0x4000) = db;
    *(void**)(g_vm + 0x3FC0) = statics; *(uint32_t*)(g_vm + 0x3FC8) = ntypes;     // REFramework's default offset (-0x30) holds the flags here
    for (auto& b : initialized) b = 1;
    *(void**)(g_vm + 0x3FD0) = initialized; *(uint32_t*)(g_vm + 0x3FD8) = ntypes;
    if (!nosig)
        for (int i = 0; i < 12; ++i) {
            uint8_t* s = sig + i * 16;
            const uint8_t code[] = {0x48, 0x8B, 0x0D, 0, 0, 0, 0, 0xBA, 0xFF, 0xFF, 0xFF, 0xFF, 0xE8};
            memcpy(s, code, sizeof code);
            *(int32_t*)(s + 3) = (int32_t)((uint8_t*)&g_vm - (s + 7));
        }

    std::printf("READY\n"); std::fflush(stdout);
    for (int i = 0; i < 1200; ++i) {
        Sleep(50);
        if (i % 10 == 0) {
            std::printf("hp=%d max=%d inv=%d pad=%x rate=%g stock=%d,%d,%d,%d\n", f<int32_t>(ohp, 0), f<int32_t>(ohp, 4), f<uint8_t>(ohp, 12),
                        f<uint32_t>(ohp, 12) >> 8, f<float>(ohp, 8), f<int32_t>(st[0], 0), f<int32_t>(st[1], 0), f<int32_t>(st[2], 0), f<int32_t>(st[3], 0));
            std::fflush(stdout);
        }
        if (f<int32_t>(ohp, 0) > 50) f<int32_t>(ohp, 0) -= 7;     // taking damage
    }
}
