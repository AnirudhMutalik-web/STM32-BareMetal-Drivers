BUILD ?= build
CFLAGS_COMMON := -std=c11 -Wall -Wextra -Werror -Wconversion -Iinclude
SRCS  := $(wildcard src/*.c)
TESTS := $(wildcard tests/test_*.c)
TEST_BINS := $(patsubst tests/%.c,$(BUILD)/%,$(TESTS))

.PHONY: test arm-check lint clean
test: $(TEST_BINS)
	@for t in $(TEST_BINS); do echo "== $$t"; $$t || exit 1; done

$(BUILD)/test_%: tests/test_%.c tests/mock_regs.c $(SRCS) | $(BUILD)
	$(CC) $(CFLAGS_COMMON) -Itests -DHOST_TEST -o $@ $^

# Compile-only check against the real Cortex-M3 target (needs arm-none-eabi-gcc)
arm-check: | $(BUILD)
	@for f in $(SRCS); do arm-none-eabi-gcc $(CFLAGS_COMMON) -mcpu=cortex-m3 -mthumb -Os -c $$f -o $(BUILD)/$$(basename $$f .c)_arm.o || exit 1; done

lint:
	cppcheck --enable=warning,style --error-exitcode=1 --suppress=missingIncludeSystem -Iinclude src

$(BUILD):
	mkdir -p $@
clean:
	rm -rf $(BUILD)
include firmware.mk
