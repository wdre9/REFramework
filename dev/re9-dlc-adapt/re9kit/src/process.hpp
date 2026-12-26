// External process access: read anything, write data only.
#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <tlhelp32.h>
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

using u8 = uint8_t;
using u16 = uint16_t;
using u32 = uint32_t;
using u64 = uint64_t;
using i32 = int32_t;

struct Process {
    HANDLE h = nullptr;
    DWORD pid = 0;
    u64 base = 0;
    u32 size = 0;

    Process() = default;
    Process(const Process&) = delete;
    Process& operator=(const Process&) = delete;
    ~Process() { if (h) CloseHandle(h); }

    // false: not running. Throws when it runs but cannot be opened.
    bool open(const std::wstring& exe) {
        HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        PROCESSENTRY32W pe{};
        pe.dwSize = sizeof pe;
        for (BOOL ok = Process32FirstW(s, &pe); ok; ok = Process32NextW(s, &pe))
            if (!_wcsicmp(pe.szExeFile, exe.c_str())) { pid = pe.th32ProcessID; break; }
        CloseHandle(s);
        if (!pid) return false;

        h = OpenProcess(PROCESS_VM_READ | PROCESS_VM_WRITE | PROCESS_VM_OPERATION | PROCESS_QUERY_INFORMATION, FALSE, pid);
        if (!h) throw std::runtime_error("OpenProcess failed, Windows error " + std::to_string(GetLastError()));

        s = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid);
        MODULEENTRY32W me{};
        me.dwSize = sizeof me;
        if (s != INVALID_HANDLE_VALUE) {
            if (Module32FirstW(s, &me)) { base = (u64)me.modBaseAddr; size = me.modBaseSize; }
            CloseHandle(s);
        }
        if (!base) throw std::runtime_error("main module is not readable yet, retry in a few seconds");
        return true;
    }

    bool alive() const { DWORD c = 0; return GetExitCodeProcess(h, &c) && c == STILL_ACTIVE; }

    bool read(u64 a, void* out, size_t n) const {
        SIZE_T got = 0;
        return a > 0xFFFF && ReadProcessMemory(h, (void*)a, out, n, &got) && got == n;
    }

    template <class V> std::optional<V> get(u64 a) const {
        V v{};
        if (read(a, &v, sizeof v)) return v;
        return std::nullopt;
    }

    u64 ptr(u64 a) const { return get<u64>(a).value_or(0); }

    // Addresses inside the exe image are refused: code and constants are never modified.
    bool write(u64 a, const void* in, size_t n) const {
        if (a <= 0xFFFF || (a < base + size && a + n > base)) return false;
        SIZE_T put = 0;
        return WriteProcessMemory(h, (void*)a, in, n, &put) && put == n;
    }

    std::vector<u8> block(u64 a, size_t n) const {
        constexpr size_t CHUNK = 1 << 20;
        std::vector<u8> v(n);
        for (size_t o = 0; o < n; o += CHUNK)
            if (!read(a + o, v.data() + o, std::min(CHUNK, n - o)))
                throw std::runtime_error("memory block read failed");
        return v;
    }

    enum Scope { MODULE, EVERYTHING };

    // Calls f(address, data, length) per readable chunk; f returns true to stop.
    // EVERYTHING = main module + heaps, without other DLLs.
    template <class F> void scan(Scope scope, F f) const {
        constexpr u64 CHUNK = 4 << 20;
        const DWORD readable = PAGE_READONLY | PAGE_READWRITE | PAGE_WRITECOPY | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY;
        const u64 end = scope == MODULE ? base + size : 0x7FFFFFFF0000;
        MEMORY_BASIC_INFORMATION m{};
        std::vector<u8> buf;
        for (u64 a = scope == MODULE ? base : 0x10000; a < end && VirtualQueryEx(h, (void*)a, &m, sizeof m); a = (u64)m.BaseAddress + m.RegionSize) {
            const u64 start = (u64)m.BaseAddress;
            if (m.State != MEM_COMMIT || (m.Protect & PAGE_GUARD) || !(m.Protect & readable)) continue;
            if (m.Type == MEM_IMAGE && (start < base || start >= base + size)) continue;
            for (u64 o = 0; o < m.RegionSize; o += CHUNK) {
                buf.resize((size_t)std::min<u64>(CHUNK, m.RegionSize - o));
                if (read(start + o, buf.data(), buf.size()) && f(start + o, buf.data(), buf.size())) return;
            }
        }
    }
};
