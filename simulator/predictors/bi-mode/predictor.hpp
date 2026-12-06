#ifndef BI_MODE_PREDICTOR_H
#define BI_MODE_PREDICTOR_H

#include <array>
#include <cassert>
#include <cstdint>
#include <unordered_map>


#ifndef INDEX_BITS
#define INDEX_BITS 10
#endif

#ifndef HISTORY_LENGTH
#define HISTORY_LENGTH 8
#endif

#define BRANCH_TABLE_SIZE (1 << INDEX_BITS) // 2^INDEX_BITS
static_assert(HISTORY_LENGTH <= INDEX_BITS,
              "history bits must fit in the index");

#define HISTORY_MASK ((1ULL << HISTORY_LENGTH) - 1)

enum class BranchState : uint8_t {
  STRONGLY_NOT_TAKEN = 0,
  WEAKLY_NOT_TAKEN = 1,
  WEAKLY_TAKEN = 2,
  STRONGLY_TAKEN = 3
};

static inline uint32_t hash_pc(uint64_t pc) {
  uint64_t h = pc ^ (pc >> INDEX_BITS) ^ (pc >> (2 * INDEX_BITS)) ^
               (pc >> (3 * INDEX_BITS));
  return h & (BRANCH_TABLE_SIZE - 1);
}

struct Pending {
  uint32_t choice_index;
  uint32_t secondary_index;
  uint8_t choice_table_taken;
};

/**
 * @brief Performs Branch prediction using the Bi-Mode predictor algorithm
 * defined by Lee et al.
 *
 */

class BiModePredictor {
private:
  std::array<BranchState, BRANCH_TABLE_SIZE> choice_table;
  std::array<BranchState, BRANCH_TABLE_SIZE> taken_table;
  std::array<BranchState, BRANCH_TABLE_SIZE> not_taken_table;

  // Global History Register (GHR) to track the last HISTORY_LENGTH branches
  uint64_t global_history_register = 0;

  // This table is an artifact of the implementation and is not part of the
  // Bi-Mode predictor algorithm. It is used to track pending updates for each
  // instruction.
  std::unordered_map<uint64_t, Pending>
      pending_updates; // Map to track pending updates for each instruction

  void train(BranchState &state, bool resolveDir) {
    if (resolveDir) {
      switch (state) {
      case BranchState::STRONGLY_NOT_TAKEN:
        state = BranchState::WEAKLY_NOT_TAKEN;
        break;
      case BranchState::WEAKLY_NOT_TAKEN:
        state = BranchState::WEAKLY_TAKEN;
        break;
      case BranchState::WEAKLY_TAKEN:
        state = BranchState::STRONGLY_TAKEN;
        break;
      case BranchState::STRONGLY_TAKEN:
        // Already strongly taken, do nothing
        break;
      }
    } else {
      switch (state) {
      case BranchState::STRONGLY_NOT_TAKEN:
        // Already strongly not taken, do nothing
        break;
      case BranchState::WEAKLY_NOT_TAKEN:
        state = BranchState::STRONGLY_NOT_TAKEN;
        break;
      case BranchState::WEAKLY_TAKEN:
        state = BranchState::WEAKLY_NOT_TAKEN;
        break;
      case BranchState::STRONGLY_TAKEN:
        state = BranchState::WEAKLY_TAKEN;
        break;
      }
    }
  }

public:
  BiModePredictor(void) {
    choice_table.fill(BranchState::WEAKLY_NOT_TAKEN);
    taken_table.fill(BranchState::WEAKLY_TAKEN);
    not_taken_table.fill(BranchState::WEAKLY_NOT_TAKEN);
    global_history_register = 0;
  }

  void setup() {}

  void terminate() {}

  // sample function to get unique instruction id
  uint64_t get_unique_inst_id(uint64_t seq_no, uint8_t piece) const {
    assert(piece < 16);
    return (seq_no << 4) | (piece & 0x000F);
  }

  bool predict(uint64_t seq_no, uint8_t piece, uint64_t PC) {
    uint32_t choice_index = hash_pc(PC);
    BranchState choice_state = choice_table[choice_index];

    uint32_t secondary_index = hash_pc(PC ^ global_history_register);
    BranchState secondary_state;
    if (choice_state == BranchState::WEAKLY_TAKEN ||
        choice_state == BranchState::STRONGLY_TAKEN) {
      secondary_state = taken_table[secondary_index];
    } else {
      secondary_state = not_taken_table[secondary_index];
    }

    Pending pending;
    pending.choice_index = choice_index;
    pending.secondary_index = secondary_index;
    pending.choice_table_taken = (choice_state == BranchState::WEAKLY_TAKEN ||
                                  choice_state == BranchState::STRONGLY_TAKEN);

    pending_updates[get_unique_inst_id(seq_no, piece)] = pending;

    return secondary_state == BranchState::STRONGLY_TAKEN ||
           secondary_state == BranchState::WEAKLY_TAKEN;
  }

  void history_update(uint64_t seq_no, uint8_t piece, uint64_t PC, bool taken,
                      uint64_t nextPC) {
    // Shift the history to the left and add the new branch outcome to the
    // front of the history, while also zeroing out the bits that exceed the
    // HISTORY_LENGTH
    global_history_register =
        ((global_history_register << 1) | (taken ? 1 : 0)) & HISTORY_MASK;
  }

  void update(uint64_t seq_no, uint8_t piece, uint64_t PC, bool resolveDir,
              bool predDir, uint64_t nextPC) {
    auto it = pending_updates.find(get_unique_inst_id(seq_no, piece));
    if (it == pending_updates.end()) {
      // No pending update for this instruction
      return;
    }

    const Pending &pending = it->second;

    // Update the direction predictor tables based on the resolved direction
    if (pending.choice_table_taken) {
      train(taken_table[pending.secondary_index], resolveDir);
    } else {
      train(not_taken_table[pending.secondary_index], resolveDir);
    }

    bool final_correct = (resolveDir == predDir);

    if (!(pending.choice_table_taken != resolveDir && final_correct)) {
      train(choice_table[pending.choice_index], resolveDir);
    }

    // Remove the pending update for this instruction
    pending_updates.erase(it);
  }
};

#endif /* BI_MODE_PREDICTOR_H */
