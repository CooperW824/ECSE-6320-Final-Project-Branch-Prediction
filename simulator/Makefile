# /*
# 
# Copyright (c) 2019, North Carolina State University
# All rights reserved.
# 
# Redistribution and use in source and binary forms, with or without modification, are permitted provided that the following conditions are met:
# 
# 1. Redistributions of source code must retain the above copyright notice, this list of conditions and the following disclaimer.
# 
# 2. Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the following disclaimer in the documentation and/or other materials provided with the distribution.
# 
# 3. The names “North Carolina State University”, “NCSU” and any trade-name, personal name,
# trademark, trade device, service mark, symbol, image, icon, or any abbreviation, contraction or
# simulation thereof owned by North Carolina State University must not be used to endorse or promote products derived from this software without prior written permission.
# 
# THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
# SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF
# THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
# 
# */
# 
# // Author: Eric Rotenberg (ericro@ncsu.edu)

CC = g++
OPT = -O3
LIBS = -lcbp -lz
#FLAGS = -std=c++11 -L./lib $(LIBS) $(OPT)
FLAGS = -std=c++17 $(PREDICTOR_FLAGS) -L./lib $(LIBS) $(OPT)
CPPFLAGS = -std=c++17 $(OPT)

# Conditional branch predictor to simulate, e.g. make PREDICTOR=perceptron
# Valid values: bimodal (default), bi-mode, perceptron, gshare, tage-sc-l
PREDICTOR ?= bimodal

ifeq ($(PREDICTOR),bimodal)
PREDICTOR_HDR = predictors/bimodal/predictor.hpp
PREDICTOR_CLASS = BimodalPredictor
else ifeq ($(PREDICTOR),bi-mode)
PREDICTOR_HDR = predictors/bi-mode/predictor.hpp
PREDICTOR_CLASS = BiModePredictor
else ifeq ($(PREDICTOR),gshare)
PREDICTOR_HDR = predictors/gshare/predictor.hpp
PREDICTOR_CLASS = GSharePredictor
else ifeq ($(PREDICTOR),perceptron)
PREDICTOR_HDR = predictors/perceptron/predictor.hpp
PREDICTOR_CLASS = PerceptronPredictor
else ifeq ($(PREDICTOR),tage-sc-l)
PREDICTOR_HDR = predictors/tage-sc-l/cbp2016_tage_sc_l.h
PREDICTOR_CLASS = CBP2016_TAGE_SC_L
PREDICTOR_FLAGS += -DPREDICTOR_TAGE_SC_L
else
$(error Unknown PREDICTOR '$(PREDICTOR)'. Valid values: bimodal bi-mode perceptron gshare tage-sc-l)
endif
PREDICTOR_FLAGS += -DPREDICTOR_HEADER='"$(PREDICTOR_HDR)"' -DPREDICTOR_CLASS=$(PREDICTOR_CLASS)

# Optional predictor parameters, e.g. make INDEX_BITS=12 HISTORY_LENGTH=16
# If unset, each predictor uses its built-in default.
ifdef INDEX_BITS
PREDICTOR_FLAGS += -DINDEX_BITS=$(INDEX_BITS)
endif
ifdef HISTORY_LENGTH
PREDICTOR_FLAGS += -DHISTORY_LENGTH=$(HISTORY_LENGTH)
endif

OBJ = cond_branch_predictor_interface.o
DEPS = cbp.h $(PREDICTOR_HDR)

DEBUG=0
ifeq ($(DEBUG), 1)
	CC += -ggdb3
endif


.PHONY: clean lib

all: cbp

lib:
	make -C $@ DEBUG=$(DEBUG)

cbp: $(OBJ) | lib
	$(CC) $(FLAGS) -o $@ $^

# Rewrite .build_config only when the predictor settings change so objects rebuild
BUILD_CONFIG = $(PREDICTOR) $(INDEX_BITS) $(HISTORY_LENGTH)
.build_config: FORCE
	@echo '$(BUILD_CONFIG)' | cmp -s - $@ || echo '$(BUILD_CONFIG)' > $@

FORCE:

$(OBJ): .build_config

%.o: %.cc $(DEPS)
	$(CC) $(FLAGS) -c -o $@ $<


clean:
	rm -f *.o cbp .build_config
	make -C lib clean
