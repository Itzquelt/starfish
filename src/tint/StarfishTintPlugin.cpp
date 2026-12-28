// Starfish — Live garment tint/mask companion plugin (starfish_tint.asi)
// SPDX-License-Identifier: MIT
//
// Watches <host_dir>/scripts/.data/starfish.json written atomically by
// vise.storage.set("tint_state", ...) and updates verified live catalog-0
// COutfitItem records (tint palette hash, 3-byte c[0..2] palette indices,
// and optional v[0]+0x10 64-bit ETPF mask/diffuse key) in-process.
//
// Offline story-mode use only. Zero game files modified; zero writes during
// DllMain (Windows loader lock safe).

#include <windows.h>
#include <psapi.h>

#include <nlohmann/json.hpp>

#include <atomic>
#include <cctype>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <mutex>
#include <optional>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

namespace {

constexpr std::uintptr_t kOutfitManagerRva = 0x0AB566B0u;
constexpr std::size_t kExpectedImageSize = 0x0B06D000u;
constexpr std::size_t kItemStride = 0x58u;
constexpr std::size_t kVariantStride = 0xB8u;
constexpr std::uint32_t kDefaultStateHash = 0x44E21C90u;
constexpr std::uint32_t kTemplateBodyHash = 0x6DF7E091u;
constexpr DWORD kPollIntervalMs = 50u;

std::atomic<bool> g_stop{false};
HANDLE g_workerThread = nullptr;
std::mutex g_logMutex;
std::filesystem::path g_logPath;
std::filesystem::path g_dataPath;

void LogLine(const std::string& msg) {
    std::lock_guard<std::mutex> lock(g_logMutex);
    if (g_logPath.empty()) {
        return;
    }
    std::ofstream out(g_logPath, std::ios::app);
    if (!out) {
        return;
    }
    SYSTEMTIME st{};
    GetLocalTime(&st);
    out << '[' << std::setfill('0') << std::setw(2) << st.wHour << ':'
        << std::setw(2) << st.wMinute << ':' << std::setw(2) << st.wSecond
        << '.' << std::setw(3) << st.wMilliseconds << "] " << msg << '\n';
}

std::string Hex32(std::uint32_t v) {
    std::ostringstream oss;
    oss << "0x" << std::uppercase << std::hex << std::setfill('0') << std::setw(8) << v;
    return oss.str();
}

std::string Hex64(std::uint64_t v) {
    std::ostringstream oss;
    oss << "0x" << std::uppercase << std::hex << std::setfill('0') << std::setw(16) << v;
    return oss.str();
}

bool IsReadableRange(std::uintptr_t addr, std::size_t len) {
    if (addr < 0x10000u || len == 0u) {
        return false;
    }
    MEMORY_BASIC_INFORMATION mbi{};
    std::uintptr_t cur = addr;
    const std::uintptr_t end = addr + len;
    if (end < cur) {
        return false;
    }
    while (cur < end) {
        if (VirtualQuery(reinterpret_cast<const void*>(cur), &mbi, sizeof(mbi)) == 0) {
            return false;
        }
        if (mbi.State != MEM_COMMIT || (mbi.Protect & (PAGE_NOACCESS | PAGE_GUARD)) != 0u) {
            return false;
        }
        const std::uintptr_t regionEnd = reinterpret_cast<std::uintptr_t>(mbi.BaseAddress) + mbi.RegionSize;
        if (regionEnd <= cur) {
            return false;
        }
        cur = regionEnd;
    }
    return true;
}

bool IsWritableRange(std::uintptr_t addr, std::size_t len) {
    if (addr < 0x10000u || len == 0u) {
        return false;
    }
    constexpr DWORD kWriteMask = PAGE_READWRITE | PAGE_WRITECOPY | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY;
    MEMORY_BASIC_INFORMATION mbi{};
    std::uintptr_t cur = addr;
    const std::uintptr_t end = addr + len;
    if (end < cur) {
        return false;
    }
    while (cur < end) {
        if (VirtualQuery(reinterpret_cast<const void*>(cur), &mbi, sizeof(mbi)) == 0) {
            return false;
        }
        if (mbi.State != MEM_COMMIT || (mbi.Protect & (PAGE_NOACCESS | PAGE_GUARD)) != 0u ||
            (mbi.Protect & kWriteMask) == 0u) {
            return false;
        }
        const std::uintptr_t regionEnd = reinterpret_cast<std::uintptr_t>(mbi.BaseAddress) + mbi.RegionSize;
        if (regionEnd <= cur) {
            return false;
        }
        cur = regionEnd;
    }
    return true;
}

template <typename T>
bool SafeRead(std::uintptr_t addr, T& out) {
    if (!IsReadableRange(addr, sizeof(T))) {
        return false;
    }
    std::memcpy(&out, reinterpret_cast<const void*>(addr), sizeof(T));
    return true;
}

bool SafeReadBytes(std::uintptr_t addr, void* dst, std::size_t len) {
    if (!IsReadableRange(addr, len)) {
        return false;
    }
    std::memcpy(dst, reinterpret_cast<const void*>(addr), len);
    return true;
}

bool SafeWriteBytes(std::uintptr_t addr, const void* src, std::size_t len) {
    if (!IsWritableRange(addr, len)) {
        return false;
    }
    std::memcpy(reinterpret_cast<void*>(addr), src, len);
    return true;
}

std::uintptr_t FindGameModuleBase() {
    HMODULE mods[512]{};
    DWORD needed = 0;
    if (!EnumProcessModules(GetCurrentProcess(), mods, sizeof(mods), &needed)) {
        return 0;
    }
    const DWORD count = needed / sizeof(HMODULE);
    std::uintptr_t bestFallback = 0;
    std::size_t bestFallbackSize = 0;

    for (DWORD i = 0; i < count; ++i) {
        MODULEINFO info{};
        if (!GetModuleInformation(GetCurrentProcess(), mods[i], &info, sizeof(info))) {
            continue;
        }
        char nameBuf[MAX_PATH]{};
        if (GetModuleBaseNameA(GetCurrentProcess(), mods[i], nameBuf, MAX_PATH) == 0) {
            continue;
        }
        std::string lower(nameBuf);
        for (char& ch : lower) {
            ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        }
        if (lower.rfind("larp-image-", 0) == 0) {
            if (info.SizeOfImage == kExpectedImageSize) {
                return reinterpret_cast<std::uintptr_t>(info.lpBaseOfDll);
            }
            if (info.SizeOfImage > bestFallbackSize) {
                bestFallbackSize = info.SizeOfImage;
                bestFallback = reinterpret_cast<std::uintptr_t>(info.lpBaseOfDll);
            }
        }
    }
    return bestFallback;
}

struct ItemSnapshot {
    std::uintptr_t itemAddr = 0;
    std::uint8_t stockItem[kItemStride]{};
    std::uintptr_t stockVp = 0;
    std::uint32_t stockVc1 = 0;
    std::uint32_t stockVc2 = 0;
    std::uint8_t stockVariant0[kVariantStride]{};
    bool hasStockVariant0 = false;
    void* allocVariantPage = nullptr; // Double-buffered: slot 0 @ +0x000, slot 1 @ +0x100
    std::uint32_t allocSlotIndex = 0;
};

struct ItemPatch {
    std::uint32_t itemHash = 0;
    std::uint32_t tintHash = 0;
    bool hasTint = false;
    std::uint8_t c[3]{0, 0, 0};
    bool hasC = false;
    std::uint64_t maskKey = 0;
    bool hasMask = false;
    std::uint32_t stateHash = kDefaultStateHash;
};

bool ParseU64Json(const nlohmann::json& j, std::uint64_t& out) {
    if (j.is_number_unsigned()) {
        out = j.get<std::uint64_t>();
        return true;
    }
    if (j.is_number_integer()) {
        const auto v = j.get<std::int64_t>();
        out = static_cast<std::uint64_t>(v);
        return true;
    }
    if (j.is_string()) {
        const std::string s = j.get<std::string>();
        if (s.empty()) {
            return false;
        }
        try {
            std::size_t idx = 0;
            const unsigned long long parsed = std::stoull(s, &idx, 0);
            if (idx == s.size()) {
                out = static_cast<std::uint64_t>(parsed);
                return true;
            }
        } catch (...) {
            return false;
        }
    }
    return false;
}

bool ParseU32Json(const nlohmann::json& j, std::uint32_t& out) {
    std::uint64_t v = 0;
    if (!ParseU64Json(j, v) || v > 0xFFFFFFFFull) {
        return false;
    }
    out = static_cast<std::uint32_t>(v);
    return true;
}

class OutfitTintController {
public:
    ~OutfitTintController() {
        FreeAllocatedVariants();
    }

