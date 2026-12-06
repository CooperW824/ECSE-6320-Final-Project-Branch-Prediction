#ifndef GSHARE_PREDICTOR_H
#define GSHARE_PREDICTOR_H

#include <array>
#include <cassert>
#include <cstdint>
#include <unordered_map>

#ifndef INDEX_BITS
#define INDEX_BITS 15
#endif

// m: number of global history bits XORed into the index
#ifndef HISTORY_LENGTH
#define HISTORY_LENGTH 8
#endif

static_assert(HISTORY_LENGTH <= INDEX_BITS,
              "history bits must fit in the index");

#define BRANCH_TABLE_SIZE (1u << INDEX_BITS)

constexpr uint64_t HISTORY_MASK = (1ULL << HISTORY_LENGTH) - 1;

static inline uint32_t hash_pc(uint64_t pc) {
  uint64_t h = pc ^ (pc >> INDEX_BITS) ^ (pc >> (2 * INDEX_BITS)) ^
               (pc >> (3 * INDEX_BITS));
  return h & (BRANCH_TABLE_SIZE - 1);
}

struct Pending {
  uint32_t index;
};

/**
 * @brief gshare (McFarling): one table of 2-bit saturating counters indexed by
 * hash(PC) XOR the low HISTORY_LENGTH bits of the global history.
 */
class GSharePredictor {
private:
  // 2-bit saturating counters: 0,1 = not taken; 2,3 = taken
  std::array<uint8_t, BRANCH_TABLE_SIZE> table;

  // bit 0 = most recent outcome
  uint64_t global_history_register = 0;

  // Simulator artifact, not part of the hardware budget
  std::unordered_map<uint64_t, Pending> pending_updates;

  static void train(uint8_t &c, bool taken) {
    if (taken) {
      if (c < 3) ++c;
    } else {
      if (c > 0) --c;
    }
  }

public:
  GSharePredictor(void) {
    table.fill(1); // weakly not taken, same as the bimodal baseline
  }

  void setup() {}
  void terminate() {}

  uint64_t get_unique_inst_id(uint64_t seq_no, uint8_t piece) const {
    assert(piece < 16);
    return (seq_no << 4) | (piece & 0x000F);
  }

  bool predict(uint64_t seq_no, uint8_t piece, uint64_t PC) {
    uint32_t index = hash_pc(PC) ^ (uint32_t)(global_history_register & HISTORY_MASK);
    pending_updates[get_unique_inst_id(seq_no, piece)] = Pending{index};
    return table[index] >= 2;
  }

  void history_update(uint64_t seq_no, uint8_t piece, uint64_t PC, bool taken,
                      uint64_t nextPC) {
    global_history_register = (global_history_register << 1) | (taken ? 1 : 0);
  }

  void update(uint64_t seq_no, uint8_t piece, uint64_t PC, bool resolveDir,
              bool predDir, uint64_t nextPC) {
    auto it = pending_updates.find(get_unique_inst_id(seq_no, piece));
    if (it == pending_updates.end()) return;

    const Pending p = it->second;
    pending_updates.erase(it);

    train(table[p.index], resolveDir);
  }
};

#endif /* GSHARE_PREDICTOR_H */