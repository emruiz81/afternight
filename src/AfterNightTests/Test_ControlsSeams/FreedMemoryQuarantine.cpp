// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

/// @file
/// The quarantine and the global allocation functions it needs.
///
/// The sized, array and nothrow forms are replaced with the plain ones, so no block reaches a deallocation of another
/// implementation; the aligned forms are left to the library, whose allocation and deallocation pair with each other.
/// A block is released through `std::free` whichever module allocated it, because every module of this executable
/// allocates from the same C runtime heap. Under the thread sanitizer nothing is replaced, as the header says.

#include "Test_ControlsSeams/FreedMemoryQuarantine.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdlib>
#include <cstring>
#include <new>

#include <malloc.h>

#if defined(__SANITIZE_ADDRESS__)
#define AN_FREED_MEMORY_POISONED_BY_SANITIZER 1
#elif defined(__has_feature)
#if __has_feature(address_sanitizer)
#define AN_FREED_MEMORY_POISONED_BY_SANITIZER 1
#endif
#endif
#if defined(AN_FREED_MEMORY_POISONED_BY_SANITIZER)
#include <sanitizer/asan_interface.h>
#endif

// On Windows each library frees through its own import of the C runtime's free, which this executable's operator delete
// does not reach: the product's libraries' imports are pointed at the quarantine while it is alive.
#if defined(_WIN32) && AN_FREED_MEMORY_QUARANTINE_HOLDS && !defined(AN_FREED_MEMORY_POISONED_BY_SANITIZER)
#define AN_FREED_MEMORY_QUARANTINE_PATCHES_LIBRARIES 1
#define NOMINMAX
#include <Windows.h>
#include <psapi.h>
#include <cstring>
#include <cwchar>
#endif