    bool RefreshCatalogIndex(std::uintptr_t moduleBase, bool force = false) {
        const std::uintptr_t om = moduleBase + kOutfitManagerRva;
        std::uint32_t catCount = 0;
        std::uint64_t catPtr = 0;
        if (!SafeRead(om + 0x0Cu, catCount) || !SafeRead(om + 0x10u, catPtr)) {
            return false;
        }
        if (catCount == 0u || catCount > 16u || catPtr < 0x10000u) {
            return false;
        }

        const std::uintptr_t cat0 = static_cast<std::uintptr_t>(catPtr);
        std::uint32_t denseCount = 0;
        std::uint64_t densePtr = 0;
        std::uint32_t groupCount = 0;
        std::uint64_t groupPtr = 0;
        std::uint8_t ready = 0;
        if (!SafeRead(cat0 + 0x0Cu, denseCount) ||
            !SafeRead(cat0 + 0x10u, densePtr) ||
            !SafeRead(cat0 + 0x18u, groupCount) ||
            !SafeRead(cat0 + 0x20u, groupPtr) ||
            !SafeRead(cat0 + 0x28u, ready)) {
            return false;
        }
        if (ready == 0u || densePtr < 0x10000u || denseCount == 0u || denseCount > 200000u) {
            return false;
        }
        if (!force && !m_index.empty() &&
            m_moduleBase == moduleBase &&
            m_lastDensePtr == static_cast<std::uintptr_t>(densePtr) &&
            m_lastDenseCount == denseCount) {
            return true;
        }

        // Scan the dense array directly instead of the hash-table groups so we are
        // immune to Swiss-table capacity growth, rehashing, and per-entry VirtualQuery cost.
        const std::uintptr_t dp = static_cast<std::uintptr_t>(densePtr);
        const std::size_t totalBytes = static_cast<std::size_t>(denseCount) * kItemStride;
        std::unordered_map<std::uint32_t, std::uintptr_t> index;
        index.reserve(denseCount);

        std::uint32_t validRecords = 0;
        if (IsReadableRange(dp, totalBytes)) {
            const auto* baseBytes = reinterpret_cast<const std::uint8_t*>(dp);
            for (std::uint32_t di = 0; di < denseCount; ++di) {
                std::uint32_t hash = 0;
                std::memcpy(&hash, baseBytes + static_cast<std::size_t>(di) * kItemStride, sizeof(hash));
                if (hash != 0u) {
                    index[hash] = dp + static_cast<std::size_t>(di) * kItemStride;
                    ++validRecords;
                }
            }
        } else {
            // Fallback: read per record if the dense array spans non-contiguous pages.
            for (std::uint32_t di = 0; di < denseCount; ++di) {
                const std::uintptr_t addr = dp + static_cast<std::size_t>(di) * kItemStride;
                std::uint32_t hash = 0;
                if (SafeRead(addr, hash) && hash != 0u) {
                    index[hash] = addr;
                    ++validRecords;
                }
            }
        }

        if (index.empty()) {
            return false;
        }

        const bool changed = (m_index.size() != index.size()) ||
                             (m_lastDensePtr != dp) ||
                             (m_lastDenseCount != denseCount);
        m_index = std::move(index);
        m_moduleBase = moduleBase;
        m_lastDensePtr = dp;
        m_lastDenseCount = denseCount;
        if (changed) {
            LogLine("catalog 0 indexed: " + std::to_string(m_index.size()) + " hashes (" +
                    std::to_string(validRecords) + "/" + std::to_string(denseCount) +
                    " dense, groups=" + std::to_string(groupCount) +
                    ", dp=" + Hex64(dp) + ")");
        }
        EnsureTemplateVariant();
        return true;
    }

