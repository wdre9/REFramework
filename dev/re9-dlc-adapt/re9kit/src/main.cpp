// re9kit: dump / inspect / resolve / run. See ../GUIDE.md
#include "tdb.hpp"
#include <conio.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <map>
#include <set>
#include <sstream>

static std::string hex(u64 v) { char b[24]; std::snprintf(b, sizeof b, "%llx", (unsigned long long)v); return b; }

static std::string quote(const std::string& s) {
    std::string o = "\"";
    for (unsigned char c : s) {
        if (c == '"' || c == '\\') { o += '\\'; o += char(c); }
        else if (c < 0x20) { char b[8]; std::snprintf(b, sizeof b, "\\u%04x", c); o += b; }
        else o += char(c);
    }
    return o + "\"";
}

static std::vector<std::string> split(const std::string& s, char sep) {
    std::vector<std::string> v;
    std::stringstream ss(s);
    for (std::string x; std::getline(ss, x, sep);) v.push_back(x);
    return v;
}

static std::string trim(const std::string& s) {
    const auto a = s.find_first_not_of(" \t\r"), b = s.find_last_not_of(" \t\r");
    return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}

// ---------- values ----------
static int width(const std::string& t) {
    static const std::map<std::string, int> w{
        {"System.Boolean", 1}, {"System.SByte", 1}, {"System.Byte", 1}, {"System.Int16", 2}, {"System.UInt16", 2},
        {"System.Int32", 4}, {"System.UInt32", 4}, {"System.Single", 4}, {"System.Int64", 8}, {"System.UInt64", 8}, {"System.Double", 8}};
    auto it = w.find(t);
    return it == w.end() ? 0 : it->second;
}

static std::optional<double> load(const Process& p, u64 a, const std::string& t) {
    u8 b[8]{};
    const int n = width(t);
    if (!n || !p.read(a, b, n)) return std::nullopt;
    if (t == "System.Single") return at<float>(b, 0);
    if (t == "System.Double") return at<double>(b, 0);
    if (t == "System.SByte") return at<int8_t>(b, 0);
    if (t == "System.Int16") return at<int16_t>(b, 0);
    if (t == "System.Int32") return at<int32_t>(b, 0);
    if (t == "System.Int64") return (double)at<int64_t>(b, 0);
    return (double)at<u64>(b, 0);
}

static bool store(const Process& p, u64 a, const std::string& t, double v) {
    const int n = width(t);
    if (t == "System.Single") { const float f = (float)v; return p.write(a, &f, 4); }
    if (t == "System.Double") return p.write(a, &v, 8);
    const int64_t i = (int64_t)v;
    return n && p.write(a, &i, n);
}

// ---------- paths ----------
// Root.field.field[*].field   fields may be written as HitPoint for <HitPoint>k__BackingField.
struct Target { u64 addr; std::string type; u64 owner; };

static bool same_field(const std::string& real, const std::string& want) {
    return real == want || real == "<" + want + ">k__BackingField";
}

static const Field* pick(const std::vector<Field>& fs, const std::string& want) {
    for (auto& f : fs) if (!f.is_static() && same_field(f.name, want)) return &f;
    return nullptr;
}

class Resolver {
public:
    Tdb& db;
    explicit Resolver(Tdb& d) : db(d) {}

    std::vector<Target> resolve(const std::string& root, const std::string& path, std::string& err) {
        const u32 t = db.find(root);
        if (!t) { err = "type not found: " + root; return {}; }
        std::vector<u64> objs = roots(t);
        if (objs.empty()) { err = "no live instance of " + root + " (load a save first)"; return {}; }

        const auto parts = split(path, '.');
        std::vector<Target> out;
        for (size_t i = 0; i < parts.size(); ++i) {
            std::string part = parts[i];
            const bool each = part.size() > 3 && part.substr(part.size() - 3) == "[*]";
            if (each) part.resize(part.size() - 3);
            const bool last = i + 1 == parts.size();
            std::vector<u64> next;
            for (u64 o : objs) {
                const u32 ot = db.type_of(o);
                const auto fs = db.all_fields(ot);
                const Field* f = pick(fs, part);
                if (!f) { err = "field not found: " + db.name(ot) + "." + part; continue; }
                const u64 a = o + db.field_base(o) + f->offset;
                if (last && !each) { out.push_back({a, scalar_type(f->type), o}); continue; }
                const u64 child = db.p.ptr(a);
                if (!child) { err = part + " is null right now"; continue; }
                if (!each) { next.push_back(child); continue; }
                for (u64 e : elements(child)) next.push_back(e);
            }
            objs = next;
        }
        if (!out.empty()) err.clear();
        return out;
    }