namespace
{

constexpr std::size_t kQuarantineCapacity = std::size_t{1} << 16;

/// The quarantine's state; a spin lock, because a lock that allocates cannot guard a deallocation.
struct Quarantine
{
    std::atomic_flag lock;
    bool active = false;
    std::size_t count = 0u;
    std::size_t fromLibraries = 0u;
    std::array<void*, kQuarantineCapacity> blocks{};
};

Quarantine g_Quarantine;

class QuarantineLock
{
public:
    QuarantineLock() noexcept
    {
        while (g_Quarantine.lock.test_and_set(std::memory_order_acquire))
        {
        }
    }
    ~QuarantineLock()
    {
        g_Quarantine.lock.clear(std::memory_order_release);
    }
    QuarantineLock(const QuarantineLock&) = delete;
    QuarantineLock& operator=(const QuarantineLock&) = delete;
};

#if AN_FREED_MEMORY_QUARANTINE_HOLDS
[[nodiscard]] std::size_t usableSize(void* memory) noexcept
{
#if defined(_WIN32)
    return _msize(memory);
#else
    return malloc_usable_size(memory);
#endif
}

void* allocateOrNull(std::size_t size) noexcept
{
    // A zero-byte request still returns a distinct pointer.
    return std::malloc(size == 0u ? 1u : size);
}

void* allocate(std::size_t size)
{
    void* memory = allocateOrNull(size);
    if (memory == nullptr)
    {
        throw std::bad_alloc();
    }
    return memory;
}

void release(void* memory) noexcept
{
    if (memory == nullptr)
    {
        return;
    }
    {
        QuarantineLock lock;
        if (g_Quarantine.active && g_Quarantine.count < kQuarantineCapacity)
        {
#if defined(AN_FREED_MEMORY_POISONED_BY_SANITIZER)
            ASAN_POISON_MEMORY_REGION(memory, usableSize(memory));
#else
            std::memset(memory, an::tests::viewer::kFreedMemoryPoison, usableSize(memory));
#endif
            g_Quarantine.blocks[g_Quarantine.count++] = memory;
            return;
        }
    }
    std::free(memory);
}
#endif

#if defined(AN_FREED_MEMORY_QUARANTINE_PATCHES_LIBRARIES)
using FreeFunction = void(__cdecl*)(void*);

/// An import slot pointed at the quarantine, and what it held.
struct PatchedImport
{
    void** slot = nullptr;
    void* original = nullptr;
};

constexpr std::size_t kPatchedCapacity = 64u;
std::array<PatchedImport, kPatchedCapacity> g_Patched{};
std::size_t g_PatchedCount = 0u;
FreeFunction g_RuntimeFree = nullptr;

/// What a library's free does while the quarantine is alive: holds the block, poisoned, as this executable's delete
/// does.
void __cdecl quarantinedFree(void* memory)
{
    if (memory == nullptr)
    {
        return;
    }
    {
        QuarantineLock lock;
        if (g_Quarantine.active && g_Quarantine.count < kQuarantineCapacity)
        {
            std::memset(memory, an::tests::viewer::kFreedMemoryPoison, _msize(memory));
            g_Quarantine.blocks[g_Quarantine.count++] = memory;
            ++g_Quarantine.fromLibraries;
            return;
        }
    }
    g_RuntimeFree(memory);
}

[[nodiscard]] bool namesTheRuntimeHeap(const char* library)
{
    return _strnicmp(library, "api-ms-win-crt-heap", 19) == 0 || _stricmp(library, "ucrtbase.dll") == 0;
}

/// Points a module's import of the C runtime's free at the quarantine.
void patchModule(const HMODULE module)
{
    auto* const base = reinterpret_cast<unsigned char*>(module);
    const auto* const dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE)
    {
        return;
    }
    const auto* const nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE)
    {
        return;
    }
    const IMAGE_DATA_DIRECTORY& imports = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (imports.VirtualAddress == 0u)
    {
        return;
    }
    for (auto* library = reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR*>(base + imports.VirtualAddress); library->Name != 0u;
         ++library)
    {
        if (!namesTheRuntimeHeap(reinterpret_cast<const char*>(base + library->Name)))
        {
            continue;
        }
        const auto* names = reinterpret_cast<const IMAGE_THUNK_DATA*>(
            base + (library->OriginalFirstThunk != 0u ? library->OriginalFirstThunk : library->FirstThunk));
        auto* slots = reinterpret_cast<IMAGE_THUNK_DATA*>(base + library->FirstThunk);
        for (; names->u1.AddressOfData != 0u; ++names, ++slots)
        {
            if (IMAGE_SNAP_BY_ORDINAL(names->u1.Ordinal))
            {
                continue;
            }
            const auto* const named = reinterpret_cast<const IMAGE_IMPORT_BY_NAME*>(base + names->u1.AddressOfData);
            if (std::strcmp(reinterpret_cast<const char*>(named->Name), "free") != 0 ||
                g_PatchedCount >= kPatchedCapacity)
            {
                continue;
            }
            void** const slot = reinterpret_cast<void**>(&slots->u1.Function);
            DWORD protection = 0u;
            if (VirtualProtect(slot, sizeof(void*), PAGE_READWRITE, &protection) == 0)
            {
                continue;
            }
            if (g_RuntimeFree == nullptr)
            {
                g_RuntimeFree = reinterpret_cast<FreeFunction>(*slot);
            }
            g_Patched[g_PatchedCount++] = PatchedImport{slot, *slot};
            *slot = reinterpret_cast<void*>(&quarantinedFree);
            (void)VirtualProtect(slot, sizeof(void*), protection, &protection);
        }
    }
}