    bool IsReady() const noexcept {
        return !m_index.empty();
    }

    bool HasCatalogChanged() const {
        if (m_moduleBase == 0u) {
            return true;
        }
        const std::uintptr_t om = m_moduleBase + kOutfitManagerRva;
        std::uint32_t catCount = 0;
        std::uint64_t catPtr = 0;
        if (!SafeRead(om + 0x0Cu, catCount) || !SafeRead(om + 0x10u, catPtr) ||
            catCount == 0u || catCount > 16u || catPtr < 0x10000u) {
            return false;
        }
        const std::uintptr_t cat0 = static_cast<std::uintptr_t>(catPtr);
        std::uint64_t densePtr = 0;
        std::uint8_t ready = 0;
        if (!SafeRead(cat0 + 0x10u, densePtr) ||
            !SafeRead(cat0 + 0x28u, ready)) {
            return false;
        }
        // Only trigger a full re-index on dense-array reallocation; routine
        // denseCount churn from unrelated streaming items is handled per-target
        // by AreSnapshotsValid().
        return ready != 0u && static_cast<std::uintptr_t>(densePtr) != m_lastDensePtr;
    }

    bool AreSnapshotsValid(const std::vector<ItemPatch>& patches) const {
        for (const ItemPatch& patch : patches) {
            const auto it = m_snapshots.find(patch.itemHash);
            if (it == m_snapshots.end()) {
                return false;
            }
            std::uint32_t liveHash = 0;
            if (!SafeRead(it->second.itemAddr, liveHash) || liveHash != patch.itemHash) {
                return false;
            }
        }
        return true;
    }