    // Object pointers held by T[], List<T> and Dictionary<K,T>.
    std::vector<u64> elements(u64 c) {
        const u32 t = db.type_of(c);
        if (!t) return {};
        if (db.kind(t) == K_ARRAY) return array(c, 0, 8);
        const auto fs = db.all_fields(t);
        const u64 base = c + db.field_base(c);
        if (const Field* items = pick(fs, "_items")) {
            const Field* size = pick(fs, "_size");
            auto v = array(db.p.ptr(base + items->offset), 0, 8);
            if (size) v.resize(std::min<size_t>(v.size(), db.p.get<u32>(base + size->offset).value_or(0)));
            return v;
        }
        if (const Field* entries = pick(fs, "_entries")) {
            const u64 arr = db.p.ptr(base + entries->offset);
            const u32 et = db.element(db.type_of(arr));
            if (!et) return {};
            const auto ef = db.own_fields(et);
            const Field* value = pick(ef, "value");
            return value ? array(arr, value->offset, db.value_size(et)) : std::vector<u64>{};
        }
        return {};
    }

private:
    struct Heap { std::vector<u64> objs; ULONGLONG next = 0; };
    std::map<u32, u64> slots;
    std::map<u32, Heap> heap;

    std::vector<u64> roots(u32 t) {
        if (auto it = slots.find(t); it != slots.end())
            if (const u64 o = db.p.ptr(it->second); db.is_a(db.type_of(o), t)) return {o};
        Heap& c = heap[t];
        std::erase_if(c.objs, [&](u64 o) { return db.type_of(o) != t || db.p.get<i32>(o + 8).value_or(0) <= 0; });
        if (GetTickCount64() < c.next) return c.objs;
        if (const u64 s = db.singleton_slot(t)) { slots[t] = s; return {db.p.ptr(s)}; }
        c.objs = db.instances(t, 8);
        c.next = GetTickCount64() + 10000;  // counted from the end: a full heap scan can take seconds
        return c.objs;
    }

    std::string scalar_type(u32 t) {
        if (!width(db.name(t)) && db.kind(t) == K_VALUE)  // enums and one-field wrappers
            for (auto& f : db.own_fields(t)) if (!f.is_static() && f.offset == 0 && width(db.name(f.type))) return db.name(f.type);
        return db.name(t);
    }

    // Array header: +0x1C element count, +0x20 data.
    std::vector<u64> array(u64 arr, u32 off, u32 stride) {
        std::vector<u64> v;
        const u32 n = arr ? db.p.get<u32>(arr + 0x1C).value_or(0) : 0;
        if (!stride || n > 100000) return v;
        for (u32 i = 0; i < n; ++i)
            if (const u64 o = db.p.ptr(arr + 0x20 + u64(i) * stride + off); db.type_of(o)) v.push_back(o);
        return v;
    }
};

