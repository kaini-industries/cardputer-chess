#include "puzzle_storage.h"
#include "nvs_blob_store.h"
#include <cstring>

static constexpr const char* NVS_NAMESPACE = "chess";
static constexpr const char* NVS_KEY = "puzzles";

namespace PuzzleStorage {

LoadStatus loadProgress(PuzzleProgress& progress) {
    // Keep the existing Preferences blob format and distinguish "no key"
    // from a failed read or a differently sized record.
    static_assert(sizeof(PuzzleProgress) == 33, "Unexpected puzzle save layout");
    NvsBlobStore::Blob blob;
    auto status = NvsBlobStore::read(NVS_NAMESPACE, NVS_KEY, sizeof(progress), blob);
    if (status == NvsBlobStore::ReadStatus::Missing) {
        progress = PuzzleProgress{};
        return LoadStatus::Missing;
    }
    if (status == NvsBlobStore::ReadStatus::IoError) return LoadStatus::IoError;
    if (status != NvsBlobStore::ReadStatus::Ok || blob.size != sizeof(progress)) {
        return LoadStatus::Incompatible;
    }
    std::memcpy(&progress, blob.data, sizeof(progress));
    return LoadStatus::Loaded;
}

bool saveProgress(PuzzleProgress& progress) {
    PuzzleProgress merged{};
    const auto status = loadProgress(merged);
    if (status != LoadStatus::Loaded && status != LoadStatus::Missing) return false;
    for (size_t i = 0; i < sizeof(merged.completed); ++i) {
        merged.completed[i] |= progress.completed[i];
    }
    if (!NvsBlobStore::write(NVS_NAMESPACE, NVS_KEY,
                             reinterpret_cast<const uint8_t*>(&merged), sizeof(merged))) {
        return false;
    }
    progress = merged;
    return true;
}

bool isPuzzleCompleted(const PuzzleProgress& progress, uint8_t index) {
    return (progress.completed[index / 8] & (1 << (index % 8))) != 0;
}

void markPuzzleCompleted(PuzzleProgress& progress, uint8_t index) {
    progress.completed[index / 8] |= (1 << (index % 8));
}

uint16_t completedCount(const PuzzleProgress& progress, uint16_t total) {
    uint16_t count = 0;
    for (uint16_t i = 0; i < total; i++) {
        if (isPuzzleCompleted(progress, (uint8_t)i)) count++;
    }
    return count;
}

} // namespace PuzzleStorage
