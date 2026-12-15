# MIT License
#
# Copyright (c) 2027 Cabbagelang Studio
#
# Permission is hereby granted, free of charge, to any person obtaining a copy
# of this software and associated documentation files (the "Software"), to deal
# in the Software without restriction, including without limitation the rights
# to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
# copies of the Software, and to permit persons to whom the Software is
# furnished to do so, subject to the following conditions:
#
# The above copyright notice and this permission notice shall be included in all
# copies or substantial portions of the Software.
#
# THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
# IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
# FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
# AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
# LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
# OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
# SOFTWARE.

CMAKE ?= cmake
SRC_DIR ?= src
BUILD_DIR ?= build
CONFIG ?= Release
TEST_DIR ?= test
TEST_OUT ?= $(BUILD_DIR)/tests
COMPILER ?= ./cabbage

TEST_NAMES := $(patsubst $(TEST_DIR)/%.cbg,%,$(wildcard $(TEST_DIR)/*.cbg))
TEST_TARGETS := $(addprefix test-,$(TEST_NAMES))

all: cabbage

cabbage:
	$(CMAKE) -S $(SRC_DIR) -B $(BUILD_DIR)
	$(CMAKE) --build $(BUILD_DIR) --config $(CONFIG)

configure:
	$(CMAKE) -E rm -rf $(BUILD_DIR)
	$(CMAKE) -S $(SRC_DIR) -B $(BUILD_DIR)

run: cabbage
	./cabbage $(ARGS)

test: cabbage $(TEST_TARGETS)
	@echo "total=$(words $(TEST_NAMES)) passed=$(words $(TEST_NAMES)) failed=0"

test-%: $(TEST_DIR)/%.cbg
	@mkdir -p $(TEST_OUT)
	@$(COMPILER) $< -o $(TEST_OUT)/$*.bin > $(TEST_OUT)/$*.log 2>&1 || \
		{ echo "COMPILE-FAIL $*"; cat $(TEST_OUT)/$*.log; exit 1; }
	@$(TEST_OUT)/$*.bin $(if $(wildcard $(TEST_DIR)/$*.in),< $(TEST_DIR)/$*.in) \
		>> $(TEST_OUT)/$*.log 2>&1 || true
	@grep -q "PASS $*" $(TEST_OUT)/$*.log || \
		{ echo "NO-PASS $*"; cat $(TEST_OUT)/$*.log; exit 1; }
	@echo "ok   $*"

clean:
	$(CMAKE) -E rm -rf $(BUILD_DIR) cabbage libcabbagelang_gc.a .__cbg_cache $(SRC_DIR)/configure/*.h

.PHONY: all cabbage configure run test clean