// ---------- commands ----------
static int cmd_dump(Tdb& db, const std::string& file) {
    std::ofstream o(file, std::ios::binary);
    if (!o) throw std::runtime_error("cannot write " + file);
    std::set<std::string> seen;
    o << "{\n";
    for (u32 i = 1; i < db.nTypes; ++i) {
        if (!seen.insert(db.name(i)).second) continue;
        o << (seen.size() > 1 ? ",\n" : "") << quote(db.name(i)) << ": {\"id\": " << i << ", \"fqn\": \"" << hex(db.fqn(i)) << "\", \"crc\": \""
          << hex(db.crc(i)) << "\", \"size\": \"" << hex(db.tsize(i)) << "\"";
        if (db.parent(i)) o << ", \"parent\": " << quote(db.name(db.parent(i)));
        const auto fs = db.own_fields(i);
        if (!fs.empty()) {
            o << ", \"fields\": {";
            std::set<std::string> fseen;
            for (auto& f : fs)
                if (fseen.insert(f.name).second)
                    o << (fseen.size() > 1 ? ", " : "") << quote(f.name) << ": {\"type\": " << quote(db.name(f.type)) << ", \"offset_from_fieldptr\": \"0x"
                      << hex(f.offset) << "\", \"static\": " << (f.is_static() ? "true" : "false") << "}";
            o << "}";
        }
        const auto ms = db.own_methods(i);
        if (!ms.empty()) {
            o << ", \"method_names\": [";
            for (size_t k = 0; k < ms.size(); ++k) o << (k ? ", " : "") << quote(ms[k]);
            o << "]";
        }
        o << "}";
    }
    o << "\n}\n";
    std::printf("wrote %zu types to %s\n", seen.size(), file.c_str());
    return 0;
}

static int cmd_type(Tdb& db, const std::string& name) {
    u32 t = db.find(name);
    if (!t) { std::printf("type not found: %s\n", name.c_str()); return 1; }
    for (; t; t = db.parent(t)) {
        std::printf("%s  crc=%s size=0x%x\n", db.name(t).c_str(), hex(db.crc(t)).c_str(), db.tsize(t));
        for (auto& f : db.own_fields(t))
            std::printf("  +0x%-5x %-7s %-40s %s\n", f.offset, f.is_const() ? "const" : f.is_static() ? "static" : "", f.name.c_str(), db.name(f.type).c_str());
    }
    return 0;
}

static int cmd_find(Tdb& db, std::string text) {
    auto low = [](std::string s) { for (auto& c : s) c = (char)std::tolower((unsigned char)c); return s; };
    text = low(text);
    int n = 0;
    for (u32 i = 1; i < db.nTypes && n < 300; ++i) {
        if (low(db.name(i)).find(text) != std::string::npos) { std::printf("type   %s\n", db.name(i).c_str()); ++n; }
        for (auto& f : db.own_fields(i))
            if (low(f.name).find(text) != std::string::npos) { std::printf("field  %s.%s : %s\n", db.name(i).c_str(), f.name.c_str(), db.name(f.type).c_str()); ++n; }
    }
    return n ? 0 : 1;
}

static void show_object(Tdb& db, u64 o) {
    const u32 t = db.type_of(o);
    std::printf("%s @ 0x%s\n", db.name(t).c_str(), hex(o).c_str());
    for (auto& f : db.all_fields(t)) {
        if (f.is_static()) continue;
        const u64 a = o + db.field_base(o) + f.offset;
        const std::string& tn = db.name(f.type);
        std::string v;
        if (width(tn)) { char b[40]; std::snprintf(b, sizeof b, "%g", load(db.p, a, tn).value_or(NAN)); v = b; }
        else if (db.kind(f.type) == K_VALUE) v = "(struct/enum)";
        else { const u64 q = db.p.ptr(a); v = q ? "-> " + (db.type_of(q) ? db.name(db.type_of(q)) : "0x" + hex(q)) : "null"; }
        std::printf("  +0x%-5x %-40s %-32s %s\n", f.offset, f.name.c_str(), tn.c_str(), v.c_str());
    }
}

