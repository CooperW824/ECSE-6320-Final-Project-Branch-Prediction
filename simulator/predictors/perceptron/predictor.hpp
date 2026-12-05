#ifndef PERCEPTRON_PREDICTOR_H
#define PERCEPTRON_PREDICTOR_H

#define UNUSED (void) seq_no


/**
 * @brief Uses a Single-Layer Perceptron to perform branch prediction tasks as described by Jimenez et al.
 * 
 */
class PerceptronPredictor
{
    public:

        PerceptronPredictor (void)
        {
						// TODO: Initialize
        }

        void setup()
        {
				
        }

        void terminate()
        {

        }

        // sample function to get unique instruction id
        uint64_t get_unique_inst_id(uint64_t seq_no, uint8_t piece) const
        {
            assert(piece < 16);
            return (seq_no << 4) | (piece & 0x000F);
        }

        bool predict (uint64_t seq_no, uint8_t piece, uint64_t PC)
        {
            // TODO: This evaluates the prediction depending on the input vector and weights of the perceptron
            return false;
        }

        bool predict_using_given_hist (uint64_t seq_no, uint8_t piece, uint64_t PC, const bool pred_time_predict)
        {
            return this->predict(seq_no, piece, PC);
        }

        void history_update (uint64_t seq_no, uint8_t piece, uint64_t PC, bool taken, uint64_t nextPC)
        {
					// TODO: This updates the perceptron input vectors that tracks whether a branch was taken or not
        }

        void update (uint64_t seq_no, uint8_t piece, uint64_t PC, bool resolveDir, bool predDir, uint64_t nextPC)
        {
            // TODO: Updates the weights in the perceptron depending on the predicted and the resolved direction
        }
        
};

#endif /* PERCEPTRON_PREDICTOR_H */
