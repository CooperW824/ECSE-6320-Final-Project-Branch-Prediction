#ifndef PERCEPTRON_PREDICTOR_H
#define PERCEPTRON_PREDICTOR_H

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <unordered_map>

#define UNUSED (void)seq_no

#ifndef HISTORY_LENGTH
#define HISTORY_LENGTH 32
#endif

static_assert(HISTORY_LENGTH <= 64, "history bits must fit in a uint64_t");

constexpr uint32_t TRAINING_THRESHOLD =
    static_cast<uint32_t>(1.93 * static_cast<double>(HISTORY_LENGTH) + 14);

// This should be 1 + log_2(Training Threshold)
const uint32_t WEIGHT_BITS =
    1 + static_cast<uint32_t>(std::log2(TRAINING_THRESHOLD));

// This should be a power of 2, and is the number of perceptrons in the table

// History Length is max 64
#ifndef INDEX_BITS
#define INDEX_BITS 10
#endif

#define BRANCH_TABLE_SIZE (1 << INDEX_BITS) // 2^INDEX_BITS

static inline uint32_t hash_pc(uint64_t pc) {
  uint64_t h = pc ^ (pc >> INDEX_BITS) ^ (pc >> (2 * INDEX_BITS)) ^
               (pc >> (3 * INDEX_BITS));
  return h & (BRANCH_TABLE_SIZE - 1);
}

struct Pending {
  uint32_t perceptron_index;
  int32_t sum;
  uint64_t ghr;
};

/**
 * @brief Uses a Single-Layer Perceptron to perform branch prediction tasks as
 * described by Jimenez et al.
 *
 */
class PerceptronPredictor {
private:
  // Weights for each perceptron, the WEIGTH_BITS is not used in the code, but
  // is used to calculate the resource utilization in SRAM Cells
  int32_t weights[BRANCH_TABLE_SIZE][HISTORY_LENGTH + 1]; // +1 for bias weight

  uint64_t global_history_register =
      0; // Global History Register (GHR) to track the last HISTORY_LENGTH
         // branches
  std::unordered_map<uint64_t, Pending>
      pending_updates; // Map to track pending updates for each instruction

public:
  PerceptronPredictor(void) {
    // Initialize the weights to zero
    for (int i = 0; i < BRANCH_TABLE_SIZE; ++i) {
      for (int j = 0; j < HISTORY_LENGTH + 1; ++j) {
        weights[i][j] = 0;
      }
    }

    global_history_register = (uint64_t)1
                              << HISTORY_LENGTH; // Set the first bit to 1 since
                                                 // that is the bias weight.
  }

  void setup() {}

  void terminate() {}

  // sample function to get unique instruction id
  uint64_t get_unique_inst_id(uint64_t seq_no, uint8_t piece) const {
    assert(piece < 16);
    return (seq_no << 4) | (piece & 0x000F);
  }

  bool predict(uint64_t seq_no, uint8_t piece, uint64_t PC) {

    int32_t *perceptron = weights[hash_pc(PC)];
    int64_t sum = perceptron[0]; // Start with the bias weight

    // Since a branch is either taken (1) or not taken (-1), history just
    // determines whether to add or subtract the weight for that branch.
    for (int i = 1; i <= HISTORY_LENGTH; ++i) {
      sum += (global_history_register >> (i - 1)) & 1 ? perceptron[i]
                                                      : -perceptron[i];
    }

    Pending pending;
    pending.perceptron_index = hash_pc(PC);
    pending.sum = sum;
    pending.ghr = global_history_register;

    pending_updates[get_unique_inst_id(seq_no, piece)] = pending;

    return sum >= 0;
  }

  void history_update(uint64_t seq_no, uint8_t piece, uint64_t PC, bool taken,
                      uint64_t nextPC) {
    // Shift the history to the left and add the new branch outcome to the
    // front of the history
    global_history_register = (global_history_register << 1) | (taken ? 1 : 0);
  }

  void update(uint64_t seq_no, uint8_t piece, uint64_t PC, bool resolveDir,
              bool predDir, uint64_t nextPC) {

    (void)seq_no;
    (void)piece;
    (void)nextPC;

    auto it = pending_updates.find(get_unique_inst_id(seq_no, piece));

    if (it == pending_updates.end()) {
      // No pending update for this instruction
      return;
    }

    const Pending &pending = it->second;

    if (resolveDir == predDir && std::abs(pending.sum) > TRAINING_THRESHOLD) {
      // No update needed if the prediction was correct and the sum is above the
      // threshold
      pending_updates.erase(it);
      return;
    }

    int32_t *perceptron = weights[pending.perceptron_index];

    // Update the bias weight
    if (resolveDir) {
      perceptron[0] =
          std::min<int64_t>(perceptron[0] + 1, (1 << (WEIGHT_BITS - 1)) - 1);
    } else {
      perceptron[0] =
          std::max<int64_t>(perceptron[0] - 1, -(1 << (WEIGHT_BITS - 1)));
    }

    // Update the weights based on the resolved direction
    for (int i = 1; i <= HISTORY_LENGTH; ++i) {
      bool history_bit = (pending.ghr >> (i - 1)) & 1;
      perceptron[i] = std::clamp<int64_t>(
          perceptron[i] + (history_bit == resolveDir ? 1 : -1),
          -(1 << (WEIGHT_BITS - 1)), (1 << (WEIGHT_BITS - 1)) - 1);
    }

    // Remove the pending update after processing
    pending_updates.erase(it);
  }
};

#endif /* PERCEPTRON_PREDICTOR_H */