static int cmd_show(Tdb& db, const std::string& root, const std::string& path) {
    Resolver r(db);
    std::string err;
    if (path.empty()) {
        const u32 t = db.find(root);
        const u64 s = t ? db.singleton_slot(t) : 0;
        std::vector<u64> v = s ? std::vector<u64>{db.p.ptr(s)} : t ? db.instances(t, 4) : std::vector<u64>{};
        std::printf("%s\n", s ? "singleton" : "no static instance; heap scan");
        for (u64 o : v) show_object(db, o);
        return v.empty();
    }
    const auto hits = r.resolve(root, path, err);
    for (auto& h : hits) {
        if (width(h.type)) { std::printf("0x%s %s = %g\n", hex(h.addr).c_str(), h.type.c_str(), load(db.p, h.addr, h.type).value_or(NAN)); continue; }
        const u64 o = db.p.ptr(h.addr);
        if (!db.type_of(o)) { std::printf("0x%s %s (null or unmanaged)\n", hex(h.addr).c_str(), h.type.c_str()); continue; }
        show_object(db, o);
        const auto es = r.elements(o);
        for (size_t i = 0; i < es.size() && i < 20; ++i) std::printf("  [%zu] %s @ 0x%s\n", i, db.name(db.type_of(es[i])).c_str(), hex(es[i]).c_str());
    }
    if (hits.empty()) std::printf("FAILED: %s\n", err.c_str());
    return hits.empty();
}

// Profile line: name | hotkey | root type | field path | value | min | max
// value: number, @SiblingField, or ~number to put the original back when switched off.
struct Cheat {
    std::string name, root, path, value, last;
    int key = 0;
    double lo = 0, hi = 0;
    bool on = false, down = false, undo = false;
    std::map<u64, double> original;
};

static std::vector<Cheat> load_profile(const std::string& file) {
    std::ifstream in(file);
    if (!in) throw std::runtime_error("cannot open profile " + file);
    std::vector<Cheat> v;
    int n = 0;
    for (std::string line; std::getline(in, line);) {
        ++n;
        line = trim(line);
        if (line.empty() || line[0] == '#') continue;
        const auto c = split(line, '|');
        if (c.size() != 7) throw std::runtime_error("profile line " + std::to_string(n) + ": expected 7 columns");
        Cheat x;
        x.name = trim(c[0]); x.root = trim(c[2]); x.path = trim(c[3]); x.value = trim(c[4]);
        if (x.value.empty()) throw std::runtime_error("profile line " + std::to_string(n) + ": empty value");
        if (x.value[0] == '~') { x.undo = true; x.value.erase(0, 1); }
        const std::string k = trim(c[1]);
        if (k.size() < 2 || k[0] != 'F') throw std::runtime_error("profile line " + std::to_string(n) + ": hotkey must be F1..F12");
        x.key = VK_F1 + std::stoi(k.substr(1)) - 1;
        x.lo = std::stod(c[5]); x.hi = std::stod(c[6]);
        v.push_back(x);
    }
    return v;
}

// Checks type, current value and new value before writing. Returns a status text.
static std::string apply(Resolver& r, Cheat& c, bool write) {
    std::string err;
    const auto hits = r.resolve(c.root, c.path, err);
    if (hits.empty()) return "FAILED: " + err;
    int ok = 0, skipped = 0;
    char first[96] = "";
    for (auto& h : hits) {
        const auto cur = load(r.db.p, h.addr, h.type);
        std::optional<double> want;
        if (c.value[0] == '@') {
            const auto fs = r.db.all_fields(r.db.type_of(h.owner));
            if (const Field* f = pick(fs, c.value.substr(1))) want = load(r.db.p, h.owner + r.db.field_base(h.owner) + f->offset, r.db.name(f->type));
        } else want = std::stod(c.value);
        const bool sane = cur && want && *cur >= c.lo && *cur <= c.hi && *want >= c.lo && *want <= c.hi;
        if (!first[0]) std::snprintf(first, sizeof first, "%s %g -> %g", h.type.c_str(), cur.value_or(NAN), want.value_or(NAN));
        if (!sane) { ++skipped; continue; }
        if (write && c.undo) c.original.try_emplace(h.addr, *cur);
        if (!write || *cur == *want || store(r.db.p, h.addr, h.type, *want)) ++ok;
    }
    return std::string(ok ? "OK" : "FAILED: value out of range or unreadable") + " [" + first + "] targets=" + std::to_string(ok) + " skipped=" + std::to_string(skipped);
}

