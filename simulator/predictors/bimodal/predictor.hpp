/**
 * @brief The simple 2 bit saturating counter that everyone learns in their
 * Computer Organization Class
 *
 */

#ifndef BIMODAL_PREDICTOR_H
#define BIMODAL_PREDICTOR_H

#include <array>
#include <cassert>
#include <cstdint>

// To calculate resource utilization in SRAM Cells, multiply this number
// by 2 bits per entry. This is a small table size for testing purposes.
// In a real predictor, this would be much larger.

#ifndef INDEX_BITS
#define INDEX_BITS 10
#endif
#define BRANCH_TABLE_SIZE (1 << INDEX_BITS)

static inline uint32_t hash_pc(uint64_t pc) {
  uint64_t h = pc ^ (pc >> INDEX_BITS) ^ (pc >> (2 * INDEX_BITS)) ^
               (pc >> (3 * INDEX_BITS));
  return h & (BRANCH_TABLE_SIZE - 1);
}

enum class BranchState : uint8_t {
  STRONGLY_NOT_TAKEN = 0,
  WEAKLY_NOT_TAKEN = 1,
  WEAKLY_TAKEN = 2,
  STRONGLY_TAKEN = 3
};

class BimodalPredictor {
private:
  // Maps PC to the branch state for that branch. This is good enough since we
  // aren't measuring speed instead only accuracy. In a real predictor, we would
  // use a more efficient data structure to store the branch states.
  std::array<BranchState, BRANCH_TABLE_SIZE> branch_table;

public:
  BimodalPredictor(void) {}

  void setup() {
    branch_table.fill(BranchState::WEAKLY_NOT_TAKEN); // Initialize all branches
                                                      // to weakly not taken
  }

  void terminate() {}

  // sample function to get unique instruction id
  uint64_t get_unique_inst_id(uint64_t seq_no, uint8_t piece) const {
    assert(piece < 16);
    return (seq_no << 4) | (piece & 0x000F);
  }

  bool predict(uint64_t seq_no, uint8_t piece, uint64_t PC) {
    // If the branch is not in the table, we assume it is not taken

    BranchState state = branch_table[hash_pc(
        PC)]; // Use the hash of the PC to index into the table
    return (state == BranchState::WEAKLY_TAKEN ||
            state == BranchState::STRONGLY_TAKEN);
  }

  bool predict_using_given_hist(uint64_t seq_no, uint8_t piece, uint64_t PC,
                                const bool pred_time_predict) {
    return this->predict(seq_no, piece, PC);
  }

  void history_update(uint64_t seq_no, uint8_t piece, uint64_t PC, bool taken,
                      uint64_t nextPC) {
    // There is no history to update for a simple bimodal predictor
    (void)seq_no;
    (void)piece;
    (void)nextPC;
    (void)taken;
    (void)PC;
  }

  void update(uint64_t seq_no, uint8_t piece, uint64_t PC, bool resolveDir,
              bool predDir, uint64_t nextPC) {
    // Since we're using an array, we don't need to check if the branch is in
    // the table We can directly access it using the PC as the index
    BranchState &state = branch_table[hash_pc(PC)];

    // Update the state based on the resolved direction
    if (resolveDir) {
      if (state == BranchState::STRONGLY_NOT_TAKEN) {
        state = BranchState::WEAKLY_NOT_TAKEN;
      } else if (state == BranchState::WEAKLY_NOT_TAKEN) {
        state = BranchState::WEAKLY_TAKEN;
      } else if (state == BranchState::WEAKLY_TAKEN) {
        state = BranchState::STRONGLY_TAKEN;
      }
      // If already STRONGLY_TAKEN, stay there
    } else {
      if (state == BranchState::STRONGLY_TAKEN) {
        state = BranchState::WEAKLY_TAKEN;
      } else if (state == BranchState::WEAKLY_TAKEN) {
        state = BranchState::WEAKLY_NOT_TAKEN;
      } else if (state == BranchState::WEAKLY_NOT_TAKEN) {
        state = BranchState::STRONGLY_NOT_TAKEN;
      }
      // If already STRONGLY_NOT_TAKEN, stay there
    }
  }
};

#endif /* BIMODAL_PREDICTOR_H */
