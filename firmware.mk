# ---- Example firmware for the Blue Pill (needs arm-none-eabi-gcc) ----
ARM_FLAGS := -mcpu=cortex-m3 -mthumb -Os -g -ffreestanding -ffunction-sections -fdata-sections \
             -std=c11 -Wall -Wextra -Werror -Wconversion -Iinclude
FW_SRCS := examples/blinky/main.c startup/startup_stm32f103.c $(SRCS)

.PHONY: firmware
firmware: $(BUILD)/blinky.bin

$(BUILD)/blinky.elf: $(FW_SRCS) linker/stm32f103c8.ld | $(BUILD)
	arm-none-eabi-gcc $(ARM_FLAGS) -nostartfiles -Wl,-T,linker/stm32f103c8.ld -Wl,--gc-sections \
	    -Wl,-Map=$(BUILD)/blinky.map -o $@ $(FW_SRCS)
	arm-none-eabi-size $@

$(BUILD)/blinky.bin: $(BUILD)/blinky.elf
	arm-none-eabi-objcopy -O binary $< $@