    bool HasAllItems(const std::vector<ItemPatch>& patches) const {
        for (const ItemPatch& patch : patches) {
            if (m_index.find(patch.itemHash) == m_index.end()) {
                return false;
            }
        }
        return true;
    }

    std::size_t ApplyPatches(const std::vector<ItemPatch>& patches, const std::string& profileName, bool quietIfPartial = false) {
        // Always try to capture the clean stock 0xB8 template before modifying any item.
        EnsureTemplateVariant();
        std::vector<std::string> batchLogs;
        batchLogs.reserve(patches.size() + 1u);
        std::size_t applied = 0;
        for (const ItemPatch& patch : patches) {
            if (ApplySingle(patch, quietIfPartial, batchLogs)) {
                ++applied;
            }
        }
        if (!quietIfPartial || applied == patches.size()) {
            batchLogs.push_back("applied profile '" + profileName + "': " + std::to_string(applied) + "/" +
                                std::to_string(patches.size()) + " item(s)");
        }
        if (!batchLogs.empty()) {
            LogBatch(batchLogs);
        }
        return applied;
    }

private:
    void EnsureTemplateVariant() {
        if (m_hasTemplateVariant) {
            return;
        }
        const auto it = m_index.find(kTemplateBodyHash);
        if (it == m_index.end()) {
            return;
        }
        std::uint32_t vc1 = 0;
        std::uint64_t vp = 0;
        if (!SafeRead(it->second + 0x08u, vc1) || !SafeRead(it->second + 0x10u, vp)) {
            return;
        }
        if (vc1 >= 1u && vp >= 0x10000u && SafeReadBytes(static_cast<std::uintptr_t>(vp), m_templateVariant, kVariantStride)) {
            m_hasTemplateVariant = true;
            LogLine("captured clean 0xB8 variant template from " + Hex32(kTemplateBodyHash));
        }
    }

    ItemSnapshot* GetOrSnapshot(std::uint32_t itemHash, bool quiet = false) {
        const auto idxIt = m_index.find(itemHash);
        if (idxIt == m_index.end()) {
            if (!quiet) {
                LogLine("item not in catalog 0: " + Hex32(itemHash));
            }
            return nullptr;
        }
        auto snapIt = m_snapshots.find(itemHash);
        if (snapIt != m_snapshots.end()) {
            if (snapIt->second.itemAddr == idxIt->second) {
                return &snapIt->second;
            }
            // Catalog dense array moved: re-snapshot new record address cleanly.
            std::uint32_t readHash = 0;
            if (SafeRead(idxIt->second, readHash) && readHash == itemHash) {
                ItemSnapshot& snap = snapIt->second;
                snap.itemAddr = idxIt->second;
                if (SafeReadBytes(snap.itemAddr, snap.stockItem, kItemStride)) {
                    std::memcpy(&snap.stockVc1, snap.stockItem + 0x08u, sizeof(snap.stockVc1));
                    std::memcpy(&snap.stockVc2, snap.stockItem + 0x0Cu, sizeof(snap.stockVc2));
                    std::memcpy(&snap.stockVp, snap.stockItem + 0x10u, sizeof(snap.stockVp));
                    snap.hasStockVariant0 = (snap.stockVc1 >= 1u && snap.stockVp >= 0x10000u) &&
                                            SafeReadBytes(snap.stockVp, snap.stockVariant0, kVariantStride);
                }
                return &snap;
            }
        }
        ItemSnapshot snap{};
        snap.itemAddr = idxIt->second;
        if (!SafeReadBytes(snap.itemAddr, snap.stockItem, kItemStride)) {
            return nullptr;
        }
        std::uint32_t readHash = 0;
        std::memcpy(&readHash, snap.stockItem, sizeof(readHash));
        if (readHash != itemHash) {
            if (!quiet) {
                LogLine("hash mismatch at " + Hex64(snap.itemAddr) + " for " + Hex32(itemHash));
            }
            return nullptr;
        }
        std::memcpy(&snap.stockVc1, snap.stockItem + 0x08u, sizeof(snap.stockVc1));
        std::memcpy(&snap.stockVc2, snap.stockItem + 0x0Cu, sizeof(snap.stockVc2));
        std::memcpy(&snap.stockVp, snap.stockItem + 0x10u, sizeof(snap.stockVp));
        if (snap.stockVc1 >= 1u && snap.stockVp >= 0x10000u) {
            snap.hasStockVariant0 = SafeReadBytes(snap.stockVp, snap.stockVariant0, kVariantStride);
        }
        auto [inserted, ok] = m_snapshots.emplace(itemHash, snap);
        return ok ? &inserted->second : nullptr;
    }

