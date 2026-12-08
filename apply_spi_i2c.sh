#!/bin/bash
# Safe to run more than once. Adds two #include lines and the SPI/I2C test mocks; touches nothing else.
set -e
cd "$(dirname "$0")"
H=include/stm32f103_regs.h
M=tests/mock_regs.c
[ -f "$H" ] && [ -f "$M" ] || { echo "Run this from the project folder."; exit 1; }
for h in spi_regs.h i2c_regs.h; do
    grep -q "\"$h\"" "$H" || sed -i "\$i #include \"$h\"" "$H"
done
grep -q mock_spi1 "$M" || printf 'SPI_TypeDef mock_spi1, mock_spi2;\nI2C_TypeDef mock_i2c1, mock_i2c2;\n' >> "$M"
echo "SPI/I2C hooks added."