static void restore(Resolver& r, Cheat& c) {
    std::string err;
    if (!c.original.empty())
        for (auto& h : r.resolve(c.root, c.path, err))
            if (auto it = c.original.find(h.addr); it != c.original.end()) store(r.db.p, h.addr, h.type, it->second);
    c.original.clear();
}

static int cmd_check(Tdb& db, const std::string& profile) {
    Resolver r(db);
    int bad = 0;
    for (auto& c : load_profile(profile)) {
        const std::string s = apply(r, c, false);
        bad += s[0] != 'O';
        std::printf("%-20s %s\n", c.name.c_str(), s.c_str());
    }
    return bad;
}

static int cmd_run(Tdb& db, const std::string& profile, int seconds) {
    Resolver r(db);
    auto cheats = load_profile(profile);
    for (auto& c : cheats) { c.on = seconds > 0; std::printf("F%-2d %s\n", c.key - VK_F1 + 1, c.name.c_str()); }
    std::printf("Hotkeys toggle. Press Q in this window to quit.\n");
    const time_t end = time(nullptr) + seconds;
    while (db.p.alive() && (!seconds || time(nullptr) < end)) {
        for (auto& c : cheats) {
            const bool down = GetAsyncKeyState(c.key) & 0x8000;
            if (down && !c.down) { c.on = !c.on; std::printf("%s: %s\n", c.name.c_str(), c.on ? "ON" : "OFF"); c.last.clear(); if (!c.on) restore(r, c); }
            c.down = down;
            if (!c.on) continue;
            const std::string s = apply(r, c, true), state = s.substr(0, s.find(' '));
            if (state != c.last) { std::printf("  %s: %s\n", c.name.c_str(), s.c_str()); c.last = state; }
        }
        std::fflush(stdout);
        if (!seconds && _kbhit() && std::tolower(_getch()) == 'q') break;
        Sleep(50);
    }
    for (auto& c : cheats) restore(r, c);
    return 0;
}

static int usage() {
    std::puts("re9kit [--exe re9.exe] info\n"
              "                       dump <out.json>\n"
              "                       find <text>\n"
              "                       type <Full.Type.Name>\n"
              "                       show <Root.Type> [field.path]\n"
              "                       check <profile.txt>\n"
              "                       run <profile.txt> [seconds]");
    return 2;
}

int main(int argc, char** argv) try {
    std::vector<std::string> a(argv + 1, argv + argc);
    std::string exe = "re9.exe";
    if (a.size() >= 2 && a[0] == "--exe") { exe = a[1]; a.erase(a.begin(), a.begin() + 2); }
    if (a.empty() || (a[0] != "info" && a.size() < 2)) return usage();

    Process p;
    if (!p.open(std::wstring(exe.begin(), exe.end()))) { std::printf("%s is not running\n", exe.c_str()); return 3; }
    Tdb db(p);
    std::printf("pid=%lu base=0x%s TDB v%u types=%u methods=%u fields=%u found by %s, statics %s\n", p.pid, hex(p.base).c_str(), db.version,
                db.nTypes, db.nMethods, db.nFields, db.how.c_str(), db.statics ? "ok" : "MISSING");
    if (a[0] == "info") return db.statics ? 0 : 1;
    if (a[0] == "dump") return cmd_dump(db, a[1]);
    if (a[0] == "find") return cmd_find(db, a[1]);
    if (a[0] == "type") return cmd_type(db, a[1]);
    if (a[0] == "show") return cmd_show(db, a[1], a.size() > 2 ? a[2] : "");
    if (a[0] == "check") return cmd_check(db, a[1]);
    if (a[0] == "run") return cmd_run(db, a[1], a.size() > 2 ? std::stoi(a[2]) : 0);
    return usage();
} catch (const std::exception& e) {
    std::fprintf(stderr, "ERROR: %s\n", e.what());
    return 1;
}