    static void LogBatch(const std::vector<std::string>& lines) {
        if (lines.empty()) {
            return;
        }
        std::lock_guard<std::mutex> lock(g_logMutex);
        if (g_logPath.empty()) {
            return;
        }
        std::ofstream out(g_logPath, std::ios::app);
        if (!out) {
            return;
        }
        SYSTEMTIME st{};
        GetLocalTime(&st);
        std::ostringstream prefix;
        prefix << '[' << std::setfill('0') << std::setw(2) << st.wHour << ':'
               << std::setw(2) << st.wMinute << ':' << std::setw(2) << st.wSecond
               << '.' << std::setw(3) << st.wMilliseconds << "] ";
        const std::string pfx = prefix.str();
        for (const std::string& line : lines) {
            out << pfx << line << '\n';
        }
    }

    bool ApplySingle(const ItemPatch& patch, bool quiet, std::vector<std::string>& batchLogs) {
        ItemSnapshot* snap = GetOrSnapshot(patch.itemHash, quiet);
        if (snap == nullptr) {
            return false;
        }

        // Verify record still belongs to this item before writing.
        std::uint32_t liveHash = 0;
        if (!SafeRead(snap->itemAddr, liveHash) || liveHash != patch.itemHash) {
            if (!quiet) {
                batchLogs.push_back("live record moved for " + Hex32(patch.itemHash));
            }
            return false;
        }

        // Pre-check variant template before writing tint/c so we never leave a vc=0 item half-patched.
        const bool needsAllocVariant = patch.hasMask && patch.maskKey != 0u &&
                                       !(snap->hasStockVariant0 && snap->stockVp >= 0x10000u);
        if (needsAllocVariant && snap->allocVariantPage == nullptr) {
            EnsureTemplateVariant();
            if (!m_hasTemplateVariant) {
                if (!quiet) {
                    batchLogs.push_back("no variant template available for " + Hex32(patch.itemHash));
                }
                return false;
            }
        }

        // 1. Update tint palette hash (+0x1C)
        if (patch.hasTint) {
            if (!SafeWriteBytes(snap->itemAddr + 0x1Cu, &patch.tintHash, sizeof(patch.tintHash))) {
                batchLogs.push_back("failed writing tint for " + Hex32(patch.itemHash));
                return false;
            }
        }

        // 2. Update 3-byte palette indices c[0..2] (+0x20..+0x23)
        if (patch.hasC) {
            const std::uint8_t c4[4]{patch.c[0], patch.c[1], patch.c[2], 0u};
            if (!SafeWriteBytes(snap->itemAddr + 0x20u, c4, sizeof(c4))) {
                batchLogs.push_back("failed writing c[0..2] for " + Hex32(patch.itemHash));
                return false;
            }
        }

        // 3. Update or restore v[0]+0x10 64-bit ETPF mask/diffuse key
        if (patch.hasMask) {
            if (patch.maskKey == 0u) {
                if (snap->hasStockVariant0 && snap->stockVp >= 0x10000u) {
                    // Stock vc>=1 item: atomically restore only v[0]+0x10 key.
                    std::uint64_t stockKey = 0;
                    std::memcpy(&stockKey, snap->stockVariant0 + 0x10u, sizeof(stockKey));
                    SafeWriteBytes(snap->stockVp + 0x10u, &stockKey, sizeof(stockKey));
                } else {
                    // Restore vc=0 item safely: clear vc1/vc2 FIRST (single 8-byte write),
                    // release fence, THEN clear vp so a concurrent reader never sees vc=1, vp=NULL.
                    const std::uint64_t stockVcPair =
                        static_cast<std::uint64_t>(snap->stockVc1) |
                        (static_cast<std::uint64_t>(snap->stockVc2) << 32);
                    if (!SafeWriteBytes(snap->itemAddr + 0x08u, &stockVcPair, sizeof(stockVcPair))) {
                        return false;
                    }
                    std::atomic_thread_fence(std::memory_order_release);
                    if (!SafeWriteBytes(snap->itemAddr + 0x10u, &snap->stockVp, sizeof(snap->stockVp))) {
                        return false;
                    }
                }
            } else if (snap->hasStockVariant0 && snap->stockVp >= 0x10000u) {
                if (!SafeWriteBytes(snap->stockVp + 0x10u, &patch.maskKey, sizeof(patch.maskKey))) {
                    return false;
                }
            } else {
                // Double-buffered 0xB8 variant record for vc=0 items (e.g. hands_black).
                if (snap->allocVariantPage == nullptr) {
                    snap->allocVariantPage = VirtualAlloc(nullptr, 0x1000u, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
                    if (snap->allocVariantPage == nullptr) {
                        batchLogs.push_back("VirtualAlloc failed for " + Hex32(patch.itemHash));
                        return false;
                    }
                }
                const std::uint32_t nextSlot = (snap->allocSlotIndex + 1u) & 1u;
                std::uint8_t* slotPtr = static_cast<std::uint8_t*>(snap->allocVariantPage) +
                                        static_cast<std::size_t>(nextSlot) * 0x100u;
                std::uint8_t vbuf[kVariantStride]{};
                std::memcpy(vbuf, m_templateVariant, kVariantStride);
                std::uint32_t zero32 = 0u;
                std::uint64_t zero64 = 0u;
                std::memcpy(vbuf + 0x00u, &patch.stateHash, sizeof(patch.stateHash));
                std::memcpy(vbuf + 0x04u, &zero32, sizeof(zero32));
                std::memcpy(vbuf + 0x08u, &zero64, sizeof(zero64));
                std::memcpy(vbuf + 0x10u, &patch.maskKey, sizeof(patch.maskKey));
                std::memcpy(vbuf + 0x18u, &zero64, sizeof(zero64));
                std::memcpy(vbuf + 0x20u, &zero64, sizeof(zero64));
                std::memcpy(slotPtr, vbuf, kVariantStride);

                // Safe publication order: fill inactive slot -> fence -> publish vp ->
                // fence -> publish {vc1=1, vc2=1} (single 8-byte write). Prevents vc=1, vp=NULL.
                std::atomic_thread_fence(std::memory_order_release);
                const std::uint64_t ptr = reinterpret_cast<std::uint64_t>(slotPtr);
                if (!SafeWriteBytes(snap->itemAddr + 0x10u, &ptr, sizeof(ptr))) {
                    return false;
                }
                std::atomic_thread_fence(std::memory_order_release);
                const std::uint64_t onePair = 1ull | (1ull << 32);
                if (!SafeWriteBytes(snap->itemAddr + 0x08u, &onePair, sizeof(onePair))) {
                    return false;
                }
                snap->allocSlotIndex = nextSlot;
            }
        }

        if (!quiet) {
            std::ostringstream oss;
            oss << "  " << Hex32(patch.itemHash) << " @ " << Hex64(snap->itemAddr);
            if (patch.hasTint) {
                oss << " tint=" << Hex32(patch.tintHash);
            }
            if (patch.hasC) {
                oss << " c=[" << static_cast<unsigned>(patch.c[0]) << ','
                    << static_cast<unsigned>(patch.c[1]) << ','
                    << static_cast<unsigned>(patch.c[2]) << ']';
            }
            if (patch.hasMask) {
                oss << " mask=" << (patch.maskKey == 0u ? std::string("stock") : Hex64(patch.maskKey));
            }
            batchLogs.push_back(oss.str());
        }
        return true;
    }

    void FreeAllocatedVariants() {
        for (auto& [hash, snap] : m_snapshots) {
            if (snap.allocVariantPage != nullptr) {
                VirtualFree(snap.allocVariantPage, 0, MEM_RELEASE);
                snap.allocVariantPage = nullptr;
            }
        }
    }

    std::uintptr_t m_moduleBase = 0;
    std::uintptr_t m_lastDensePtr = 0;
    std::uint32_t m_lastDenseCount = 0;
    std::unordered_map<std::uint32_t, std::uintptr_t> m_index;
    std::unordered_map<std::uint32_t, ItemSnapshot> m_snapshots;
    std::uint8_t m_templateVariant[kVariantStride]{};
    bool m_hasTemplateVariant = false;
};

std::optional<std::pair<std::string, std::vector<ItemPatch>>> LoadTintStateFromString(
    const std::string& content) {
    nlohmann::json root = nlohmann::json::parse(content, nullptr, false);
    if (root.is_discarded() || !root.is_object()) {
        return std::nullopt;
    }
    const auto tsIt = root.find("tint_state");
    if (tsIt == root.end() || !tsIt->is_object()) {
        return std::nullopt;
    }
    const nlohmann::json& ts = *tsIt;
    std::string profile = "custom";
    if (ts.contains("profile") && ts["profile"].is_string()) {
        profile = ts["profile"].get<std::string>();
    }
    if (!ts.contains("items") || !ts["items"].is_array()) {
        return std::nullopt;
    }

    std::vector<ItemPatch> patches;
    for (const auto& entry : ts["items"]) {
        if (!entry.is_object() || !entry.contains("hash")) {
            continue;
        }
        ItemPatch p{};
        if (!ParseU32Json(entry["hash"], p.itemHash)) {
            continue;
        }
        if (entry.contains("tint")) {
            p.hasTint = ParseU32Json(entry["tint"], p.tintHash);
        }
        if (entry.contains("c") && entry["c"].is_array() && entry["c"].size() == 3u) {
            std::uint32_t c0 = 0, c1 = 0, c2 = 0;
            if (ParseU32Json(entry["c"][0], c0) &&
                ParseU32Json(entry["c"][1], c1) &&
                ParseU32Json(entry["c"][2], c2)) {
                p.c[0] = static_cast<std::uint8_t>(c0 & 0xFFu);
                p.c[1] = static_cast<std::uint8_t>(c1 & 0xFFu);
                p.c[2] = static_cast<std::uint8_t>(c2 & 0xFFu);
                p.hasC = true;
            }
        }
        if (entry.contains("mask")) {
            p.hasMask = ParseU64Json(entry["mask"], p.maskKey);
        }
        if (entry.contains("state")) {
            std::uint32_t st = kDefaultStateHash;
            if (ParseU32Json(entry["state"], st) && st != 0u) {
                p.stateHash = st;
            }
        }
        patches.push_back(p);
    }
    return std::make_pair(std::move(profile), std::move(patches));
}

bool GetFileStamp(const std::filesystem::path& path, FILETIME& writeTime, ULONGLONG& fileSize) {
    WIN32_FILE_ATTRIBUTE_DATA fad{};
    if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &fad)) {
        return false;
    }
    writeTime = fad.ftLastWriteTime;
    fileSize = (static_cast<ULONGLONG>(fad.nFileSizeHigh) << 32) | fad.nFileSizeLow;
    return true;
}