/// Points the product's libraries - the modules named AfterNight*.dll - at the quarantine. This executable is not one:
/// its operator delete holds what it frees already.
void patchTheProductsLibraries()
{
    std::array<HMODULE, 1024u> modules{};
    DWORD needed = 0u;
    if (K32EnumProcessModules(GetCurrentProcess(), modules.data(), static_cast<DWORD>(sizeof(modules)), &needed) == 0)
    {
        return;
    }
    const std::size_t found = (std::min)(modules.size(), static_cast<std::size_t>(needed / sizeof(HMODULE)));
    for (std::size_t index = 0u; index < found; ++index)
    {
        std::array<wchar_t, MAX_PATH> path{};
        if (GetModuleFileNameW(modules[index], path.data(), static_cast<DWORD>(path.size())) == 0u)
        {
            continue;
        }
        const wchar_t* name = std::wcsrchr(path.data(), L'\\');
        name = name != nullptr ? name + 1 : path.data();
        const std::size_t length = std::wcslen(name);
        if (_wcsnicmp(name, L"AfterNight", 10) == 0 && length > 4u && _wcsicmp(name + length - 4u, L".dll") == 0)
        {
            patchModule(modules[index]);
        }
    }
}

/// Gives every patched import back what it held.
void unpatchTheProductsLibraries()
{
    for (std::size_t index = g_PatchedCount; index > 0u; --index)
    {
        const PatchedImport& patched = g_Patched[index - 1u];
        DWORD protection = 0u;
        if (VirtualProtect(patched.slot, sizeof(void*), PAGE_READWRITE, &protection) != 0)
        {
            *patched.slot = patched.original;
            (void)VirtualProtect(patched.slot, sizeof(void*), protection, &protection);
        }
    }
    g_PatchedCount = 0u;
}
#endif

} // namespace

namespace an::tests::viewer
{

FreedMemoryQuarantine::FreedMemoryQuarantine()
{
    {
        QuarantineLock lock;
        g_Quarantine.active = true;
        g_Quarantine.count = 0u;
        g_Quarantine.fromLibraries = 0u;
    }
#if defined(AN_FREED_MEMORY_QUARANTINE_PATCHES_LIBRARIES)
    patchTheProductsLibraries();
#endif
}

FreedMemoryQuarantine::~FreedMemoryQuarantine()
{
#if defined(AN_FREED_MEMORY_QUARANTINE_PATCHES_LIBRARIES)
    unpatchTheProductsLibraries();
#endif
    std::size_t count = 0u;
    {
        QuarantineLock lock;
        g_Quarantine.active = false;
        count = g_Quarantine.count;
        g_Quarantine.count = 0u;
        g_Quarantine.fromLibraries = 0u;
    }
    for (std::size_t index = 0u; index < count; ++index)
    {
#if defined(AN_FREED_MEMORY_POISONED_BY_SANITIZER)
        ASAN_UNPOISON_MEMORY_REGION(g_Quarantine.blocks[index], usableSize(g_Quarantine.blocks[index]));
#endif
        std::free(g_Quarantine.blocks[index]);
        g_Quarantine.blocks[index] = nullptr;
    }
}

std::size_t FreedMemoryQuarantine::held() const noexcept
{
    QuarantineLock lock;
    return g_Quarantine.count;
}

std::size_t FreedMemoryQuarantine::heldFromLibraries() const noexcept
{
    QuarantineLock lock;
    return g_Quarantine.fromLibraries;
}

} // namespace an::tests::viewer

#if AN_FREED_MEMORY_QUARANTINE_HOLDS
void* operator new(std::size_t size)
{
    return allocate(size);
}

void* operator new[](std::size_t size)
{
    return allocate(size);
}

void* operator new(std::size_t size, const std::nothrow_t&) noexcept
{
    return allocateOrNull(size);
}

void* operator new[](std::size_t size, const std::nothrow_t&) noexcept
{
    return allocateOrNull(size);
}

void operator delete(void* memory) noexcept
{
    release(memory);
}

void operator delete[](void* memory) noexcept
{
    release(memory);
}

void operator delete(void* memory, std::size_t) noexcept
{
    release(memory);
}

void operator delete[](void* memory, std::size_t) noexcept
{
    release(memory);
}

void operator delete(void* memory, const std::nothrow_t&) noexcept
{
    release(memory);
}

void operator delete[](void* memory, const std::nothrow_t&) noexcept
{
    release(memory);
}
#endif
