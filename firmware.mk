# Example firmware for the Blue Pill. Needs arm-none-eabi-gcc.
#   make firmware   builds build/blinky.bin, selftest.bin and button.bin
ARM_FLAGS := -mcpu=cortex-m3 -mthumb -Os -g -ffreestanding -ffunction-sections -fdata-sections \
             -std=c11 -Wall -Wextra -Werror -Wconversion -Iinclude
FW_COMMON := startup/startup_stm32f103.c $(SRCS)

.PHONY: firmware
firmware: $(BUILD)/blinky.bin $(BUILD)/selftest.bin $(BUILD)/button.bin $(BUILD)/i2cscan.bin $(BUILD)/i2cloop.bin

$(BUILD)/%.elf: examples/%/main.c $(FW_COMMON) linker/stm32f103c8.ld | $(BUILD)
	arm-none-eabi-gcc $(ARM_FLAGS) -nostartfiles -Wl,-T,linker/stm32f103c8.ld -Wl,--gc-sections \
	    -Wl,-Map=$(BUILD)/$*.map -o $@ examples/$*/main.c $(FW_COMMON)
	arm-none-eabi-size $@

$(BUILD)/%.bin: $(BUILD)/%.elf
	arm-none-eabi-objcopy -O binary $< $@