DWORD WINAPI WorkerMain(LPVOID) {
    wchar_t exeBuf[MAX_PATH]{};
    const DWORD len = GetModuleFileNameW(nullptr, exeBuf, MAX_PATH);
    if (len == 0u || len >= MAX_PATH) {
        return 0;
    }
    const std::filesystem::path hostDir = std::filesystem::path(exeBuf).parent_path();
    g_logPath = hostDir / "starfish_tint.log";
    g_dataPath = hostDir / "scripts" / ".data" / "starfish.json";

    LogLine("starfish_tint.asi started; watching " + g_dataPath.string());

    OutfitTintController controller;
    FILETIME lastTime{};
    ULONGLONG lastSize = 0;
    bool hasAppliedComplete = false;
    bool loggedPartialForContent = false;
    std::string lastContent;
    std::vector<ItemPatch> lastPatches;
    ULONGLONG lastCatalogTryMs = 0;
    ULONGLONG lastValidateMs = 0;
    ULONGLONG lastRetryMs = 0;

    while (!g_stop.load(std::memory_order_relaxed)) {
        const ULONGLONG now = GetTickCount64();
        if (!controller.IsReady()) {
            if (now - lastCatalogTryMs >= 1000u) {
                lastCatalogTryMs = now;
                const std::uintptr_t base = FindGameModuleBase();
                if (base != 0u && controller.RefreshCatalogIndex(base, true)) {
                    LogLine("catalog 0 ready from module base " + Hex64(base));
                    hasAppliedComplete = false;
                    loggedPartialForContent = false;
                }
            }
            Sleep(kPollIntervalMs);
            continue;
        }

        if (now - lastCatalogTryMs >= 1000u && controller.HasCatalogChanged()) {
            lastCatalogTryMs = now;
            const std::uintptr_t base = FindGameModuleBase();
            if (base != 0u && controller.RefreshCatalogIndex(base, true)) {
                hasAppliedComplete = false;
                loggedPartialForContent = false;
            }
        } else if (hasAppliedComplete && !lastPatches.empty() && now - lastValidateMs >= 1000u) {
            lastValidateMs = now;
            if (!controller.AreSnapshotsValid(lastPatches)) {
                const std::uintptr_t base = FindGameModuleBase();
                if (base != 0u) {
                    controller.RefreshCatalogIndex(base, true);
                }
                hasAppliedComplete = false;
                loggedPartialForContent = false;
            }
        }

        FILETIME curTime{};
        ULONGLONG curSize = 0;
        if (GetFileStamp(g_dataPath, curTime, curSize)) {
            const bool stampChanged =
                CompareFileTime(&curTime, &lastTime) != 0 ||
                curSize != lastSize;
            const bool shouldRetryPartial =
                !hasAppliedComplete && (now - lastRetryMs >= 1000u);

            if (stampChanged || shouldRetryPartial) {
                std::string content;
                if (stampChanged || lastContent.empty()) {
                    std::ifstream rawIn(g_dataPath, std::ios::binary);
                    if (rawIn) {
                        std::ostringstream ss;
                        ss << rawIn.rdbuf();
                        content = ss.str();
                    }
                } else {
                    content = lastContent;
                }

                const bool contentChanged = (content != lastContent);
                if (!content.empty() && (contentChanged || shouldRetryPartial)) {
                    auto loaded = LoadTintStateFromString(content);
                    if (loaded.has_value()) {
                        if (contentChanged) {
                            loggedPartialForContent = false;
                        }
                        if (!controller.HasAllItems(loaded->second) && now - lastCatalogTryMs >= 1000u) {
                            lastCatalogTryMs = now;
                            const std::uintptr_t base = FindGameModuleBase();
                            if (base != 0u) {
                                controller.RefreshCatalogIndex(base, true);
                            }
                        }
                        const bool quietRetry = !contentChanged && loggedPartialForContent;
                        const std::size_t applied = controller.ApplyPatches(loaded->second, loaded->first, quietRetry);
                        lastContent = std::move(content);
                        lastPatches = loaded->second;
                        lastTime = curTime;
                        lastSize = curSize;
                        lastRetryMs = now;
                        lastValidateMs = now;
                        if (applied == loaded->second.size()) {
                            hasAppliedComplete = true;
                            loggedPartialForContent = false;
                        } else {
                            hasAppliedComplete = false;
                            loggedPartialForContent = true;
                        }
                    }
                } else if (stampChanged) {
                    lastTime = curTime;
                    lastSize = curSize;
                }
            }
        }

        Sleep(kPollIntervalMs);
    }

    LogLine("starfish_tint.asi stopping cleanly");
    return 0;
}

} // namespace

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID lpvReserved) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(hModule);
        g_stop.store(false, std::memory_order_relaxed);
        g_workerThread = CreateThread(nullptr, 0, WorkerMain, nullptr, 0, nullptr);
    } else if (reason == DLL_PROCESS_DETACH) {
        g_stop.store(true, std::memory_order_relaxed);
        if (lpvReserved == nullptr && g_workerThread != nullptr) {
            CloseHandle(g_workerThread);
            g_workerThread = nullptr;
        }
    }
    return TRUE;
}
