/**
 * PHFTL Metadata Management - Header
 */

#ifndef __FTL_PHFTL_METADATA_HH__
#define __FTL_PHFTL_METADATA_HH__

#include <cstdint>
#include <cstring>
#include <unordered_map>

namespace SimpleSSD {
namespace FTL {

// Per-page metadata (38 bytes total)
struct PageMetadata {
    float hidden_state[32];   // GRU hidden state (32 * 4 = 128 bytes with float)
    uint32_t last_write_tick; // Timestamp for lifetime calculation (4 bytes)
    uint8_t gc_count;         // Number of times GC'ed (1 byte)
    bool is_short_living;     // Last prediction result (1 byte)
    
    PageMetadata() : last_write_tick(0), gc_count(0), is_short_living(false) {
        std::memset(hidden_state, 0, sizeof(hidden_state));
    }
};

// Chunk statistics for feature extraction
struct ChunkStats {
    uint32_t write_count;
    uint32_t read_count;
    uint64_t last_access_tick;
    
    ChunkStats() : write_count(0), read_count(0), last_access_tick(0) {}
};

// Metadata manager (RAM-only for simplicity)
class MetadataManager {
private:
    std::unordered_map<uint64_t, PageMetadata> page_metadata;
    std::unordered_map<uint64_t, ChunkStats> chunk_stats;
    
    static constexpr uint32_t CHUNK_SIZE = 256;  // Pages per chunk
    
public:
    MetadataManager() {}
    
    // Get or create metadata for a page
    PageMetadata* getMetadata(uint64_t lpn) {
        return &page_metadata[lpn];
    }
    
    // Get chunk statistics
    ChunkStats* getChunkStats(uint64_t lpn) {
        uint64_t chunk_id = lpn / CHUNK_SIZE;
        return &chunk_stats[chunk_id];
    }
    
    // Update chunk statistics
    void updateChunkStats(uint64_t lpn, bool is_write, uint64_t tick) {
        ChunkStats *stats = getChunkStats(lpn);
        if (is_write) {
            stats->write_count++;
        } else {
            stats->read_count++;
        }
        stats->last_access_tick = tick;
    }
    
    // Get statistics
    size_t getMetadataCount() const { return page_metadata.size(); }
    size_t getChunkCount() const { return chunk_stats.size(); }
};

} // namespace FTL
} // namespace SimpleSSD

#endif // __FTL_PHFTL_METADATA_HH__
